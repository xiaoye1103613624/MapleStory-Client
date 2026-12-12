//////////////////////////////////////////////////////////////////////////////////
//	QuestData
//////////////////////////////////////////////////////////////////////////////////
#include "QuestData.h"

#include "../Character/QuestLog.h"

// Defines USE_NX (and the rest of the global config). QuestData.h's include
// chain (Template/Cache.h) does not reach MapleStory.h, so without this the
// nl::node usages below fail to compile with "use of undeclared identifier nl".
#include "../MapleStory.h"
#include "../Util/Resource/ResourceService.h"

#include <cctype>
#include <cstdlib>
#include <initializer_list>
#include <mutex>
#include <unordered_map>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		// parent → 同链任务数；首次查询时扫一遍 QuestInfo.img。
		std::mutex chain_mu;
		std::unordered_map<std::string, int16_t> chain_totals;
		bool chain_index_ready = false;

		void ensure_chain_index()
		{
#ifdef USE_NX
			std::lock_guard<std::mutex> lock(chain_mu);

			if (chain_index_ready)
				return;

			nl::node info_root = nl::nx::Quest["QuestInfo.img"];

			if (info_root)
			{
				for (const auto& child : info_root)
				{
					nl::node p = child["parent"];

					if (!p)
						continue;

					// 个别条目 parent 是 int（非链名）——跳过。
					if (p.data_type() == nl::node::type::integer)
						continue;

					std::string key = p.get_string();

					if (key.empty())
						continue;

					chain_totals[key] = static_cast<int16_t>(chain_totals[key] + 1);
				}
			}

			chain_index_ready = true;
#else
			chain_index_ready = true;
#endif
		}

		void read_int_list(nl::node parent, const char* name, std::vector<int16_t>& out)
		{
			nl::node node = parent[name];

			if (!node)
				return;

			// Single value or directory of values
			if (node.data_type() == nl::node::type::integer || node.data_type() == nl::node::type::string)
			{
				out.push_back(static_cast<int16_t>(node.get_integer()));
				return;
			}

			for (const auto& child : node)
				out.push_back(static_cast<int16_t>(child.get_integer()));
		}

		void load_check0(nl::node check0, int16_t& min_level, int16_t& max_level, int32_t& npc,
			std::vector<int16_t>& jobs, std::vector<int16_t>& prequests)
		{
			if (!check0)
				return;

			if (check0["lvmin"])
				min_level = static_cast<int16_t>(check0["lvmin"].get_integer());

			if (check0["lvmax"])
				max_level = static_cast<int16_t>(check0["lvmax"].get_integer());

			if (check0["npc"])
				npc = static_cast<int32_t>(check0["npc"].get_integer());

			read_int_list(check0, "job", jobs);
			read_int_list(check0, "quest", prequests);

			// Alternate / nested job list forms seen in some packs
			if (jobs.empty())
				read_int_list(check0, "job0", jobs);

			// Nested quest prerequisites: quest/0/id
			if (prequests.empty())
			{
				nl::node qnode = check0["quest"];

				if (qnode)
				{
					for (const auto& child : qnode)
					{
						if (child["id"])
							prequests.push_back(static_cast<int16_t>(child["id"].get_integer()));
						else if (child.data_type() == nl::node::type::integer)
							prequests.push_back(static_cast<int16_t>(child.get_integer()));
					}
				}
			}
		}
	}

	QuestData::QuestData(int32_t id) :
	questid(static_cast<int16_t>(id)),
	chain_order(0),
	min_level(0),
	max_level(0),
	npc(0),
	end_npc(0),
	area(0),
	valid(false),
	real_name(false)
	{
		std::string sid = std::to_string(id);

		// Quest name + description live in Quest/QuestInfo.img/<id>. The deployed
		// data does not expose a String/Quest.img, so read from QuestInfo first.
		nl::node info = nl::nx::Quest["QuestInfo.img"][sid];

		if (info)
		{
			name = info["name"].get_string();

			if (name.empty())
				name = info.get_string();

			// 分状态页：0/1/2… 各是一页摘要（可接短述 / 详细 / 进行中…），
			// 不是把整段正文拆页。原生 Gauge spot 用 parent+order 标连锁进度
			// （IDA sub_83EA05：total>1 才画刻度；sub_83FEC6 提示 "Chain Quest ( n / m )"）。
			for (const char* key : { "0", "1", "2", "3", "4" })
			{
				nl::node line = info[key];

				if (line)
				{
					std::string s = line.get_string();

					if (!s.empty())
					{
						pages.push_back(s);

						if (!summary.empty())
							summary += "\n";

						summary += s;
					}
				}
			}

			nl::node parent_n = info["parent"];

			if (parent_n && parent_n.data_type() != nl::node::type::integer)
				chain_parent = parent_n.get_string();

			if (info["order"])
				chain_order = static_cast<int16_t>(info["order"].get_integer());

			valid = !name.empty() || !summary.empty();

			if (info["area"])
				area = static_cast<int32_t>(info["area"].get_integer());
		}

		// 本包不暴露 String/Quest.img，QuestInfo.img/<id>/name 也可能为空。
		// 保留 "Quest <id>" 仅作最后兜底（避免空名破坏列表/排序），但记录它**不是**真实名，
		// 由 has_real_name() 告知 UI 侧改用可读占位，不把裸 id 当正式任务名展示（r07）。
		real_name = !name.empty();
		if (name.empty())
			name = "Quest " + sid;

		// Start requirements / NPC / level gating come from Quest/Check.img.
		nl::node qsrc = nl::nx::Quest["Check.img"][sid];

		if (!qsrc)
			qsrc = nl::nx::Quest["QuestInfo.img"][sid];

		if (qsrc)
		{
			load_check0(qsrc["0"], min_level, max_level, npc, jobs, prequests);

			// Some packs store start checks at root
			if (min_level == 0 && max_level == 0 && jobs.empty() && prequests.empty())
				load_check0(qsrc, min_level, max_level, npc, jobs, prequests);

			// Completion quotas: Check.img/<id>/1/mob/<mobid>/count. Child order
			// must match s9 MobRequirement registration order (progress is encoded
			// as concatenated 3-digit counts in that order — QuestStatus.getProgressData).
			nl::node check1 = qsrc["1"];
			// 交付 NPC：Check/<id>/1/npc。私服多数任务交付 NPC != 发布 NPC（实测
			// 1000: 0/npc=发布 / 1/npc=2100），旧代码只读 0/npc 导致交付 NPC 头顶
			// 永远显示「可接灯泡」。缺省回退发布 NPC（MinMS build_index 同款）。
			if (check1 && check1["npc"])
				end_npc = static_cast<int32_t>(check1["npc"].get_integer());
			if (end_npc <= 0)
				end_npc = npc;
			nl::node mobs = check1 ? check1["mob"] : nl::node();

			if (mobs)
			{
				for (const auto& m : mobs)
				{
					nl::node cnt = m["count"];
					if (cnt)
						mob_quotas.push_back(static_cast<int16_t>(cnt.get_integer()));
				}
			}
		}

		if (!valid && (info || qsrc))
			valid = true;
	}

	// img 后端 Quest 是低频懒根（ImgSource.cpp:66 is_lazy 含 RootId::Quest）：
	// boot 只装 UI+String、ensure_remaining 又跳过懒根，且**全仓无任何代码
	// ensure(RootId::Quest)/root(RootId::Quest)**（穷尽 grep 实证）→ nl::nx::Quest
	// 恒未绑定 → 下面 ctor 的 QuestInfo.img/Check.img 全读到空节点 → valid=false、
	// has_real_name=false → 任务窗三页全空（tab0 meets_requirements 拒、tab1/2
	// 的 `qd && has_real_name()` 过滤掉）。而 setfield_trace.log 证实服务端确实
	// 下发了 questlog（remain=123，parse_questlog 成功）——数据在，只是资源根没绑。
	//
	// 修复两处（与 SkillData::get@427-450 同范式）：
	//   1) 每次 get 先 ensure_root(Quest)（重复调用内部按 s_loaded 判重，零开销；
	//      wz/nx/mmap 后端 no-op，天然兼容）；
	//   2) 空壳不进 Cache —— 即便首次访问发生在根绑定竞态窗口，也不把空壳永久
	//      缓存住（SkillData 同款教训：空壳进缓存会永久锁死）。
	const QuestData& QuestData::get(std::int32_t id)
	{
		res::ResourceService::get().ensure_root(res::RootId::Quest);
		auto iter = cache.find(id);

		if (iter == cache.end())
		{
			QuestData built(id);

			if (!built)
			{
				static const QuestData unloaded(0);
				return unloaded;
			}

			iter = cache.emplace(id, std::move(built)).first;
		}

		return iter->second;
	}

	bool QuestData::is_valid() const
	{
		return valid;
	}

	QuestData::operator bool() const
	{
		return is_valid();
	}

	int16_t QuestData::get_id() const
	{
		return questid;
	}

	const std::string& QuestData::get_name() const
	{
		return name;
	}

	bool QuestData::has_real_name() const
	{
		return real_name;
	}

	const std::string& QuestData::get_summary() const
	{
		return summary;
	}

	const std::string& QuestData::get_summary_for_tab(uint16_t tab) const
	{
		if (pages.empty())
			return summary;

		// tab0 可接 → 优先短述 0，否则详细 1；
		// tab1 进行 → 优先进行中页 2，否则详细 1；
		// tab2 完成 → 优先最后一页。
		auto pick = [&](std::initializer_list<size_t> idxs) -> const std::string&
		{
			for (size_t i : idxs)
			{
				if (i < pages.size() && !pages[i].empty())
					return pages[i];
			}

			return pages.front();
		};

		if (tab == 0)
			return pick({ 0, 1 });
		if (tab == 1)
			return pick({ 2, 1, 0 });

		return pages.back();
	}

	const std::string& QuestData::get_chain_parent() const
	{
		return chain_parent;
	}

	int16_t QuestData::get_chain_order() const
	{
		return chain_order;
	}

	int16_t QuestData::get_chain_total() const
	{
		if (chain_parent.empty())
			return 0;

		ensure_chain_index();

		auto it = chain_totals.find(chain_parent);

		return it != chain_totals.end() ? it->second : 0;
	}

	bool QuestData::is_chain_quest() const
	{
		return get_chain_total() > 1 && chain_order > 0;
	}

	int16_t QuestData::get_min_level() const
	{
		return min_level;
	}

	int16_t QuestData::get_max_level() const
	{
		return max_level;
	}

	int32_t QuestData::get_npc() const
	{
		return npc;
	}

	int32_t QuestData::get_end_npc() const
	{
		return end_npc;
	}

	int32_t QuestData::get_area() const
	{
		return area;
	}

	const std::vector<int16_t>& QuestData::get_jobs() const
	{
		return jobs;
	}

	const std::vector<int16_t>& QuestData::get_prequests() const
	{
		return prequests;
	}

	bool QuestData::meets_requirements(int16_t level, uint16_t job, const QuestLog& log) const
	{
		if (!valid)
			return false;

		if (min_level > 0 && level < min_level)
			return false;

		if (max_level > 0 && level > max_level)
			return false;

		if (!jobs.empty())
		{
			bool job_ok = false;

			for (int16_t j : jobs)
			{
				if (static_cast<uint16_t>(j) == job)
				{
					job_ok = true;
					break;
				}
			}

			if (!job_ok)
				return false;
		}

		for (int16_t pq : prequests)
		{
			if (pq > 0 && !log.is_completed(pq))
				return false;
		}

		return true;
	}

	bool QuestData::meets_completion(const std::string& progress) const
	{
		// 无 mob 配额的纯对话/收集任务：接了即可交（物品配额需 Inventory，
		// 此处保守按服务端 autoComplete 之外仍常见的情况处理，见文档预留）。
		if (mob_quotas.empty())
			return true;

		// progress = 每个相关 mob 3 位零填充计数按 Check.img 顺序拼接。
		// 位数不足视为未完成（服务端还未发该 mob 的进度）。
		if (progress.size() < mob_quotas.size() * 3)
			return false;

		for (size_t i = 0; i < mob_quotas.size(); ++i)
		{
			const std::string seg = progress.substr(i * 3, 3);
			const int val = std::atoi(seg.c_str());
			if (val < mob_quotas[i])
				return false;
		}

		return true;
	}

	const std::vector<int16_t>& QuestData::get_mob_quotas() const
	{
		return mob_quotas;
	}

	std::vector<int16_t> QuestData::list_available(int16_t level, uint16_t job, const QuestLog& log)
	{
		std::vector<int16_t> result;
		nl::node check = nl::nx::Quest["Check.img"];

		if (!check)
			return result;

		result.reserve(64);

		for (const auto& child : check)
		{
			const std::string& name = child.name();

			if (name.empty() || !std::isdigit(static_cast<unsigned char>(name[0])))
				continue;

			int16_t qid = static_cast<int16_t>(std::atoi(name.c_str()));

			if (qid <= 0)
				continue;

			if (log.is_started(qid) || log.is_completed(qid))
				continue;

			const QuestData& qdata = QuestData::get(qid);

			if (qdata.meets_requirements(level, job, log))
				result.push_back(qid);
		}

		return result;
	}
}

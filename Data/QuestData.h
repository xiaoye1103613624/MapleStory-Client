//////////////////////////////////////////////////////////////////////////////////
//	QuestData — cached quest name / summary / start requirements from String+Quest
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../Template/Cache.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ms
{
	class QuestLog;

	class QuestData : public Cache<QuestData>
	{
	public:
		// 根就绪门：img 后端 Quest 是懒根（ImgSource.cpp:66），启动/登录期若
		// nl::nx::Quest 尚未绑定就构造 QuestData 会得到空壳；沿用 SkillData::get
		// 的「空壳不进缓存」范式，由本工厂统一 ensure_root(Quest) 后再构造。
		static const QuestData& get(std::int32_t id);

		bool is_valid() const;
		explicit operator bool() const;

		int16_t get_id() const;
		const std::string& get_name() const;
		// r07：名字是否为数据侧真实名（false = 本包无 QuestInfo.name/String/Quest.img，
		// 当前 get_name() 返回的是 "Quest <id>" 兜底串）。调用方据此显示可读占位而非裸 id。
		bool has_real_name() const;
		const std::string& get_summary() const;
		// QuestInfo.img/<id>/{0,1,2…} 分状态摘要；tab 0/1/2 对应可接/进行/完成。
		const std::string& get_summary_for_tab(uint16_t tab) const;

		int16_t get_min_level() const;
		int16_t get_max_level() const;
		int32_t get_npc() const;
		// Check/<id>/1/npc（交付 NPC）；缺省回退发布 NPC。NPC 头顶标记据此区分
		// 「可接(发布NPC)」与「可交/进行中(交付NPC)」——MinMS build_index 同款口径。
		int32_t get_end_npc() const;
		int32_t get_area() const;
		const std::vector<int16_t>& get_jobs() const;
		const std::vector<int16_t>& get_prequests() const;

		// 连锁任务：QuestInfo parent + order（IDA sub_83EA05 / sub_83FEC6，"%s ( %d / %d )"）。
		const std::string& get_chain_parent() const;
		int16_t get_chain_order() const;
		int16_t get_chain_total() const;
		bool is_chain_quest() const;

		// True when player level/job/prequests allow accepting (ignores started/completed).
		bool meets_requirements(int16_t level, uint16_t job, const QuestLog& log) const;

		// True when all Check.img/<id>/1/mob kill quotas are met in the server-encoded
		// progress string (each relevant mob contributes a 3-digit zero-padded count,
		// in Check.img child order — matches s9 QuestStatus.getProgressData()).
		// Used for the NPC head "completeable" quest mark (QuestIcon/2).
		bool meets_completion(const std::string& progress) const;
		// 交付用：Check.img/<id>/1/mob 的需求计数（与 progress 每段3位一一对应）。
		const std::vector<int16_t>& get_mob_quotas() const;

		// Scan Quest/Check.img for quests the player can accept right now.
		static std::vector<int16_t> list_available(int16_t level, uint16_t job, const QuestLog& log);

	private:
		friend Cache<QuestData>;
		QuestData(int32_t questid);

		int16_t questid;
		std::string name;
		std::string summary;
		// 分状态页原文（0=可接短述、1=详细、2=进行中…）；summary 仍是它们的换行拼接以兼容旧调用。
		std::vector<std::string> pages;
		std::string chain_parent;
		int16_t chain_order;
		int16_t min_level;
		int16_t max_level;
		int32_t npc;
		int32_t end_npc;
		int32_t area;
		std::vector<int16_t> jobs;
		std::vector<int16_t> prequests;
		// Check.img/<id>/1/mob/<mobid>/count — kill quotas in child order.
		std::vector<int16_t> mob_quotas;
		bool valid;
		bool real_name; // QuestInfo/String 是否真的给了名字（false = "Quest <id>" 兜底）
	};
}

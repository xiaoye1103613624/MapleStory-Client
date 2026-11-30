//////////////////////////////////////////////////////////////////////////////////
//	SetItemData — 套装花名册（2026-11-12 装备槽位扩展 ⑤）
//////////////////////////////////////////////////////////////////////////////////
#include "SetItemData.h"

#include "../Configuration.h"
#include "../MapleStory.h"
#include "../Util/Resource/ResourceService.h"

#include <nlnx/nx.hpp>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <sstream>

namespace ms
{
	std::unordered_map<int32_t, SetItemData::Definition> SetItemData::definitions;
	std::unordered_map<int32_t, int32_t> SetItemData::item_to_set;
	std::atomic<bool> SetItemData::loaded{ false };

	bool SetItemData::is_loaded()
	{
		return loaded.load(std::memory_order_acquire);
	}

	namespace
	{
		std::string trim(const std::string& s)
		{
			size_t a = s.find_first_not_of(" \t\r\n");

			if (a == std::string::npos)
				return "";

			size_t b = s.find_last_not_of(" \t\r\n");
			return s.substr(a, b - a + 1);
		}
	}

	bool SetItemData::load_from_wz()
	{
		definitions.clear();
		item_to_set.clear();
		loaded = false;

		// 2026-11-30 启动优化：只直读 SetItemInfo.img，不再经 root(Etc)。
		// 旧实现 root(Etc) 在堆式后端会 ensure() 整个 lazy Etc 目录（大量 img），
		// 实测启动 after_music→ui 卡 24s。单文件查询绕过整根同步加载。
		nl::node root = res::ResourceService::get().query_img_file(
			res::RootId::Etc, "Etc", "SetItemInfo.img");

		if (!root)
		{
			LOG(LOG_DEBUG, "SetItemData: Etc/SetItemInfo.img not available -> txt fallback");
			return false;
		}

		// WZ Effect 属性键 → 本端 EquipStat/stat_key 白名单。
		// 未列出的键（activeSkill/Option/incMHPr/incMMPr/nbdR/incPQEXPr 等）按
		// 用户裁决跳过：本端 EquipStat 模型不支持，强导会乱码/丢属性。
		static const struct { const char* wz; const char* key; } kMap[] = {
			{ "incSTR",     "STR"     },
			{ "incDEX",     "DEX"     },
			{ "incINT",     "INT"     },
			{ "incLUK",     "LUK"     },
			{ "incMHP",     "HP"      },
			{ "incMMP",     "MP"      },
			{ "incPAD",     "WATK"    },
			{ "incMAD",     "MAGIC"   },
			{ "incPDD",     "WDEF"    },
			{ "incMDD",     "MDEF"    },
			{ "incACC",     "ACC"     },
			{ "incEVA",     "AVOID"   },
			{ "incSpeed",   "SPEED"   },
			{ "incSPEED",   "SPEED"   },
			{ "incJump",    "JUMP"    },
			{ "incJUMP",    "JUMP"    },
			{ "incAllStat", "ALLSTAT" },
			{ "damR",       "DAMAGE"  },
			{ "bdR",        "BOSS"    },
			{ "ignoreDEF",  "IGNOREDEF" },
			{ "ignorePdr",  "IGNOREDEF" },
			{ "ignoreMobpdpR", "IGNOREDEF" },
		};

		auto map_key = [](const std::string& wz) -> const char* {
			for (const auto& m : kMap)
				if (wz == m.wz)
					return m.key;
			return nullptr;
		};

		int mapped = 0;
		int skipped = 0;

		for (const auto& setnode : root)
		{
			std::string nodename = setnode.name();

			if (nodename.empty())
				continue;

			// set 名为数字（含 "-1" 特殊套装）；其余结构节点跳过。
			char c0 = nodename[0];

			if (!std::isdigit(static_cast<unsigned char>(c0)) && c0 != '-')
				continue;

			int32_t set_id = std::atoi(nodename.c_str());

			if (set_id == 0)
				continue;

			Definition def{};
			def.set_id = set_id;
			def.name = setnode["setItemName"].get_string();
			def.complete_count = static_cast<int16_t>(setnode["completeCount"].get_integer());

			// Desc/<slotKey>：OR 组展示文案（如 weapon →「…武器中选1」）。
			for (const auto& descnode : setnode["Desc"])
			{
				std::string key = descnode.name();
				std::string text = descnode.get_string();

				if (!key.empty() && !text.empty())
					def.slot_desc[key] = text;
			}

			// ItemID：平铺 INT，或嵌套 OR 组（含 representName/typeName 元数据，跳过字符串子节点）。
			std::function<void(const nl::node&)> collect_items;
			collect_items = [&](const nl::node& node) {
				for (const auto& child : node)
				{
					const std::string cname = child.name();

					if (cname == "representName" || cname == "typeName")
					{
						std::string rep = child.get_string();

						if (!rep.empty() && def.slot_desc.find("group") == def.slot_desc.end())
							def.slot_desc["group"] = rep;

						continue;
					}

					int32_t item_id = static_cast<int32_t>(child.get_integer());

					if (item_id > 0)
					{
						def.item_ids.push_back(item_id);
						item_to_set[item_id] = set_id;
						continue;
					}

					// 嵌套 LIST：继续递归（高版本 OR 组）。
					if (child.begin() != child.end())
						collect_items(child);
				}
			};
			collect_items(setnode["ItemID"]);

			// Effect 是 LIST，子节点名为件套数（"2"/"4"…），其下为 inc* 属性。
			for (const auto& tiernode : setnode["Effect"])
			{
				std::string cnt = tiernode.name();

				if (cnt.empty() || !std::isdigit(static_cast<unsigned char>(cnt[0])))
					continue;

				int16_t count = static_cast<int16_t>(std::atoi(cnt.c_str()));

				if (count <= 0)
					continue;

				for (const auto& prop : tiernode)
				{
					const char* key = map_key(prop.name());

					if (!key)
					{
						++skipped;
						continue;
					}

					Tier tier{};
					tier.count = count;
					tier.stat_key = key;
					tier.value = static_cast<int32_t>(prop.get_integer());
					def.tiers.push_back(tier);
					++mapped;
				}
			}

			definitions[set_id] = std::move(def);
		}

		loaded = !definitions.empty();
		LOG(LOG_DEBUG, "SetItemData: WZ loaded " << definitions.size() << " sets, "
			<< item_to_set.size() << " item mappings, " << mapped
			<< " supported tiers, " << skipped << " unsupported keys skipped");
		return loaded;
	}

	bool SetItemData::load(const std::string& data_dir)
	{
		definitions.clear();
		item_to_set.clear();
		loaded = false;

		std::string base = data_dir.empty() ? Configuration::get().get_data_dir() : data_dir;

		if (base.empty())
			base = "Data";

		std::ifstream file(base + "/SetItem.txt");

		if (!file.good())
		{
			// 花名册是可选增强：缺失时优雅降级，套装系统按「无套装」运行。
			LOG(LOG_DEBUG, "SetItemData: SetItem.txt not found in " << base << " -> no set bonuses");
			return false;
		}

		int32_t current_set = 0;
		std::string line;

		while (std::getline(file, line))
		{
			std::string t = trim(line);

			if (t.empty() || t[0] == '#')
				continue;

			std::istringstream ss(t);
			std::string tag;
			ss >> tag;

			if (tag == "SET")
			{
				SetItemData::Definition def{};
				ss >> def.set_id >> def.name >> def.complete_count;

				if (def.set_id <= 0)
					continue;

				definitions[def.set_id] = def;
				current_set = def.set_id;
			}
			else if (tag == "ITEM")
			{
				int32_t item_id = 0;
				ss >> item_id;

				auto it = definitions.find(current_set);

				if (item_id > 0 && it != definitions.end())
				{
					it->second.item_ids.push_back(item_id);
					item_to_set[item_id] = current_set;
				}
			}
			else if (tag == "TIER")
			{
				SetItemData::Tier tier{};
				ss >> tier.count >> tier.stat_key >> tier.value;

				auto it = definitions.find(current_set);

				if (tier.count > 0 && !tier.stat_key.empty() && it != definitions.end())
					it->second.tiers.push_back(tier);
			}
		}

		loaded = true;
		LOG(LOG_DEBUG, "SetItemData: loaded " << definitions.size() << " sets, "
			<< item_to_set.size() << " item mappings");
		return true;
	}

	int32_t SetItemData::set_of(int32_t item_id)
	{
		// 后台加载未完成时不读半写 map（setitem 解析 625 set 需 ~20s）。
		if (!is_loaded())
			return 0;
		auto it = item_to_set.find(item_id);
		return it == item_to_set.end() ? 0 : it->second;
	}

	const SetItemData::Definition* SetItemData::get(int32_t set_id)
	{
		if (!is_loaded())
			return nullptr;
		auto it = definitions.find(set_id);
		return it == definitions.end() ? nullptr : &it->second;
	}

	int16_t SetItemData::count_equipped(int32_t set_id, const std::vector<int32_t>& equipped_item_ids)
	{
		const Definition* def = get(set_id);

		if (!def)
			return 0;

		// 去重：同 itemid 穿多件（如双戒指）只计一次，与官方 completeCount 语义一致。
		std::vector<int32_t> owned;

		for (int32_t id : def->item_ids)
			if (std::find(equipped_item_ids.begin(), equipped_item_ids.end(), id) != equipped_item_ids.end())
				if (std::find(owned.begin(), owned.end(), id) == owned.end())
					owned.push_back(id);

		return static_cast<int16_t>(owned.size());
	}

	std::vector<SetItemData::Tier> SetItemData::active_tiers(int32_t set_id, int16_t equipped_count)
	{
		std::vector<Tier> out;
		const Definition* def = get(set_id);

		if (!def)
			return out;

		for (const Tier& tier : def->tiers)
			if (equipped_count >= tier.count)
				out.push_back(tier);

		return out;
	}

	size_t SetItemData::definition_count()
	{
		return definitions.size();
	}

	// ---- 服务端下发缓存（0x176，服务端权威优先）----
	std::unordered_map<int32_t, std::string> SetItemData::server_text;
	std::unordered_map<int32_t, bool> SetItemData::bonus_pending;

	void SetItemData::set_server_text(int32_t set_id, const std::string& text)
	{
		server_text[set_id] = text;
		clear_bonus_pending(set_id);
	}

	bool SetItemData::begin_bonus_request(int32_t set_id)
	{
		if (set_id <= 0)
			return false;

		if (has_server_text(set_id))
			return false;

		if (bonus_pending[set_id])
			return false;

		bonus_pending[set_id] = true;
		return true;
	}

	void SetItemData::clear_bonus_pending(int32_t set_id)
	{
		bonus_pending.erase(set_id);
	}

	std::string SetItemData::get_server_text(int32_t set_id)
	{
		auto it = server_text.find(set_id);
		return it == server_text.end() ? std::string() : it->second;
	}

	bool SetItemData::has_server_text(int32_t set_id)
	{
		auto it = server_text.find(set_id);
		return it != server_text.end() && !it->second.empty();
	}

	void SetItemData::set_server_mapping(int32_t set_id, const std::vector<int32_t>& item_ids)
	{
		// 服务端权威：直接覆盖本地 item→set（本地 WZ 取不到 SetItemInfo.img 时靠这条）
		for (int32_t id : item_ids)
			if (id > 0)
				item_to_set[id] = set_id;
		// 同时确保 definitions 里有一份最小定义，供 SetTooltip 取 name/complete_count
		auto it = definitions.find(set_id);
		if (it == definitions.end())
		{
			Definition def{};
			def.set_id = set_id;
			def.complete_count = static_cast<int16_t>(item_ids.size());
			def.item_ids = item_ids;
			definitions[set_id] = std::move(def);
		}
		else
		{
			it->second.item_ids = item_ids;
		}
	}

	void SetItemData::set_server_tier(int32_t set_id, int16_t count, const std::string& stat_key, int32_t value)
	{
		auto it = definitions.find(set_id);
		if (it == definitions.end())
			return; // set_server_mapping 应先建好 Definition

		// 服务端权威 tier：避免重复（同一 count+key 覆盖），保证可热更
		std::vector<Tier>& tiers = it->second.tiers;
		for (Tier& t : tiers)
		{
			if (t.count == count && t.stat_key == stat_key)
			{
				t.value = value;
				return;
			}
		}
		tiers.push_back(Tier{ count, stat_key, value });
	}
}

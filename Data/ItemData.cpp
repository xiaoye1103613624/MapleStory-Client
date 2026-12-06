//////////////////////////////////////////////////////////////////////////////////
//	This file is part of the continued Journey MMORPG client					//
//	Copyright (C) 2015-2019  Daniel Allendorf, Ryan Payton						//
//																				//
//	This program is free software: you can redistribute it and/or modify		//
//	it under the terms of the GNU Affero General Public License as published by	//
//	the Free Software Foundation, either version 3 of the License, or			//
//	(at your option) any later version.											//
//																				//
//	This program is distributed in the hope that it will be useful,				//
//	but WITHOUT ANY WARRANTY; without even the implied warranty of				//
//	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the				//
//	GNU Affero General Public License for more details.							//
//																				//
//	You should have received a copy of the GNU Affero General Public License	//
//	along with this program.  If not, see <https://www.gnu.org/licenses/>.		//
//////////////////////////////////////////////////////////////////////////////////
#include "ItemData.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	ItemData::ItemData(int32_t id) : itemid(id)
	{
		untradable = false;
		unique = false;
		unsellable = false;
		cashitem = false;
		summonbag = false;
		gender = 0;

		nl::node src;
		nl::node strsrc;

		std::string strprefix = "0" + std::to_string(get_item_prefix(itemid));
		std::string strid = "0" + std::to_string(itemid);
		int32_t prefix = get_prefix(itemid);

		switch (prefix)
		{
			case 1:
				category = get_eqcategory(itemid);
				src = nl::nx::Character[category][strid + ".img"]["info"];
				// 2026-12-02: mount items: Character dir=TamingMob, String/Eqp dir=Taming
				{
					const int32_t pref = get_item_prefix(itemid);
					const char* strcat = (pref == 190 || pref == 191 || pref == 199) ? "Taming" : category.c_str();
					strsrc = nl::nx::String["Eqp.img"]["Eqp"][strcat][std::to_string(itemid)];
				}
				break;
			case 2:
				category = "Consume";
				src = nl::nx::Item["Consume"][strprefix + ".img"][strid]["info"];
				strsrc = nl::nx::String["Consume.img"][std::to_string(itemid)];
				break;
			case 3:
				category = "Install";
				src = nl::nx::Item["Install"][strprefix + ".img"][strid]["info"];
				strsrc = nl::nx::String["Ins.img"][std::to_string(itemid)];
				break;
			case 4:
				category = "Etc";
				src = nl::nx::Item["Etc"][strprefix + ".img"][strid]["info"];
				strsrc = nl::nx::String["Etc.img"]["Etc"][std::to_string(itemid)];
				break;
			case 9:
				// 2026-12-03：礼包/特殊道具（9102065 等 9xxxxxx，get_prefix==9）真资源在
				// Item/Special/0910.img/<id>/icon（icon/name 直接挂 id 节点，非 info 子节点）。
				// 旧 switch 无 case 9 → src 空 → 礼包商品白格无图标。src 指向 id 节点本身，
				// 使下方 src["icon"] 能取到；strsrc 走 String/Special.img（存在则读）。
				{
					// 2026-12-03 真机修复：WZ 节点名是 7 位无前导0（"9102065"），
					// 而 strid="0"+id="09102065"（8位）会找错节点→空图标。用 to_string(itemid)。
					category = "Special";
					src = nl::nx::Item["Special"][strprefix + ".img"][std::to_string(itemid)];
					// 2026-12-03：live 无 String/Special.img，礼包名称真值在 src["name"]（如 "Pink Scooter"）。
					// strsrc 指向 src 使下方 name=src["name"] 取到，避免名称空白。
					strsrc = src;
				}
				break;
			case 5:
				// 2026-11-29：宠物（5000000+，get_item_prefix==500）真资源在
				// Item/Pet/<7位id>.img + String/Pet.img，旧逻辑一律当 Cash 读
				// Item/Cash/0500.img（不存在）→ 商店里宠物无图标/无名字/无说明。
				// Pet 下文件名是无前导 0 的 7 位 id，String 也是 Pet.img。
				if (get_item_prefix(itemid) == 500)
				{
					category = "Pet";
					src = nl::nx::Item["Pet"][std::to_string(itemid) + ".img"]["info"];
					strsrc = nl::nx::String["Pet.img"][std::to_string(itemid)];
				}
				else
				{
					category = "Cash";
					src = nl::nx::Item["Cash"][strprefix + ".img"][strid]["info"];
					strsrc = nl::nx::String["Cash.img"][std::to_string(itemid)];
				}
				break;
		}

		if (src)
		{
			icons[false] = src["icon"];
			icons[true] = src["iconRaw"];
			price = src["price"];
			untradable = src["tradeBlock"].get_bool();
			unique = src["only"].get_bool();
			no_move_to_locker = src["noMoveToLocker"].get_bool(); // 2026-12-03 原生SP_2038
			unsellable = src["notSale"].get_bool();
			cashitem = src["cash"].get_bool();
			// Wave 2a 召唤袋判定：与 s9 ItemInformationProvider.getSummonMobs
			// 同源 —— info 下存在 mob 子表（s9 逐格读 "mob/x/id|prob"）。
			// 只查节点存在性，构造期一次，不在使用路由现查。
			summonbag = static_cast<bool>(src["mob"]);
			scripted = static_cast<bool>(src["script"]);
			gender = get_item_gender(itemid);

			valid = true;
		}
		else
		{
			valid = false;
		}

		// 名称/描述来自 String 文件，与角色美术（Character/Item img）是否存在无关。
		// 部分特效戒指没有 Character img（valid=false），但 String 里有正确名称；
		// 若只在 if(src) 内加载，tooltip 拿到空 name 会误走 equip_fallback_name，
		// 只显示「戒指」这个分类名（用户 2026-11-25 实拍反馈）。
		name = strsrc["name"].get_string();
		desc = strsrc["desc"].get_string();
	}

	std::string ItemData::probe_eqcategory(int32_t id, const std::vector<const char*>& candidates) const
	{
		// 逐个候选目录探测 Character 节点是否真有这件装备。
		// 为什么必须探测而不是硬编码单一目录：live 实测同一号段会散落在
		// 多个目录（见 get_eqcategory 里的分布注释），硬编码必然漏一半，
		// 漏掉的那半会表现成「图标能显示但属性/需求等级/可升级次数全是 0」。
		std::string strid = "0" + std::to_string(id);

		for (const char* cand : candidates)
		{
			nl::node node = nl::nx::Character[cand][strid + ".img"];

			if (node)
				return cand;
		}

		// 全都没命中：回退到语义首选目录，让上层按「资源缺失」走既有降级路径。
		return candidates.empty() ? std::string() : std::string(candidates.front());
	}

	std::string ItemData::get_eqcategory(int32_t id) const
	{
		constexpr const char* categorynames[15] =
		{
			"Cap",
			"Accessory",
			"Accessory",
			"Accessory",
			"Coat",
			"Longcoat",
			"Pants",
			"Shoes",
			"Glove",
			"Shield",
			"Cape",
			"Ring",
			"Accessory",
			"Accessory",
			"Accessory"
		};

		int32_t index = get_item_prefix(id) - 100;

		// 2026-11-12 装备槽位扩展 ②③④：高版本扩展号段 → 实际目录名。
		// 这里是**客户端读装备数据的目录解析器**（ItemData.cpp:46-47 →
		// Character[category][strid+".img"] 与 String/Eqp[category]），
		// 与 EquipData.cpp 的 eqslot 映射是两件事：只改那边不改这里，
		// 会出现「能穿上但属性/islot 读不到」。
		//
		// ⚠️ 不能写成「一个前缀 = 一个目录」：Round 6 实测 live 里
		//   120xxxx 分散在 Accessory(28)/Totem(20)
		//   166xxxx 分散在 Weapon(6)/Android(2)
		//   167xxxx 分散在 Heart(9)/Weapon(3)/Android(1)
		// 因此按候选顺序**逐个探测节点是否真的存在**，命中即用。
		// 候选首位 = 语义目录（与 WZ islot 一致：To/Dr/Ht），其余为实际散落目录。
		switch (index)
		{
		case 15:	// 115xxxx 护肩 Sh
		case 18:	// 118xxxx 徽章 Ba
		case 19:	// 119xxxx 纹章 Em
			return "Accessory";
		case 16:	// 116xxxx 口袋 Po —— 2026-11-25：此前无 case，index=16 落到
					// 下面的 return ""（既非 <15 也非 30..70）→ Character[""] 取不到
					// → 空图标 / 全 0 属性 / 兜底名（用户视频 1162080 实证）。
					// 实测 live 图标在 Accessory/01162xxxx.img。
			return probe_eqcategory(id, { "Accessory" });
		case 20:	// 120xxxx 图腾 To —— 实测 Accessory / Totem 两处都有
			return probe_eqcategory(id, { "Accessory", "Totem" });
		case 61:	// 161xxxx 机械引擎 —— 实测 Mechanic（此前落 30..70 → Weapon，取不到）
		case 62:	// 162xxxx 机械臂
		case 63:	// 163xxxx 机械腿
			return probe_eqcategory(id, { "Mechanic", "Weapon" });
		case 66:	// 166xxxx 机器人 Dr —— 实测 Weapon / Android
			return probe_eqcategory(id, { "Android", "Weapon" });
		case 67:	// 167xxxx 心脏 Ht —— 实测 Heart / Weapon / Android
			return probe_eqcategory(id, { "Heart", "Weapon", "Android" });
		case 90:	// 190xxxx mount / 191xxxx saddle / 199xxxx mount-fashion: live Character/TamingMob
		case 91:
		case 99:
			return probe_eqcategory(id, { "TamingMob" });
		case 80:	// 2026-12-03：180xxxx-183xxxx 宠物装备（287个商品），index=80..83
		case 81:	// 旧 switch 未覆盖→ :225 return ""→ Character[""] 空→图标/名称空白。
		case 82:	// live 真图标在 Character/PetEquip/0180xxxx.img/info/icon（32x30）；
		case 83:	// Ring/Shield 有同 id 散落，按候选顺序以 PetEquip 为权威。
			return probe_eqcategory(id, { "PetEquip", "Ring", "Shield" });
		default:
			break;
		}

		if (index < 15)
			return categorynames[index];
		else if (index >= 30 && index <= 70)
			return "Weapon";
		else
			return "";
	}

	int32_t ItemData::get_prefix(int32_t id) const
	{
		return id / 1000000;
	}

	int32_t ItemData::get_item_prefix(int32_t id) const
	{
		return id / 10000;
	}

	int8_t ItemData::get_item_gender(int32_t id) const
	{
		const int32_t item_prefix = get_item_prefix(id);

		if ((get_prefix(id) != 1 && item_prefix != 254) || item_prefix == 119 || item_prefix == 168)
			return 2;

		const int32_t gender_digit = id / 1000 % 10;

		return (gender_digit > 1) ? 2 : gender_digit;
	}

	bool ItemData::is_valid() const
	{
		return valid;
	}

	bool ItemData::is_untradable() const
	{
		return untradable;
	}

	bool ItemData::is_unique() const
	{
		return unique;
	}

	bool ItemData::is_unsellable() const
	{
		return unsellable;
	}

	bool ItemData::is_cashitem() const
	{
		return cashitem;
	}
	bool ItemData::is_no_move_to_locker() const { return no_move_to_locker; } // 2026-12-03

	bool ItemData::is_summon_bag() const
	{
		return summonbag;
	}

	bool ItemData::is_scripted_item() const
	{
		return scripted;
	}

	ItemData::operator bool() const
	{
		return is_valid();
	}

	int32_t ItemData::get_id() const
	{
		return itemid;
	}

	int32_t ItemData::get_price() const
	{
		return price;
	}

	int8_t ItemData::get_gender() const
	{
		return gender;
	}

	const std::string& ItemData::get_name() const
	{
		return name;
	}

	const std::string& ItemData::get_desc() const
	{
		return desc;
	}

	const std::string& ItemData::get_category() const
	{
		return category;
	}

	const Texture& ItemData::get_icon(bool raw) const
	{
		return icons[raw];
	}

	const Texture& ItemData::get_display_icon(int32_t id)
	{
		// 技能书 228/229 段：icon 是通用书本，iconRaw 才是各技能专属图
		// （与掉落 MapDrops.cpp:93 的 get_icon(true) 对齐）。怪物卡 238 段沿用 raw。
		const int32_t prefix = id / 10000;
		const bool raw = (prefix == 228 || prefix == 229 || prefix == 238);
		return get(id).get_icon(raw);
	}
}
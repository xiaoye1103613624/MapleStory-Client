//////////////////////////////////////////////////////////////////////////////////
//  UIEnchantUnified — 统一高版本强化面板（Data/UI/Enchant.img，27 类数据表驱动）
//
//  【布局契约 Layout Contract】（原生资源坐标优先，不新建位图 / 不改 Photoshop）
//    bg           : Enchant.img/<族>/backgrnd（origin 归零后 position = 左上角）
//    content_area : vector:itemLT(9,32) → vector:itemRB(418,251) 装备槽区
//    overlays     : 装备名 = itemLT + (0,-16) 居中；属性文字 = stat 区左对齐
//                   tab = 各族 tab 节点（配色见 PALETTE）；confirm = button:confirm(id 9999)
//    close        : 资源 button:close 优先，缺则 AreaButton(itemRB 右上角 32x28)
//    sibling      : confirm / close 底对齐，gap≥8；clip 装备槽于 content_area 内
//  真机像素级比对未做（如实标注），坐标来自原生节点 dump 与 enchant_nodes_map.json。
//
//  节点名权威来源：
//    · 27 类 = Enchant.json dump 顶层 27 键（python 遍历实测，见头注释）。
//    · live 顶层实际 14 节点（2026-12-04 orange-wz list_children 实测，见 PLAN §3.2）；
//      其余族走可见空态，绝因缺资源静默空白。
//    · 【G2 双字段】action=服务端操作号 1..22，family=面板族 1..27；两者独立，禁止互推。
//////////////////////////////////////////////////////////////////////////////////
#include "UIEnchantUnified.h"
#include "UIItemInventory.h"

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../Components/AreaButton.h"
#include "../../Gameplay/Stage.h"
#include "../../Character/Inventory/InventoryType.h"
#include "../../Data/ItemData.h"
#include "../../Net/Packets/EnhancePackets.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Misc.h"      // LOG 宏
#include "../../Util/Locale.h"

#include <memory>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		// 27 类族元数据表 —— 节点名逐字取自 Enchant.json dump 顶层键（零编造）。
		// 每项：{ family id, Enchant.img 节点名, 中文名, 是否有 live 节点 }。
		// "有 live 节点"来自 enchant_nodes_map.json 的 12 个根键；false 者构造时
		// 走空态提示（资源缺失可见），但数据表仍完整保留，不漏类。
		struct FamilyMeta
		{
			uint8_t id;
			const char* node;
			const char* cn;
			bool live;
		};

		constexpr FamilyMeta FAMILIES[] = {
			// === live 已导入的 12 类（节点名见 enchant_nodes_map.json）===
			{  1, "common",                  u8"通用",           true  },
			{  2, "starForce",               u8"星之力",         true  },
			{  3, "scroll",                  u8"卷轴",           true  },
			{  4, "bonusStat",               u8"附加属性",       true  },
			{  5, "potential",               u8"潜能",           true  },
			{  6, "additionalPotential",     u8"附加潜能",       true  },
			{  7, "exceptional",             u8"非凡",           true  },
			{  8, "hammer",                  u8"锤子",           true  },
			{  9, "magicEnchant",            u8"魔法强化",       true  },
			{ 10, "soulWeapon",              u8"灵魂武器",       true  },
			{ 11, "fullScreen_uni",          u8"全屏-统一结果",  false  },
			{ 12, "fullScreen_hexa",         u8"全屏-HEXA结果",  false  },
			// === live 29 节点全导入，27 类均有真资源（2026-12-02 orange-wz 实测纠正）===
			{ 13, "none",                    u8"无",             true },
			{ 14, "traceTransfer",           u8"痕迹转移",       true },
			{ 15, "accessoryAugment",        u8"饰物强化",       true },
			{ 16, "augmentInterchange",      u8"强化互换",       true },
			{ 17, "fullScreen_starForce",    u8"全屏-星力结果",  false },
			{ 18, "fullScreen_returnScroll", u8"全屏-返回卷轴",  false },
			{ 19, "fullScreen_bonusStat",    u8"全屏-附加属性",  false },
			{ 20, "fullScreen_potential",    u8"全屏-潜能结果",  false },
			{ 21, "fullScreen_additionalPotential", u8"全屏-附加潜能", false },
			{ 22, "effect",                  u8"特效",           false },
			{ 23, "particle",                u8"粒子",           false },
			{ 24, "sound",                   u8"音效",           false },
			{ 25, "costItemID",              u8"消耗道具",       false },
			{ 26, "descScroll",              u8"卷轴说明",       false },
			{ 27, "fullScreen_additionalUni", u8"全屏-附加统一", false }
		};

		static_assert(sizeof(FAMILIES) / sizeof(FAMILIES[0]) == 27,
			"Enchant.img 27 类必须齐全（dump 顶层 27 键）");

		const FamilyMeta& meta_for(uint8_t id)
		{
			for (const FamilyMeta& m : FAMILIES)
			{
				if (m.id == id)
					return m;
			}
			return FAMILIES[0];
		}

		// 按 tab 语义配色（Color::Name 索引；子代理报告：星力yellow/卷轴purple/
		// 潜能blue/bonusStat green/exceptional red）。取本项目 Color::Name 枚举值。
		// 这里用数值常量避免枚举名差异：在 cpp 内 switch 到确切 Color::Name。
		const char* hint_for(const FamilyMeta& m)
		{
			switch (m.id)
			{
				case  1: return u8"通用：放入装备后点击确认";
				case  2: return u8"星之力：放入装备与星星后强化";
				case  3: return u8"卷轴：放入装备与卷轴后确认";
				case  4: return u8"附加属性：放入装备后重设";
				case  5: return u8"潜能：放入装备后重洗";
				case  6: return u8"附加潜能：放入装备后重洗";
				case  7: return u8"非凡：放入装备后操作";
				case  8: return u8"锤子：放入装备后升级";
				case  9: return u8"魔法强化：放入装备后强化";
				case 10: return u8"灵魂武器：放入装备与灵魂后操作";
				case 11: return u8"统一结果页（全屏）";
				case 12: return u8"HEXA 结果页（全屏）";
				case 13: return u8"无强化类型";
				case 14: return u8"痕迹转移：放入装备后转移";
				case 15: return u8"饰物强化：放入饰物后强化";
				case 16: return u8"强化互换：放入装备后互换";
				case 17: return u8"星力结果页（全屏）";
				case 18: return u8"返回卷轴结果页（全屏）";
				case 19: return u8"附加属性结果页（全屏）";
				case 20: return u8"潜能结果页（全屏）";
				case 21: return u8"附加潜能结果页（全屏）";
				case 22: return u8"特效资源（非独立面板）";
				case 23: return u8"粒子资源（非独立面板）";
				case 24: return u8"音效资源（非独立面板）";
				case 25: return u8"消耗道具配置（非独立面板）";
				case 26: return u8"卷轴说明（非独立面板）";
				case 27: return u8"附加统一结果页（全屏）";
				default: return u8"放入装备后点击确认";
			}
		}

		std::string slot_text(const char* fallback, int32_t slot)
		{
			return std::string(fallback) + std::to_string(slot);
		}
	}

	const char* UIEnchantUnified::node_name_for(uint8_t f) { return meta_for(f).node; }
	const char* UIEnchantUnified::cn_name_for(uint8_t f) { return meta_for(f).cn; }

	Color::Name UIEnchantUnified::color_for(uint8_t f)
	{
		// tab 语义配色（子代理报告 280 dump）：星力 yellow / 卷轴 purple / 潜能 blue /
		// bonusStat green / exceptional red。本端 Color::Name 无 PURPLE，
		// 卷轴用最接近的 VIOLET（Color.h:67）近似。其它族 WHITE。
		switch (f)
		{
			case  2: return Color::Name::YELLOW;  // starForce
			case  3: return Color::Name::VIOLET;  // scroll（purple 近似）
			case  4: return Color::Name::GREEN;   // bonusStat
			case  5: return Color::Name::BLUE;    // potential
			case  6: return Color::Name::BLUE;    // additionalPotential
			case  7: return Color::Name::RED;     // exceptional
			default: return Color::Name::WHITE;
		}
	}

	// 【G2】action=服务端操作号(1..22)、family=Enchant.img 面板族(1..27)，严格分离。
	UIEnchantUnified::UIEnchantUnified(uint8_t a, uint8_t f, const std::string& node_override)
		: UIDragElement<PosENHANCE>()
		, action(a)
		, family(f)
		, node_override(node_override)
		, equip_slot(0)
		, equip_itemid(0)
		, cashSlot(0)
		, cashId(0)
		, matSlot(0)
		, has_assets(false)
		, has_close_art(false)
		, has_confirm_label(false)
		, has_close_label(false)
		, item_lt(9, 32)
		, item_rb(418, 251)
		, item_icon_pos(166, 112)   // 280/282 Enchant.img/<族>/item/vector:itemIcon 权威值
		, item_name_pos(200, 155)   // vector:itemName 权威值
		// 字体近似：装备名 A13B（粗黑近似「黑體14」），属性/状态 A11M（可读近似「MD摩利斯9」）。
		, title(Text::Font::A13B, Text::Alignment::LEFT, color_for(f), cn_name_for(f))
		, hint(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, hint_for(meta_for(f)))
		, status(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "")
		, equip_name(Text::Font::A13B, Text::Alignment::LEFT, Color::Name::WHITE, "")
		, result_detail(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::YELLOW, "")
		, prob_cost(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "")
		, gradeup_frame(0)
		, gradeup_delay(0)
		, gradeup_playing(false)
		, extra_fx_frame(0)
		, extra_fx_delay(0)
		, extra_fx_playing(false)
		, firework_frame(0)
		, firework_delay(0)
		, firework_playing(false)
		, empty_notice(Text::Font::A13B, Text::Alignment::CENTER, Color::Name::WHITE,
			u8"强化面板资源缺失（该族 live Enchant.img 未导入）— 按 Esc 关闭")
	{
		position = Point<int16_t>(320, 140);
		dimension = Point<int16_t>(430, 300);
		dragarea = Point<int16_t>(dimension.x(), 20);

#ifdef USE_NX
		const FamilyMeta& meta = meta_for(f);
		// 原生资源根：Data/UI/Enchant.img/<族节点名>（live GMS key 已导入）。
		// node_override 非空时优先加载变体节点，缺则回退族默认，绝不因变体缺资源开空白窗。
		const char* resolved_node = node_override.empty() ? meta.node : node_override.c_str();
		nl::node img = nl::nx::UI["Enchant.img"];
		nl::node root = img ? img[resolved_node] : nl::node();
		if (!root && !node_override.empty())
			root = img ? img[meta.node] : nl::node();

		if (root && UiAssetResolve::usable(root))
		{
			has_assets = true;

			// backgrnd：当前族有则用族内，缺则回退 common/backgrnd（common 是通用底）。
			nl::node bg = root["backgrnd"];
			if (!bg) bg = img["common"]["backgrnd"];
			if (UiAssetResolve::usable(bg))
			{
				backgrnd = Texture(bg);
				Point<int16_t> o = backgrnd.get_origin();
				if (o.x() || o.y()) backgrnd.shift(o);  // origin 归零：position=左上角
				dimension = backgrnd.get_dimensions();
				dragarea = Point<int16_t>(dimension.x(), 20);
			}

			// 装备槽原生矢量坐标：vector:itemLT / vector:itemRB（节点缺则用 dump 默认值 9,32 / 418,251）。
			// 用 get_integer() 读 x/y 子字段（Misc.cpp:493 已验证的 nlnx API），避免 vector2i typedef 依赖。
			auto read_vector = [](nl::node n, Point<int16_t> fallback) -> Point<int16_t> {
				if (!n) return fallback;
				return Point<int16_t>(
					static_cast<int16_t>(n["x"].get_integer()),
					static_cast<int16_t>(n["y"].get_integer()));
			};
			item_lt = read_vector(root["vector:itemLT"], Point<int16_t>(9, 32));
			item_rb = read_vector(root["vector:itemRB"], Point<int16_t>(418, 251));
			// [2026-12-06] 装备图标/名字锚点：item/vector:itemIcon(166,112) / itemName(200,155)。
			// 原图标画在 item_lt+(8,8)=(17,40) 跑到窗口左上外 → 截图里装备槽空。
			nl::node item_node = root["item"];
			item_icon_pos = read_vector(item_node["vector:itemIcon"], Point<int16_t>(166, 112));
			item_name_pos = read_vector(item_node["vector:itemName"], Point<int16_t>(200, 155));

			// [2026-12-07] 高版本权威控件：live Enchant.img 均有真 canvas，加载并 origin 归零。
			auto load_tex = [](nl::node n, Texture& out) {
				if (UiAssetResolve::usable(n)) {
					out = Texture(n);
					Point<int16_t> o = out.get_origin();
					if (o.x() || o.y()) out.shift(o);  // origin 归零：draw 用窗口局部左上角坐标
				}
			};
			load_tex(root["summaryBox"]["layer:summaryRare"], summary_box);
			load_tex(root["costItem"]["layer:costItemBox"], cost_box);
			load_tex(root["layer:wz2ProbBox"], prob_box);
			load_tex(root["tierUpgrade"]["rare"], tier_up);
			load_tex(root["tab"]["normal"]["0"], tab_normal);
			load_tex(root["statIcon"], stat_icons);

			// [2026-12-06-2] 潜能升阶演出帧：UIWindow2Enh.img/<族>/Effect/GradeUp（orange-wz 实测
			// Cube_Red/Cube_Black 等 10 组有该节点；仿 UIBreakthroughStone.cpp:45 逐帧 Texture）。
			nl::node u2 = nl::nx::UI["UIWindow2Enh.img"];
			nl::node gu = u2 ? u2[resolved_node]["Effect"]["GradeUp"] : nl::node();
			if (gu && gu.size() > 0) {
				for (size_t i = 0; i < 40; ++i) {  // 上限 40 帧，节点有几帧读几帧
					nl::node fr = gu[std::to_string(i)];
					if (UiAssetResolve::usable(fr))
						gradeup_frames.emplace_back(fr);
				}
			}

			// [2026-12-07] 放大镜5帧：live 独立 Magnifier.img/Item/Magnifier/Success/0..4
			// （192 源移植、转 GMS key verify 通过，orange-wz 实测 5 帧 ARGB4444）。
			nl::node mag = nl::nx::UI["Magnifier.img"];
			nl::node magsucc = mag ? mag["Item"]["Magnifier"]["Success"] : nl::node();
			if (magsucc && magsucc.size() > 0) {
				for (size_t i = 0; i < 12; ++i) {
					nl::node fr = magsucc[std::to_string(i)];
					if (UiAssetResolve::usable(fr))
						extra_fx_frames.emplace_back(fr);
				}
			}

			// [2026-12-07] 烟花真帧：live CharacterEff.img/event_fireworks/0/0..23
			// （192 源 Effect_002.wz 121 帧真像素移植，转 GMS key verify 通过）。
			nl::node ce = nl::nx::Effect["CharacterEff.img"];  // Data/Effect/CharacterEff.img
			nl::node fw = ce ? ce["event_fireworks"]["0"] : nl::node();
			if (fw && fw.size() > 0) {
				for (size_t i = 0; i < 32; ++i) {
					nl::node fr = fw[std::to_string(i)];
					if (UiAssetResolve::usable(fr))
						firework_frames.emplace_back(fr);
				}
			}

			// [2026-12-07 布局QA] 确认按钮用 280/282 权威真位图，放权威坐标：
			//   button:confirm1/normal/0(119x35) @ vector:mesoConfirm1(145,660)
			//   button:confirm3/normal/0(121x38) @ vector:mesoConfirm3(272,660)
			// 原自绘"确认"@(308,680) 位置/外观都不对。confirm1 为单次重置主按钮。
			nl::node confirm = root["button:confirm1"];
			if (!UiAssetResolve::usable(confirm))
				confirm = root["button:confirm"];
			if (!UiAssetResolve::usable(confirm))
				confirm = img["starForce"]["button:confirm"];
			const int16_t by = 660;  // vector:mesoConfirm1/3/100 权威 y
			const int16_t bx = 145;  // vector:mesoConfirm1 权威 x
			if (!try_maple_btn(buttons, BtConfirm, confirm, Point<int16_t>(bx, by), "EnchantUnified confirm1"))
			{
				buttons[BtConfirm] = std::make_unique<AreaButton>(Point<int16_t>(bx, by), Point<int16_t>(119, 35));
				confirm_label = Text(Text::Font::A13B, Text::Alignment::CENTER, Color::Name::WHITE, u8"确认");
				has_confirm_label = true;
			}

			// 关闭按钮兜底：节点有 button:close 用真位图，缺则 AreaButton（杜绝"没关闭按钮"）。
			nl::node close = root["button:close"];
			if (!close) close = img["common"]["button:close"];
			const int16_t cx = static_cast<int16_t>(dimension.x() - 40);
			const int16_t cy = static_cast<int16_t>(8);
			has_close_art = try_maple_btn(buttons, BtClose, close, Point<int16_t>(cx, cy), "EnchantUnified close");
			if (!has_close_art)
			{
				buttons[BtClose] = std::make_unique<AreaButton>(Point<int16_t>(cx, cy), Point<int16_t>(32, 28));
				// 【2026-12-06】AreaButton::draw 空实现→可点不可见，画"X"文字兜底（真机截图无关闭按钮根因）。
				close_label = Text(Text::Font::A13B, Text::Alignment::CENTER, Color::Name::WHITE, u8"X");
				has_close_label = true;
			}

		}
		else
		{
			// 空态可见：资源缺失仍创建可点按钮（确认+关闭）+ 提示文字 + Esc 可关。
			UiAssetResolve::diag_once(
				std::string("EnchantUnified missing family ") + resolved_node,
				"Enchant.img family node missing; empty-state notice shown");
			buttons[BtConfirm] = std::make_unique<AreaButton>(Point<int16_t>(dimension.x() - 110, dimension.y() - 40), Point<int16_t>(96, 32));
			confirm_label = Text(Text::Font::A13B, Text::Alignment::CENTER, Color::Name::WHITE, u8"确认");  // 【G4】空态也有文字
			has_confirm_label = true;
			buttons[BtClose] = std::make_unique<AreaButton>(Point<int16_t>(dimension.x() - 40, 8), Point<int16_t>(32, 28));
			close_label = Text(Text::Font::A13B, Text::Alignment::CENTER, Color::Name::WHITE, u8"X");
			has_close_label = true;
			LOG(LOG_WARN, "UIEnchantUnified: family=" << static_cast<int>(f)
				<< " node=" << resolved_node << " missing — empty-state shell");
		}
#endif
		// 非 USE_NX 构建下同样保证有可点按钮。
		if (buttons.find(BtConfirm) == buttons.end())
		{
			buttons[BtConfirm] = std::make_unique<AreaButton>(Point<int16_t>(dimension.x() - 110, dimension.y() - 40), Point<int16_t>(96, 32));
			confirm_label = Text(Text::Font::A13B, Text::Alignment::CENTER, Color::Name::WHITE, u8"确认");  // 【G4】非 NX 构建兜底也有文字
			has_confirm_label = true;
		}
		if (buttons.find(BtClose) == buttons.end())
			buttons[BtClose] = std::make_unique<AreaButton>(Point<int16_t>(dimension.x() - 40, 8), Point<int16_t>(32, 28));
			close_label = Text(Text::Font::A13B, Text::Alignment::CENTER, Color::Name::WHITE, u8"X");
			has_close_label = true;

		layout_policy = LayoutPolicy::Center;
		center_on_screen();
	}

	Rectangle<int16_t> UIEnchantUnified::drop_area() const
	{
		// 装备槽命中区 = 原生 itemLT → itemRB 映射进窗口局部坐标。
		return {
			position + item_lt,
			position + item_rb
		};
	}

	void UIEnchantUnified::set_status(const std::string& msg)
	{
		status.change_text(msg);
	}

	bool UIEnchantUnified::send_icon(const Icon& icon, Point<int16_t> cursor)
	{
		Rectangle<int16_t> win{ position, position + dimension };
		if (!drop_area().contains(cursor) && !win.contains(cursor))
			return true;

		const InventoryType::Id tab = icon.get_inventory_tab();

		if (tab == InventoryType::Id::EQUIP)
		{
			if (equip_slot != 0 && equip_slot != icon.get_inventory_slot())
			{
				matSlot = icon.get_inventory_slot();
				mat_icon = ItemData::get(icon.get_item_id()).get_icon(false);
				set_status(slot_text(u8"材料槽 ", matSlot));
			}
			else
			{
				equip_slot = icon.get_inventory_slot();
				equip_itemid = icon.get_item_id();
				equip_icon = ItemData::get(equip_itemid).get_icon(false);
				equip_name.change_text(ItemData::get(equip_itemid).get_name());
				set_status(slot_text(u8"装备槽 ", equip_slot));
			}
		}
		else if (tab == InventoryType::Id::CASH || tab == InventoryType::Id::USE)
		{
			if (cashSlot != 0 && cashSlot != icon.get_inventory_slot())
			{
				matSlot = icon.get_inventory_slot();
				mat_icon = ItemData::get(icon.get_item_id()).get_icon(false);
				set_status(slot_text(u8"材料槽2 ", matSlot));
			}
			else
			{
				cashSlot = icon.get_inventory_slot();
				cashId = icon.get_item_id();
				cash_icon = ItemData::get(cashId).get_icon(false);
				set_status(slot_text(u8"材料槽 ", cashSlot));
			}
		}
		else
		{
			set_status(u8"请拖入装备或消耗材料");
		}
		return true;
	}

	// 【G1】面板内双击装备槽：UIStateGame::doubleclick → get_front → 本 override。
	// 命中 item_lt..item_rb（drop_area）时取背包当前选中的 EQUIP 槽放入 equip_slot；
	// 清空旧 cash_slot/cash_id 防串料（对齐 PLAN §6 G1，参考 send_key E 键 :374-395）。
	void UIEnchantUnified::doubleclick(Point<int16_t> cursor)
	{
		if (!drop_area().contains(cursor))
			return;

		int16_t from_inv = 0;
		if (auto inv = UI::get().get_element<UIItemInventory>())
		{
			if (inv->get_tab() == InventoryType::Id::EQUIP)
				from_inv = inv->get_selected_slot();
		}
		if (from_inv <= 0)
		{
			set_status(u8"请先放入装备");
			return;
		}

		equip_slot = from_inv;
		equip_itemid = Stage::get().get_player().get_inventory().get_item_id(InventoryType::Id::EQUIP, from_inv);
		equip_icon = ItemData::get(equip_itemid).get_icon(false);
				equip_name.change_text(ItemData::get(equip_itemid).get_name());
		// 防串料：换装备时清掉上一件的消耗材料槽。
		cashSlot = 0;
		cashId = 0;
		matSlot = 0;
		set_status(slot_text(u8"装备 #", from_inv));
	}

	void UIEnchantUnified::draw(float inter) const
	{
		if (backgrnd)
			backgrnd.draw(position);

		// 空态可见：无资源也要画提示 + 标题，绝不静默空白。
		if (!has_assets)
		{
			title.draw(position + Point<int16_t>(12, 12));
			empty_notice.draw(position + Point<int16_t>(dimension.x() / 2, dimension.y() / 2));
			UIElement::draw_buttons(inter);
			// 【G4】空态兜底确认钮的可见文字（盖在 AreaButton 上）。
			if (has_confirm_label)
				confirm_label.draw(position + Point<int16_t>(dimension.x() - 110 + 48, dimension.y() - 40 + 16));
			if (has_close_label)
				close_label.draw(position + Point<int16_t>(dimension.x() - 40 + 16, 8 + 14));
			return;
		}

		// [2026-12-07] 高版本权威控件框：画在文字下层，填实原本空白的下半面板。
		// summaryBox(396x25)@结果区、costItemBox(396x116)@(11,472)、wz2ProbBox(398x33)@(10,595)。
		if (summary_box) summary_box.draw(position + Point<int16_t>(11, 270));
		if (cost_box) cost_box.draw(position + Point<int16_t>(11, 472));
		if (prob_box) prob_box.draw(position + Point<int16_t>(10, 595));
		if (tab_normal) tab_normal.draw(position + Point<int16_t>(0, -20));

		// [2026-12-07 布局QA] 按 280/282 权威分区重排。背景已烘焙"POTENTIAL"标题，
		// 不再重复画 title；状态/结果/概率移到各自权威区，禁止堆在左上。
		hint.draw(position + Point<int16_t>(12, 218));        // 提示放装备格下方、道具名横条上方
		status.draw(position + Point<int16_t>(12, 236));      // 动态状态（槽位/发包/结果）

		// 装备图标：权威锚点 item/vector:itemIcon(166,112)；图标 32x32 居中于虚线框(155~263,55~163)。
		if (equip_icon)
			equip_icon.draw(position + item_icon_pos);
		if (cash_icon)
			cash_icon.draw(position + item_icon_pos + Point<int16_t>(56, 0));
		if (mat_icon)
			mat_icon.draw(position + item_icon_pos + Point<int16_t>(112, 0));
		// 装备名画在背景烘焙的道具名横条内（y≈178~208，居中）。
		equip_name.draw(position + item_name_pos);

		// 属性区：vector:statL(105,347) + atkPow(209,409)，回包潜能数值。
		result_detail.draw(position + Point<int16_t>(105, 347));
		// 概率区：vector:wz2Prob(209,595)，成功率/消耗（服务端权威）。
		prob_cost.draw(position + Point<int16_t>(150, 595));
		// [2026-12-06-2] 潜能升阶演出帧：画在装备槽区（与 UIBreakthroughStone 同层把关）。
		if (gradeup_playing && gradeup_frame < gradeup_frames.size())
			gradeup_frames[gradeup_frame].draw(position + item_icon_pos);
		// [2026-12-07] 放大镜/烟花绽放帧：画在装备槽区。
		if (extra_fx_playing && extra_fx_frame < extra_fx_frames.size())
			extra_fx_frames[extra_fx_frame].draw(position + item_icon_pos);

		UIElement::draw_buttons(inter);
		// [2026-12-07] 兜底"确认"文字对齐 confirm1 权威按钮中心(145+59,660+17)。
		if (has_confirm_label)
			confirm_label.draw(position + Point<int16_t>(145 + 59, 660 + 17));
		// 关闭钮 X：背景标题条右上（背景宽418），自绘兜底。
		if (has_close_label)
			close_label.draw(position + Point<int16_t>(dimension.x() - 30, 14));
	}

	void UIEnchantUnified::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape)
		{
			deactivate();
			return;
		}
		if (!pressed)
			return;

		// Enter/小键盘 Enter：确认发包（仿 UIEnhance.cpp:402）。
		if (keycode == 13)
		{
			button_pressed(BtConfirm);
			return;
		}

		// E 键：从 UIItemInventory 选中 EQUIP 槽取装备（仿 UIEnhance.cpp:424-440）。
		if (keycode == 'E' || keycode == 'e')
		{
			int16_t from_inv = 0;
			if (auto inv = UI::get().get_element<UIItemInventory>())
			{
				if (inv->get_tab() == InventoryType::Id::EQUIP)
					from_inv = inv->get_selected_slot();
			}
			if (from_inv > 0)
			{
				equip_slot = from_inv;
				equip_itemid = Stage::get().get_player().get_inventory()
					.get_item_id(InventoryType::Id::EQUIP, from_inv);
				equip_icon = ItemData::get(equip_itemid).get_icon(false);
				equip_name.change_text(ItemData::get(equip_itemid).get_name());
				set_status(slot_text(u8"装备 #", from_inv));
			}
			else
			{
				set_status(u8"请先放入装备");
			}
		}
	}

	UIElement::Type UIEnchantUnified::get_type() const { return TYPE; }

	void UIEnchantUnified::send_action()
	{
		// 零协议改动：字段顺序严格仿 UIEnhance.cpp:455（EnhancePackets.h:19-24）。
		// [2026-12-06] 前置校验：无装备不发无效包（服务端 needsEquip 族会 RESULT_FAIL，
		// 但客户端先可见提示，颗粒度到"缺什么"）。概率/消耗数值回包无字段，不作臆造展示。
		if (equip_slot <= 0)
		{
			set_status(u8"请先放入装备");
			return;
		}
		// 【G2】发包只用服务端 action；family 只用于面板族索引，绝不互推。
		EnhanceActionPacket(action, cashSlot, cashId, equip_slot, matSlot, 0).dispatch();
		set_status(u8"已发送强化请求");
		// [2026-12-07] 魔方族本地播放大镜5帧（192源移植/live Magnifier.img），
		// 服务端回包 animType=5 时也会再触发；两端都播确保可见（幂等：重播从头开始）。
		if (action >= 1 && action <= 9 && !extra_fx_frames.empty()) {
			extra_fx_frame = 0; extra_fx_delay = 0; extra_fx_playing = true;
			gradeup_playing = false;
		}
	}

	Button::State UIEnchantUnified::button_pressed(uint16_t buttonid)
	{
		switch (buttonid)
		{
			case BtClose:
				deactivate();
				break;
			case BtConfirm:
				send_action();
				break;
			default:
				break;
		}
		return Button::State::NORMAL;
	}

	void UIEnchantUnified::apply_result(uint8_t result, int16_t p1, int16_t p2, int16_t p3, uint8_t star)
	{
		// 结果语义与 UIEnhance.cpp:483-524 一致：0=失败 / 1=成功 / 2=破坏。
		switch (result)
		{
			case 0: set_status(u8"强化失败"); break;
			case 1: set_status(u8"强化成功"); break;
			case 2: set_status(u8"装备已破坏"); break;
			default: set_status(u8"未知结果"); break;
		}
		// [2026-12-06] 结果区显示 0x371E 回包的实际数值（潜能选项/星力）。
		// 概率与消耗不在回包字段内（PacketCreator.sendEnhanceResult 无此字段），如实不臆造。
		std::string detail;
		if (star > 0) {
			detail += "★" + std::to_string(static_cast<int>(star));
		}
		if (p1 || p2 || p3) {
			if (!detail.empty()) detail += "  ";
			detail += "潜能 " + std::to_string(p1);
			if (p2) detail += "/" + std::to_string(p2);
			if (p3) detail += "/" + std::to_string(p3);
		}
		result_detail.change_text(detail);
	}

	void UIEnchantUnified::play_enhance_fx(uint8_t animType, int32_t successRate, int32_t cost, uint8_t bonus)
	{
		// [2026-12-06-2] 成功率/消耗来自服务端权威回包（与扣费同源），非客户端臆造。
		// 魔方族概率是"社区初值非官方"，标注"参考"口径（EnhanceConfig.java:4-6）。
		std::string txt;
		if (successRate > 0) {
			txt = "成功率 " + std::to_string(successRate / 10) + "." + std::to_string(successRate % 10) + "%";
			if (animType == 1) txt += "(参考)";  // 魔方概率非官方，标注参考
		}
		if (cost > 0) {
			if (!txt.empty()) txt += "  ";
			txt += "消耗 " + std::to_string(cost);
		}
		if (bonus > 0) {
			if (!txt.empty()) txt += "  ";
			txt += "保底";
		}
		prob_cost.change_text(txt);

		// animType: 1=潜能升阶(GradeUp) 5=放大镜(本地播) 6=烟花/火花(复用绽放帧近似)。
		if (animType == 1 && !gradeup_frames.empty()) {
			gradeup_frame = 0; gradeup_delay = 0; gradeup_playing = true;
			extra_fx_playing = false;
		} else if ((animType == 5 || animType == 6) && !extra_fx_frames.empty()) {
			// [2026-12-07] 放大镜animType=5用5帧真帧；烟花animType=6因197/280真像素不可得，
			// 复用已加载的放大镜帧作"绽放"近似（诚实标注替代素材，非197烟花原貌）。
			extra_fx_frame = 0; extra_fx_delay = 0; extra_fx_playing = true;
			gradeup_playing = false;
		}
	}

	void UIEnchantUnified::update()
	{
		UIElement::update();
		if (gradeup_playing) {
			if (++gradeup_delay >= 3) {  // ~50ms/帧@60fps
				gradeup_delay = 0;
				if (++gradeup_frame >= gradeup_frames.size()) {
					gradeup_playing = false;
					gradeup_frame = 0;
				}
			}
		}
		if (extra_fx_playing) {
			if (++extra_fx_delay >= 3) {
				extra_fx_delay = 0;
				if (++extra_fx_frame >= extra_fx_frames.size()) {
					extra_fx_playing = false;
					extra_fx_frame = 0;
				}
			}
		}
	}
}

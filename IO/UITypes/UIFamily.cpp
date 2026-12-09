////////////////////////////////////////////////////////////////////////////////
//	学院（Family）UI + OPEN_FAMILY 出站 —— 2026-11-07 原生「学院.png」重排
//	W2（2026-11-20）：复核 Family 节点 / 特权翻页 / FamilyUse；禁 SoftKey 弹窗。
////////////////////////////////////////////////////////////////////////////////
#include "UIFamily.h"
#include "UICharInfo.h"
#include "UIChatBar.h"
#include "UIFamilyTree.h"
#include "UINotice.h"

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../../Character/FamilyModel.h"
#include "../../Net/Packets/FamilyPackets.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/UiWindowOpen.h"
#include "../../Util/Misc.h"

#include "../../Util/Locale.h"
#include <cstdio>
#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		void chat_hint(const char* key)
		{
			auto chatbar = UI::get().get_element<UIChatBar>();
			if (!chatbar)
				chatbar = UI::get().emplace<UIChatBar>();
			if (chatbar)
			{
				chatbar->toggle_input(true);
				chatbar->show_message(Locale::text(key).c_str(),
					UIChatBar::MessageType::YELLOW);
			}
		}

		// s9 desc 里的 #c 色标与 \\n 转义：loadFamily 下发的是原文（含 "#c1.5倍#"
		// 高亮标记与换行）。窗内先按行拆分并剥掉成对 #c...# 标记体（保留内容），
		// 与原生观感一致（原生用色字，本端先保文字正确）。
		std::vector<std::string> split_priv_desc(const std::string& raw)
		{
			std::vector<std::string> lines;
			std::string cur;
			for (size_t i = 0; i < raw.size(); i++)
			{
				char c = raw[i];
				if (c == '\\' && i + 1 < raw.size() && raw[i + 1] == 'n')
				{
					lines.push_back(cur);
					cur.clear();
					++i;
					continue;
				}
				if (c == '#' && i + 1 < raw.size() && raw[i + 1] == 'c')
				{
					i += 1;
					continue;
				}
				if (c == '#')
					continue;
				cur += c;
			}
			lines.push_back(cur);
			return lines;
		}
	}

	UIFamily::UIFamily() : has_assets(false),
		banner_label(Text::Font::A12B, Text::Alignment::CENTER, Color::Name::WHITE),
		precept_label(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK),
		junior_label(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::BLACK),
		rep_label(Text::Font::A12M, Text::Alignment::RIGHT, Color::Name::BLACK),
		today_label(Text::Font::A12M, Text::Alignment::RIGHT, Color::Name::BLACK),
		// 四源深核 2026-11-24：原生标题走 get_basic_font(6) 褐色大字（Angel Draw@0x808f28 /
		// 095 FONT_BASIC_RED@0x7b5136 / 192 @0x1235d1a），非普通黑色小字。用 A12B+TOBACCOBROWN 近似。
		// 四源深核 2026-11-24：「名人冒险家特权」标题已烘焙在 backgrnd.png 内，
		// 这里只画动态页码 [nn/NN]，右对齐贴标题右侧，不再重复画标题文字。
		priv_title_label(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::TOBACCOBROWN),
		priv_name_label(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::BLACK),
		priv_cost_label(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::BLACK),
		priv_limit_label(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::BLACK),
		priv_desc_label(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, "", 196)
	{
		position = Point<int16_t>(280, 60);
		dimension = Point<int16_t>(224, 392);
		dragarea = Point<int16_t>(224, 20);

#ifdef USE_NX
		nl::node root = UiAssetResolve::window("Family");
		if (!root)
		{
			LOG(LOG_WARN, "UIFamily: missing — SoftKey shell 预留");
			active = false;
			return;
		}
		has_assets = true;
		if (root["backgrnd"]) {
			backgrnd = Texture(root["backgrnd"]);
			Point<int16_t> o = backgrnd.get_origin();
			if (o.x() || o.y()) backgrnd.shift(o);
			dimension = backgrnd.get_dimensions();
			dragarea = Point<int16_t>(dimension.x(), 20);
		}
		auto put = [&](Buttons id, const char* name, int16_t x, int16_t y) {
			if (root[name]) buttons[id] = std::make_unique<MapleButton>(root[name], Point<int16_t>(x, y));
		};
		// 落位 = academy_top/priv_3x 实测行带；IMG Family 子树橙色-wz 复核 2026-11-20。
		put(BtClose, "BtClose", static_cast<int16_t>(dimension.x() - 21), 5);
		// beidou083 OnCreate@0x808a11 id1000 BtOK 权威 (93,368)；本端原 (92,366) dx=-1/dy=-2，
		// 2026-12-08 组件定位审计对齐（同窗其余按钮 a4/a5=top-left 语义已逐值验证）。
		put(BtOK, "BtOK", 93, 368);
		// 四源深核 2026-11-24：Angel OnCreate@0x80862b 原生 BtTree(164,77)。
		// 旧 BtTree(166,76) 与 BtPrecept(160,76) 只差 6px 重叠，点树入口弹成箴言框。
		put(BtTree, "BtTree", 164, 77);
		// 四源深核 2026-11-24 真机对拍：正确端左右翻页箭头在「特权名行」两侧
		// （与 priv_name_label y≈171 对齐），不是标题行。旧 y=152 把箭头画在标题行
		// 导致与标题文字重叠；下移到特权名行（Angel OnCreate@0x80862b 立即数 y≈177 同向）。
		// 四源深核 2026-11-24：Angel OnCreate@0x808807/@0x808883 立即数 BtLeft(15,177)/BtRight(196,177)。
		put(BtLeft, "BtLeft", 15, 177);
		put(BtRight, "BtRight", 196, 177);
		// Angel OnCreate@0x80862b：BtJunior(95,77)、BtPrecept(209,55)。
		// 旧 BtPrecept(160,76) 压在 BtTree 上 → 按原生坐标归位。
		put(BtJunior, "BtJuniorEntry", 95, 77);
		put(BtPrecept, "BtFamilyPrecept", 209, 55);
		// beidou083 OnCreate@0x808988 id2004 BtSpecial 权威 (152,322)；本端原 (150,322) dx=-2。
		put(BtSpecial, "BtSpecial", 152, 322);

		// 2026-12-02 A9：RightIcon 特权图标 5 帧（live WZ 复核存在）。
		if (nl::node ri = root["RightIcon"])
		{
			for (int i = 0; i < 5; ++i)
			{
				nl::node frame = ri[std::to_string(i)];
				if (frame)
					right_icon[i] = Texture(frame);
			}
			has_right_icon = static_cast<bool>(right_icon[0]);
		}
		center_if_position_unset(dimension);
		refresh_from_model();
		LOG(LOG_DEBUG, "UIFamily: open");
#endif
	}

	void UIFamily::refresh_from_model()
	{
		const FamilyModel& model = FamilyModel::get();
		info = model.info();

		banner_label.change_text(info.has_family() ? info.name : Locale::text("family.none"));
		precept_label.change_text(info.message);
		junior_label.change_text(
			Locale::format_all("family.junior_count",
			{ std::to_string(info.juniors), std::to_string(info.juniors_max) }));
		rep_label.change_text(
			Locale::format_all("family.rep_value",
			{ std::to_string(info.cur_rep), std::to_string(info.tot_rep) }));
		today_label.change_text(Locale::format("family.today_value", std::to_string(info.today_rep)));

		const auto& defs = model.privileges();
		if (priv_index >= (int32_t)defs.size())
			priv_index = defs.empty() ? 0 : (int32_t)defs.size() - 1;
		if (!defs.empty())
		{
			const FamilyPrivilegeDef& d = defs[priv_index];
			// 四源深核 2026-11-24 真机对拍：正确端特权框是两行——
			//   标题行「名人冒险家特权 [nn/NN]」+ 特权名行「◀ 特权名 ▶」。
			// 旧实现把 d.name 拼进标题行导致两行文字重叠（放大截图实证），拆开。
			const int32_t page_n = static_cast<int32_t>(defs.size());
			char pagebuf[24];
			std::snprintf(pagebuf, sizeof(pagebuf), " [%02d/%02d]",
				priv_index + 1, page_n);
			// 标题「名人冒险家特权」已烘焙在 backgrnd，这里只画页码 [nn/NN]。
			priv_title_label.change_text(pagebuf);
			// 左右箭头由 BtLeft/BtRight 贴图绘制（位于特权名行两侧），文本只放特权名。
			priv_name_label.change_text(d.name);
			// 「消耗名声」「限制次数」标签已烘焙，这里只画动态数值。
			priv_cost_label.change_text(std::to_string(d.rep_cost));
			priv_limit_label.change_text(priv_used_text());
			std::string desc;
			for (const std::string& line : split_priv_desc(d.desc))
			{
				if (!desc.empty()) desc += "\n";
				desc += line;
			}
			priv_desc_label.change_text(desc);
		}
		else
		{
			priv_title_label.change_text(" [00/00]");
			priv_name_label.change_text(Locale::text("family.priv_none"));
			priv_cost_label.change_text("");
			priv_limit_label.change_text("");
			priv_desc_label.change_text("");
		}
	}

	std::string UIFamily::priv_used_text() const
	{
		const auto& defs = FamilyModel::get().privileges();
		if (priv_index < 0 || priv_index >= (int32_t)defs.size())
			return "0/0";
		const FamilyPrivilegeDef& d = defs[priv_index];
		int used = FamilyModel::get().is_used(d.ordinal) ? 1 : 0;
		return std::to_string(used) + "/" + std::to_string(d.usage_limit);
	}

	void UIFamily::page_privilege(int8_t delta)
	{
		const auto& defs = FamilyModel::get().privileges();
		if (defs.empty())
			return;
		int32_t n = static_cast<int32_t>(defs.size());
		priv_index = (priv_index + delta) % n;
		if (priv_index < 0) priv_index += n;
		refresh_from_model();
		LOG(LOG_DEBUG, "UIFamily: priv page=" << priv_index);
	}

	void UIFamily::use_selected()
	{
		const auto& defs = FamilyModel::get().privileges();
		if (defs.empty() || priv_index < 0 || priv_index >= (int32_t)defs.size())
			return;
		const FamilyPrivilegeDef& d = defs[priv_index];
		if (FamilyModel::get().is_used(d.ordinal))
		{
			if (auto chatbar = UI::get().get_element<UIChatBar>())
				chatbar->show_message(Locale::text("family.priv_used").c_str(),
					UIChatBar::MessageType::YELLOW);
			return;
		}
		if (d.ordinal == 1)
		{
			// SUMMON_FAMILY 需要目标名：CharInfo 预名，否则物理键盘 / ChatBar 提示。
			std::string pre;
			if (auto ci = UI::get().get_element<UICharInfo>())
				pre = ci->get_target_name();
			if (!pre.empty()) {
				FamilyUsePacket(1, pre).dispatch();
				LOG(LOG_DEBUG, "UIFamily: Use summon target=" << pre);
			} else {
				UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_name"),
					[](std::string name) {
						FamilyUsePacket(1, name).dispatch();
						LOG(LOG_DEBUG, "UIFamily: Use summon target=" << name);
					}, 12);
			}
			return;
		}
		// FAMILY_REUINION(0) 无目标；其余 ordinal 照发 FamilyUse（s9 只实现 0/1）。
		FamilyUsePacket(d.ordinal).dispatch();
		LOG(LOG_DEBUG, "UIFamily: Use ordinal=" << d.ordinal);
	}

	void UIFamily::update()
	{
		// 四源深核 2026-11-24 P0：原生每帧按条件 SetEnable（Angel Draw@0x808f1a /
		// 095 SetEnable@0x7b5128 / 192 @0x1235cf5），初始全置灰（OnCreate +28(0)）。
		// UIElement.cpp:373 每帧会把非 MOUSEOVER 按钮强制回 NORMAL，故必须在此每帧覆盖。
		if (!has_assets)
			return;

		auto set_btn = [&](Buttons id, bool enabled) {
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_state(enabled ? Button::State::NORMAL : Button::State::DISABLED);
		};

		const FamilyInfoData& inf = info;
		const bool in_family = inf.has_family();

		// 使用特权（BtSpecial）：有学院 + 当前名声够 + 该特权未用过才可点。
		const auto& defs = FamilyModel::get().privileges();
		bool can_use = false;
		if (in_family && priv_index >= 0 && priv_index < static_cast<int32_t>(defs.size()))
		{
			const FamilyPrivilegeDef& d = defs[priv_index];
			can_use = (inf.cur_rep >= d.rep_cost) && !FamilyModel::get().is_used(d.ordinal);
		}
		set_btn(BtSpecial, can_use);

		// 同学登记 / 家训编辑（BtJunior/BtPrecept）：原生初始置灰，有学院后可点。
		set_btn(BtJunior, in_family);
		set_btn(BtPrecept, in_family);

		UIDragElement<PosFAMILY>::update();
	}

	void UIFamily::draw(float inter) const
	{
		if (!has_assets) return;
		if (backgrnd) backgrnd.draw(position);
		banner_label.draw(position + Point<int16_t>(112, 30));
		precept_label.draw(position + Point<int16_t>(8, 58));
		junior_label.draw(position + Point<int16_t>(92, 78)); // 已对齐，不动
		rep_label.draw(position + Point<int16_t>(212, 96));  // 2026-12-02 真机量测上移12
		today_label.draw(position + Point<int16_t>(212, 114)); // 2026-12-02 上移12
		// 四源深核 2026-11-24 真机并排网格对拍（正确端 学院.png 227×392）：
		// 标题行 y≈158-172、特权名行 y≈175-188、消耗/限制行 y≈195、描述 y≈213。
		// 旧值 cost=180 与特权名行(171-186)碰撞是文字重叠的真正根因，一次按原生行带重排。
		// 真机 PIL 实测 2026-11-24：褐色标题 y151-178 vs 正确端 y150-177（差1px，在容差内），
		// 特权名行同步对齐。不再移动（放大图的"重叠"是抗锯齿边缘，非真实压字）。
		// 「名人冒险家特权」标题已烘焙在 backgrnd，这里只画动态页码，右对齐贴标题右侧
		// （正确端页码墨迹 x≈180-215；RIGHT 对齐 draw x=214）。
		priv_title_label.draw(position + Point<int16_t>(205, 156));
		// 特权名居中落在烘焙的白输入框 x15-208 内（正确端墨迹 x47-176）。
		// 真机量测：draw y=174 时墨迹底 y=191 超出框底 y=188 约3px，上移到 171。
		priv_name_label.draw(position + Point<int16_t>(112, 171));
		// 真机 PIL 测量 2026-11-24：正确端「300」在 x98-116（紧贴"消耗名声"标签右侧），
		// 「0/1」在 x186-204；当前窗比正确端整体 +3px（224 vs 227 宽）。旧值 140/214
		// 把 300 推到"限制次数"标签框上造成压字。按目标右边缘 119/207 重定位。
		// 真机量测：消耗值右缘 x121 越过框右 x119，收 2px；限制值 x208 在框内保持。
		priv_cost_label.draw(position + Point<int16_t>(116, 183)); // 2026-12-02 上移12
		priv_limit_label.draw(position + Point<int16_t>(206, 183)); // 2026-12-02 上移12
		// 描述区烘焙白底 x≈14-209；正确端文字墨迹起 x≈18。左起点 10 会贴到框边框外。
		priv_desc_label.draw(position + Point<int16_t>(18, 213));
		// 2026-12-02 A9：特权图标真材（WZ origin 自带，画在特权区右侧）。
		if (has_right_icon)
		{
			const int idx = std::clamp<int32_t>(priv_index, 0, 4);
			if (right_icon[idx])
				right_icon[idx].draw(DrawArgument(position));
		}
		UIElement::draw_buttons(inter);
	}

	void UIFamily::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape) { deactivate(); return; }
		if (!pressed) return;
		if (keycode == 'A' || keycode == 'a') {
			int32_t pre_id = 0;
			std::string pre_name;
			if (auto ci = UI::get().get_element<UICharInfo>()) {
				pre_id = ci->get_target_cid();
				pre_name = ci->get_target_name();
			}
			if (pre_id > 0 && !pre_name.empty()) {
				UI::get().emplace<UIYesNo>(
					Locale::format("family.ask_add", pre_name),
					[pre_id, pre_name](bool yes) {
						if (!yes) return;
						FamilyAddPacket(pre_name).dispatch();
						LOG(LOG_DEBUG, "UIFamily: Add senior/junior id=" << pre_id);
					});
			} else {
				UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_name"),
					[](std::string name) {
						FamilyAddPacket(name).dispatch();
						LOG(LOG_DEBUG, "UIFamily: Add name=" << name);
					}, 12);
			}
		} else if (keycode == 'J' || keycode == 'j') {
			std::string pre;
			if (auto ci = UI::get().get_element<UICharInfo>())
				pre = ci->get_target_name();
			if (!pre.empty()) {
				FamilyAddPacket(pre).dispatch();
				LOG(LOG_DEBUG, "UIFamily: Add junior=" << pre);
			} else {
				UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_name"),
					[](std::string name) {
						FamilyAddPacket(name).dispatch();
						LOG(LOG_DEBUG, "UIFamily: Add junior=" << name);
					}, 12);
			}
		} else if (keycode == 'P' || keycode == 'p') {
			// 箴言：Angel CUtilDlgEx → UIEnterString（禁 SoftKeyboard）。
			UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_precept"),
				[](std::string msg) {
					FamilyPreceptPacket(msg).dispatch();
					LOG(LOG_DEBUG, "UIFamily: Precept len=" << msg.size());
				}, 100, true);
		} else if (keycode == 'T' || keycode == 't') {
			OpenFamilyPedigreePacket().dispatch();
			open_window_gated<UIFamilyTree>("FamilyTree", "FamilyTree");
			LOG(LOG_DEBUG, "UIFamily: Tree");
		} else if (keycode == 'O' || keycode == 'o') {
			OpenFamilyPacket().dispatch();
			LOG(LOG_DEBUG, "UIFamily: OpenFamily");
		} else if (keycode == ',') {
			page_privilege(-1);
		} else if (keycode == '.') {
			page_privilege(1);
		} else if (keycode == 'U' || keycode == 'u') {
			use_selected();
		} else if (keycode == 'X' || keycode == 'x') {
			int32_t from_tree = 0;
			std::string from_name;
			if (auto tree = UI::get().get_element<UIFamilyTree>()) {
				if (const FamilyTreeEntry* e = tree->selected_entry()) {
					from_tree = e->chr_id;
					from_name = e->name;
				} else {
					from_tree = tree->get_selected_cid();
				}
			}
			if (from_tree <= 0)
				if (auto ci = UI::get().get_element<UICharInfo>())
					from_tree = ci->get_target_cid();
			if (from_tree > 0) {
				std::string label = from_name.empty()
					? ("cid " + std::to_string(from_tree)) : from_name;
				UI::get().emplace<UIYesNo>(Locale::format("family.ask_separate", label), [from_tree](bool yes) {
					if (!yes) return;
					FamilySeparateSeniorPacket(from_tree).dispatch();
					LOG(LOG_DEBUG, "UIFamily: Separate junior cid=" << from_tree);
				});
			} else {
				chat_hint("guild.need_select");
			}
		}
	}

	UIElement::Type UIFamily::get_type() const { return TYPE; }

	Button::State UIFamily::button_pressed(uint16_t id)
	{
		if (id == BtClose)
			deactivate();
		else if (id == BtOK)
			deactivate();
		else if (id == BtTree) {
			OpenFamilyPedigreePacket().dispatch();
			open_window_gated<UIFamilyTree>("FamilyTree", "FamilyTree");
		} else if (id == BtJunior) {
			std::string pre;
			if (auto ci = UI::get().get_element<UICharInfo>())
				pre = ci->get_target_name();
			if (!pre.empty()) {
				FamilyAddPacket(pre).dispatch();
			} else {
				UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_name"),
					[](std::string name) {
						FamilyAddPacket(name).dispatch();
						LOG(LOG_DEBUG, "UIFamily: Add junior=" << name);
					}, 12);
			}
		} else if (id == BtPrecept) {
			UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_precept"),
				[](std::string msg) {
					FamilyPreceptPacket(msg).dispatch();
					LOG(LOG_DEBUG, "UIFamily: Precept len=" << msg.size());
				}, 100, true);
		} else if (id == BtSpecial) {
			use_selected();
		} else if (id == BtLeft) {
			page_privilege(-1);
		} else if (id == BtRight) {
			page_privilege(1);
		} else {
			OpenFamilyPedigreePacket().dispatch();
			LOG(LOG_DEBUG, "UIFamily: btn=" << id << " → pedigree");
		}
		return Button::State::NORMAL;
	}
}

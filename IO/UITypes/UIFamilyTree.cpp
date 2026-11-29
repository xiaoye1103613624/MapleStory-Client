//////////////////////////////////////////////////////////////////////////////////
//	Family pedigree tree
//////////////////////////////////////////////////////////////////////////////////
#include "UIFamilyTree.h"
#include "UICharInfo.h"
#include "UISoftKey.h"
#include "UINotice.h"

#include "../UI.h"
#include "../KeyAction.h"
#include "../Components/MapleButton.h"
#include "../../Net/Packets/FamilyPackets.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Misc.h"

#include "../../Util/Locale.h"
#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	// Angel dword_BE2778（IDA py_eval 实读）+ _FindItemByPoint@0x80acd3 每格 133×34。
	const Point<int16_t> UIFamilyTree::SLOT_POS[11] = {
		Point<int16_t>(222, 40),   // 0 leader / 院长
		Point<int16_t>(222, 94),   // 1 senior 父
		Point<int16_t>(222, 146),  // 2 senior 祖
		Point<int16_t>(222, 198),  // 3 senior 曾祖
		Point<int16_t>(365, 198),  // 4 同层旁支
		Point<int16_t>(80, 250),   // 5 junior 空位
		Point<int16_t>(365, 250),  // 6 junior 空位
		Point<int16_t>(13, 302),   // 7 superjunior
		Point<int16_t>(148, 302),  // 8 superjunior
		Point<int16_t>(297, 302),  // 9 superjunior
		Point<int16_t>(432, 302)   // 10 superjunior
	};

	UIFamilyTree::UIFamilyTree() : has_assets(false), viewed_id(0), add_enabled(0),
		// 学院总人数：CENTER 对齐，在白框 x24-104（中心 64）水平居中。
		header(Text::Font::A12B, Text::Alignment::CENTER, Color::Name::BLACK)
	{
		position = Point<int16_t>(120, 80);
		dimension = Point<int16_t>(578, 386);
		dragarea = Point<int16_t>(578, 20);

#ifdef USE_NX
		nl::node root = UiAssetResolve::window("FamilyTree");
		if (!root) {
			LOG(LOG_WARN, "UIFamilyTree: missing — SoftKey shell 预留");
			active = false;
			return;
		}
		has_assets = true;
		if (root["backgrnd"]) {
			backgrnd = Texture(root["backgrnd"]);
			Point<int16_t> o = backgrnd.get_origin();
			if (o.x() || o.y())
				backgrnd.shift(o);
			dimension = backgrnd.get_dimensions();
			dragarea = Point<int16_t>(dimension.x(), 20);
		}
		// 四源深核 2026-11-24：selected 高亮（139×40，盖槽位 x-3,y-3）+ Plate 铭牌。
		if (root["selected"])
			selected = Texture(root["selected"]);
		if (root["PlateLeader"]) {
			plate_leader[0] = Texture(root["PlateLeader"]["0"]);
			plate_leader[1] = Texture(root["PlateLeader"]["1"]);
		}
		if (root["PlateOthers"]) {
			plate_others[0] = Texture(root["PlateOthers"]["0"]);
			plate_others[1] = Texture(root["PlateOthers"]["1"]);
		}
		auto put = [&](Buttons id, const char* n, int16_t x, int16_t y) {
			if (root[n])
				buttons[id] = std::make_unique<MapleButton>(root[n], Point<int16_t>(x, y));
		};
		put(BtClose, "BtClose", static_cast<int16_t>(dimension.x() - 21), 5);
		put(BtBye, "BtBye", 20, static_cast<int16_t>(dimension.y() - 36));
		center_if_position_unset(dimension);
		put(BtLeft, "BtLeft", 40, 180);
		put(BtRight, "BtRight", 500, 180);
		put(BtJunior, "BtJuniorEntry", 200, static_cast<int16_t>(dimension.y() - 36));
		// 学院总人数白框给默认 0，避免 pedigree 回包未到时空白。
		header.change_text("0");
		LOG(LOG_DEBUG, "UIFamilyTree: shell open");
#endif
	}

	void UIFamilyTree::set_chart(int32_t viewed, std::vector<FamilyTreeEntry> ents, int16_t add)
	{
		viewed_id = viewed;
		entries = std::move(ents);
		add_enabled = add;

		// 四源深核 2026-11-24：按 Angel 11 槽位树形排布（dword_BE2778）。
		// s9 showPedigree 按 leader→senior链→自己→junior→superjunior 顺序发 entry；
		// 用 senior_id 关系分派到槽位：viewed=自己(slot0 leader 板)，
		// 其 senior 链逆序填 slot1-4，junior 填 slot5-6，junior 的 junior 填 slot7-10。
		slot_entry.assign(11, -1);
		for (int i = 0; i < 11; ++i) {
			slot_names[i] = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK);
			slot_levels[i] = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK);
		}
		auto fill_slot = [&](int slot, size_t idx) {
			if (slot < 0 || slot >= 11 || idx >= entries.size())
				return;
			slot_entry[slot] = static_cast<int>(idx);
			const FamilyTreeEntry& e = entries[idx];
			Color::Name nc = e.online ? Color::Name::GREEN : Color::Name::BLACK;
			slot_names[slot] = Text(Text::Font::A11M, Text::Alignment::LEFT, nc, e.name);
			slot_levels[slot] = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK,
				Locale::format("familytree.level", std::to_string(e.level))
				+ " " + Locale::text(e.online ? "familytree.online" : "familytree.offline"));
		};

		// 定位 viewed 自己 → slot0；沿 senior_id 向上追溯长辈链 → slot1,2,3；
		// 其余按 senior_id 归属分派 junior(4,5,6)/superjunior(7-10)。
		size_t self_idx = entries.size();
		for (size_t i = 0; i < entries.size(); ++i)
			if (entries[i].chr_id == viewed) { self_idx = i; break; }
		if (self_idx == entries.size() && !entries.empty())
			self_idx = 0;  // 兜底：首条当作自己
		fill_slot(0, self_idx);

		// s9 showPedigree 已按树形顺序发条目（leader/senior/junior/superjunior），
		// 直接按到达序填剩余槽位即可（slot0 已给 viewed 自己）。
		int slot = 1;
		for (size_t i = 0; i < entries.size() && slot < 11; ++i) {
			if (i == self_idx) continue;
			fill_slot(slot++, i);
		}

		header.change_text(std::to_string(entries.size()));
		LOG(LOG_DEBUG, "UIFamilyTree: chart viewed=" << viewed_id << " n=" << entries.size());
	}

	void UIFamilyTree::draw(float inter) const
	{
		if (!has_assets)
			return;
		if (backgrnd)
			backgrnd.draw(position);
		// 学院总人数在左上白框内水平居中：白框 x24-104 中心 x=64，CENTER 对齐画在 64。
		// 基线 y=38（墨迹落 y40-48，框内）。
		header.draw(position + Point<int16_t>(64, 38));

		// 四源深核 2026-11-24：按 Angel 11 槽位画树（_DrawChartItem@0x80ad31）。
		// 每槽：Plate 铭牌（slot0=PlateLeader，其余=PlateOthers）+ 名字(y+5)+等级(y+20)；
		// 空槽 5/6 画"登录同学"提示，selected 高亮盖选中槽 (x-3,y-3)。
		for (int i = 0; i < 11; ++i) {
			const Point<int16_t>& sp = SLOT_POS[i];
			Point<int16_t> slot_abs = position + sp;
			const int idx = (i < (int)slot_entry.size()) ? slot_entry[i] : -1;
			const bool has = idx >= 0 && idx < (int)entries.size();

			// 铭牌：online 选第 1 帧（Angel sub_416821 第二参 = +20 状态位）。
			const bool online = has && entries[idx].online;
			const Texture& plate = (i == 0) ? plate_leader[online ? 1 : 0]
			                               : plate_others[online ? 1 : 0];
			if (plate.is_valid())
				plate.draw(slot_abs);

			// selected 高亮：选中槽盖 139×40 于 (slot-3)。
			if (has && entries[idx].chr_id == selected_cid && selected.is_valid())
				selected.draw(DrawArgument(slot_abs + Point<int16_t>(-3, -3)));

			if (has) {
				// IDA 文字坐标：名字 x=v4,y=v5+5；等级 "Lv.%d" x=v4-10,y=v5+20。
				slot_names[i].draw(slot_abs + Point<int16_t>(10, 5));
				slot_levels[i].draw(slot_abs + Point<int16_t>(0, 20));
			} else if (i == 5 || i == 6) {
				// 空 junior 槽提示（SP_4592 PLEASE ADD A JUNIOR）。
				Text hint(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::GRAY,
					Locale::text("familytree.add_junior"), SLOT_W);
				hint.draw(slot_abs + Point<int16_t>(0, 10));
			}
		}
		UIElement::draw_buttons(inter);
	}

	Cursor::State UIFamilyTree::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		Cursor::State st = UIDragElement::send_cursor(clicked, cursorpos);
		if (!clicked || !active || !has_assets)
			return st;
		Point<int16_t> rel = cursorpos - position;
		// 四源深核 2026-11-24：按 Angel _FindItemByPoint@0x80acd3 逐格 PtInRect [x,y,x+133,y+34]。
		for (int i = 0; i < 11; ++i) {
			const Point<int16_t>& sp = SLOT_POS[i];
			if (rel.x() < sp.x() || rel.x() > sp.x() + SLOT_W
				|| rel.y() < sp.y() || rel.y() > sp.y() + SLOT_H)
				continue;
			const int idx = (i < (int)slot_entry.size()) ? slot_entry[i] : -1;
			if (idx >= 0 && idx < (int)entries.size()) {
				selected_cid = entries[idx].chr_id;
				LOG(LOG_DEBUG, "UIFamilyTree: select slot=" << i << " cid=" << selected_cid
					<< " name=" << entries[idx].name);
			}
			break;
		}
		return st;
	}

	const FamilyTreeEntry* UIFamilyTree::selected_entry() const
	{
		for (const auto& e : entries)
			if (e.chr_id == selected_cid)
				return &e;
		return nullptr;
	}

	void UIFamilyTree::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape) { deactivate(); return; }
		if (!pressed) return;
		if ((keycode == 'J' || keycode == 'j') && add_enabled) {
			std::string pre;
			if (auto ci = UI::get().get_element<UICharInfo>())
				pre = ci->get_target_name();
			if (!pre.empty()) {
				FamilyAddPacket(pre).dispatch();
				LOG(LOG_DEBUG, "UIFamilyTree: SoftKey Add " << pre);
			} else {
				prompt_add_junior();
			}
		} else if (keycode == 'X' || keycode == 'x') {
			if (const FamilyTreeEntry* e = selected_entry()) {
				int32_t id = e->chr_id;
				UI::get().emplace<UIYesNo>(Locale::format("family.ask_separate", e->name), [this, id](bool yes) {
					if (!yes) return;
					dispatch_separate(id);
					LOG(LOG_DEBUG, "UIFamilyTree: Separate cid=" << id);
				});
			} else {
				int32_t from_ci = 0;
				if (auto ci = UI::get().get_element<UICharInfo>())
					from_ci = ci->get_target_cid();
				if (from_ci > 0) {
					UI::get().emplace<UIYesNo>(Locale::format("family.ask_separate_cid", std::to_string(from_ci)), [this, from_ci](bool yes) {
						if (!yes) return;
						selected_cid = from_ci;
						dispatch_separate(from_ci);
						LOG(LOG_DEBUG, "UIFamilyTree: Separate cid=" << from_ci);
					});
				} else {
					prompt_separate();
				}
			}
		} else if (keycode == 'U' || keycode == 'u' || keycode == 'S' || keycode == 's') {
			if (const FamilyTreeEntry* e = selected_entry()) {
				FamilyUsePacket(1, e->name).dispatch();
				LOG(LOG_DEBUG, "UIFamilyTree: Summon " << e->name);
			} else {
				std::string pre;
				if (auto ci = UI::get().get_element<UICharInfo>())
					pre = ci->get_target_name();
				if (!pre.empty()) {
					FamilyUsePacket(1, pre).dispatch();
					LOG(LOG_DEBUG, "UIFamilyTree: Summon " << pre);
				} else {
					prompt_summon();
				}
			}
		} else if (keycode == 'O' || keycode == 'o' || keycode == 'R' || keycode == 'r') {
			OpenFamilyPedigreePacket().dispatch();
			LOG(LOG_DEBUG, "UIFamilyTree: Refresh pedigree");
		} else if (keycode == 'L' || keycode == 'l' || keycode == KeyAction::Id::LEFT) {
			button_pressed(BtLeft);
		} else if (keycode == KeyAction::Id::RIGHT) {
			button_pressed(BtRight);
		}
	}

	void UIFamilyTree::dispatch_separate(int32_t cid)
	{
		// s9 FamilySeparateHandler.java:43：0x95(BY_JUNIOR)不带 id=断自己长辈；
		// 0x94(BY_SENIOR)带 juniorCid=断某晚辈。Angel _UnregisterCharacter@0x80b7cc 同构。
		// 判据：若 cid 是某条目的 senior_id（即 cid 是别人的长辈）→ 断晚辈→0x94带cid；
		//       若 cid 是自己的 senior（长辈链）→ 断长辈→0x95空包。
		bool is_senior_of_someone = false;
		for (const auto& e : entries)
			if (e.senior_id == cid && e.chr_id != cid) { is_senior_of_someone = true; break; }
		if (is_senior_of_someone) {
			FamilySeparateSeniorPacket(cid).dispatch();  // 0x94 带被断晚辈 cid
			LOG(LOG_DEBUG, "UIFamilyTree: separate junior(0x94) cid=" << cid);
		} else {
			FamilySeparateJuniorPacket().dispatch();     // 0x95 空包断长辈
			LOG(LOG_DEBUG, "UIFamilyTree: separate senior(0x95 empty) cid=" << cid);
		}
	}

	void UIFamilyTree::prompt_add_junior()
	{
		// 四源深核 2026-11-24：Angel RegisterJunior_@0x8082fe 无预名时弹
		// CUtilDlgEx(INPUT_STR)→SendRegisterJunior@0xa340f6。当前端用 UIEnterString（物理键盘）。
		UI::get().emplace<UIEnterString>(Locale::text("familytree.enter_junior"),
			[](std::string name) {
				if (!name.empty())
					FamilyAddPacket(name).dispatch();
			}, 12);
	}

	void UIFamilyTree::prompt_separate()
	{
		// Angel _UnregisterCharacter@0x80b7cc：无选中时弹 INPUT_STR 输入名字断绝。
		UI::get().emplace<UIEnterString>(Locale::text("familytree.enter_separate"),
			[this](std::string name) {
				if (name.empty())
					return;
				const FamilyTreeEntry* e = nullptr;
				for (const auto& entry : entries)
					if (entry.name == name) { e = &entry; break; }
				if (!e)
					return;
				UI::get().emplace<UIYesNo>(Locale::format("family.ask_separate", e->name), [this, id = e->chr_id](bool yes) {
					if (!yes)
						return;
					dispatch_separate(id);
					LOG(LOG_DEBUG, "UIFamilyTree: Separate by name cid=" << id);
				});
			}, 12);
	}

	void UIFamilyTree::prompt_summon()
	{
		// Angel SendUseFamilyPrivilege@0xa3427a：无目标名时弹 INPUT_STR 输入后发包。
		UI::get().emplace<UIEnterString>(Locale::text("familytree.enter_summon"),
			[](std::string name) {
				if (!name.empty())
					FamilyUsePacket(1, name).dispatch();
			}, 12);
	}

	UIElement::Type UIFamilyTree::get_type() const { return TYPE; }

	Button::State UIFamilyTree::button_pressed(uint16_t id)
	{
		if (id == BtClose || id == BtBye)
			deactivate();
		else if (id == BtJunior && add_enabled) {
			std::string pre;
			if (auto ci = UI::get().get_element<UICharInfo>())
				pre = ci->get_target_name();
			if (!pre.empty()) {
				FamilyAddPacket(pre).dispatch();
				LOG(LOG_DEBUG, "UIFamilyTree: BtJunior Add " << pre);
			} else {
				prompt_add_junior();
			}
		} else if (id == BtLeft || id == BtRight) {
			// 四源深核 2026-11-24：Angel CUIFamily::OnButtonClicked 0x7D1/0x7D2
			// 是本地翻页（page += (n-1) / ++page 后取模重绘），完全不发包。
			// 旧实现重发 pedigree 请求是错的。家谱树为固定 11 格，这里维护本地
			// page_index 用于家族特权/成员多页浏览，不重发请求。
			const int pages = 1;  // 单页树形，翻页仅重绘（协议无 page 字段）
			if (pages > 1) {
				page_index = static_cast<int16_t>((page_index + (id == BtLeft ? pages - 1 : 1)) % pages);
				LOG(LOG_DEBUG, "UIFamilyTree: page=" << page_index);
			}
		} else
			LOG(LOG_DEBUG, "UIFamilyTree: btn=" << id);
		return Button::State::NORMAL;
	}
}

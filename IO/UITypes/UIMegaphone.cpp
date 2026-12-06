#include "UIMegaphone.h"
#include "UISoftKey.h"
#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../../Character/Inventory/InventoryType.h"
#include "../../Gameplay/Stage.h"
#include "../../Net/Packets/CashItemPackets.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Misc.h"
#include "../../Util/Locale.h"
#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif
namespace ms {
namespace {
bool find_cash_prefix(int32_t want_prefix, int16_t& slot, int32_t& itemid)
{
	const Inventory& inv = Stage::get().get_player().get_inventory();
	for (int16_t i = 1; i <= 96; ++i) {
		int32_t id = inv.get_item_id(InventoryType::Id::CASH, i);
		if (id / 10000 == want_prefix) { slot = i; itemid = id; return true; }
	}
	return false;
}
bool find_art_mega(int16_t& slot, int32_t& itemid)
{
	const Inventory& inv = Stage::get().get_player().get_inventory();
	for (int16_t i = 1; i <= 96; ++i) {
		int32_t id = inv.get_item_id(InventoryType::Id::CASH, i);
		if (id / 10000 != 507) continue;
		int32_t sub = (id / 1000) % 10;
		if (sub == 3 || sub == 7) { slot = i; itemid = id; return true; }
	}
	return find_cash_prefix(507, slot, itemid);
}
}
UIArtMegaphone::UIArtMegaphone() {
	position = Point<int16_t>(200, 160); dimension = Point<int16_t>(435, 182); dragarea = Point<int16_t>(435, 20);
#ifdef USE_NX
	nl::node root = UiAssetResolve::window("ArtMegaphone");
	if (!root) { LOG(LOG_WARN, "UIArtMegaphone: missing — SoftKey shell 预留"); active = false; return; }
	has_assets = true;
	if (root["backgrnd"]) {
		backgrnd = Texture(root["backgrnd"]);
		Point<int16_t> o = backgrnd.get_origin();
		if (o.x() || o.y()) backgrnd.shift(o);
		dimension = backgrnd.get_dimensions();
		dragarea = Point<int16_t>(dimension.x(), 20);
	}
	// 2026-11-30 布局修复：BtEx 原生宽 60，旧 x=dimension.x()-30 使右缘溢出 30px。
	if (root["BtEx"]) buttons[BtEx] = std::make_unique<MapleButton>(root["BtEx"], Point<int16_t>(static_cast<int16_t>(dimension.x()-60), 8));
	if (root["BtPreView"]) buttons[BtPreView] = std::make_unique<MapleButton>(root["BtPreView"], Point<int16_t>(180, static_cast<int16_t>(dimension.y()-36)));
	center_on_screen();
#endif
}
void UIArtMegaphone::draw(float inter) const {
	if (!has_assets) return;
	if (backgrnd) backgrnd.draw(position);
	UIElement::draw_buttons(inter);
}
void UIArtMegaphone::send_key(int32_t keycode, bool pressed, bool escape)
{
	if (pressed && escape) { deactivate(); return; }
	if (!pressed) return;
	if (keycode == 'M' || keycode == 'm' || keycode == 'S' || keycode == 's')
		button_pressed(BtPreView);
}
UIElement::Type UIArtMegaphone::get_type() const { return TYPE; }
void UIArtMegaphone::begin_send(int16_t slot, int32_t itemid)
{
	send_slot = slot;
	send_itemid = itemid;
	UI::get().remove(UIElement::Type::SOFTKEYBOARD);
	const bool triple = (itemid / 1000) % 10 == 7; // 5077 三行
	UI::get().emplace<UISoftKey>(
		[this, triple](const std::string& text)
		{
			if (text.empty()) return;
			if (triple)
			{
				// 三行喇叭：一次输入按 '|' 拆成 3 行（不足补空），对齐服务端 case7。
				std::string l[3] = { "", "", "" };
				int n = 0; std::string cur;
				for (char c : text) { if (c == '|' && n < 2) { l[n++] = cur; cur.clear(); } else cur += c; }
				l[n] = cur;
				UseTripleMegaphonePacket(send_slot, send_itemid, l[0], l[1], l[2], false).dispatch();
			}
			else
				UseMegaphonePacket(send_slot, send_itemid, text, false).dispatch();
		},
		[]() {}, triple ? u8"请输入三行喇叭（用 | 分行）" : u8"请输入喇叭内容", UISoftKey::Mode::TextNoPanel);
}
Button::State UIArtMegaphone::button_pressed(uint16_t id) {
	if (id == BtEx) deactivate();
	if (id == BtPreView) begin_send(send_slot, send_itemid);
	return Button::State::NORMAL;
}

UIAvatarMegaphone::UIAvatarMegaphone()
	: tip_label(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::BLACK, "Avatar — SoftKey / Ok") {
	position = Point<int16_t>(300, 140); dimension = Point<int16_t>(196, 225); dragarea = Point<int16_t>(196, 20);
#ifdef USE_NX
	nl::node root = UiAssetResolve::window("AvatarMegaphone");
	if (!root) { LOG(LOG_WARN, "UIAvatarMegaphone: missing — SoftKey shell 预留"); active = false; return; }
	has_assets = true;
	if (root["backgrnd"]) {
		backgrnd = Texture(root["backgrnd"]);
		Point<int16_t> o = backgrnd.get_origin();
		if (o.x() || o.y()) backgrnd.shift(o);
		dimension = backgrnd.get_dimensions();
		dragarea = Point<int16_t>(dimension.x(), 20);
	}
	int16_t by = static_cast<int16_t>(dimension.y() - 36);
	// 2026-11-30 布局修复：两钮各 47×18，按背景宽居中对称（旧 30/100 偏左、gap=23）。
	if (root["BtOk"]) buttons[BtOk] = std::make_unique<MapleButton>(root["BtOk"], Point<int16_t>(static_cast<int16_t>((dimension.x() - 47 * 2 - 4) / 2), by));
	if (root["BtCancel"]) buttons[BtCancel] = std::make_unique<MapleButton>(root["BtCancel"], Point<int16_t>(static_cast<int16_t>((dimension.x() - 47 * 2 - 4) / 2 + 47 + 4), by));
	center_on_screen();
#endif
}
void UIAvatarMegaphone::set_tip(const std::string& tip) { tip_label.change_text(tip); }
void UIAvatarMegaphone::begin_send(int16_t slot, int32_t itemid)
{
	// 2026-12-01：双击 539x 头像喇叭 → 弹 SoftKey 输入一行，确认后发 UseAvatarMegaphonePacket。
	// 服务端 UseCashItemHandler itemType==539 收 slot+id+line0+3空行+whisper，全服广播头像窗。
	UI::get().remove(UIElement::Type::SOFTKEYBOARD);
	UI::get().emplace<UISoftKey>(
		[slot, itemid](const std::string& text)
		{
			if (!text.empty())
				UseAvatarMegaphonePacket(slot, itemid, text, false).dispatch();
		},
		[]() {}, u8"请输入头像喇叭内容", UISoftKey::Mode::TextNoPanel);
}
void UIAvatarMegaphone::draw(float inter) const {
	if (!has_assets) return;
	if (backgrnd) backgrnd.draw(position);
	tip_label.draw(position + Point<int16_t>(static_cast<int16_t>(dimension.x()/2), 40));
	UIElement::draw_buttons(inter);
}
void UIAvatarMegaphone::send_key(int32_t keycode, bool pressed, bool escape)
{
	if (pressed && escape) { deactivate(); return; }
	if (!pressed) return;
	if (keycode == 'M' || keycode == 'm' || keycode == 'S' || keycode == 's' || keycode == 13)
		button_pressed(BtOk);
}
UIElement::Type UIAvatarMegaphone::get_type() const { return TYPE; }
Button::State UIAvatarMegaphone::button_pressed(uint16_t id) {
	if (id == BtCancel) { deactivate(); return Button::State::NORMAL; }
	
	return Button::State::NORMAL;
}
}

//////////////////////////////////////////////////////////////////////////////////
//	StoreBank / Fredrick — 列表 + GetAll / Exit
//////////////////////////////////////////////////////////////////////////////////
#include "UIStoreBank.h"
#include "UISoftKey.h"

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../../Data/ItemData.h"
#include "../../Gameplay/Stage.h"
#include "../../Character/Look/CharLook.h"
#include "../../Net/Packets/FredrickPackets.h"
#include "../../Net/Packets/MiscOutPackets.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Misc.h"

#include "../../Util/Locale.h"
#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	UIStoreBank::UIStoreBank() : has_assets(false), mesos(0),
		mesolabel(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::WHITE),
		notice(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::YELLOW)
	{
		position = Point<int16_t>(300, 100);
		dimension = Point<int16_t>(232, 318);
		dragarea = Point<int16_t>(232, 20);

#ifdef USE_NX
		nl::node root = UiAssetResolve::window("StoreBank");

		if (!root)
		{
			LOG(LOG_WARN, "UIStoreBank: missing — SoftKey shell 预留");
			active = false;
			return;
		}

		has_assets = true;

		if (root["backgrnd"])
		{
			backgrnd = Texture(root["backgrnd"]);
			Point<int16_t> o = backgrnd.get_origin();
			if (o.x() != 0 || o.y() != 0)
				backgrnd.shift(o);
			dimension = backgrnd.get_dimensions();
			dragarea = Point<int16_t>(dimension.x(), 20);
		}

		if (root["en"])
			en = Texture(root["en"]);

		// 083 原生 CStoreBankDlg::OnCreate@0x79A0FF 实证（storebank-layout-权威.md）：
		// 只建 3 控件 —— id2(154,15) / id1000 GetAll(154,35) / id1001 列表(1,3,210,88)。
		// 原生【不建 BtExit 按钮】（IMG 有素材但无 CreateCtrl，关窗走系统 X / vtable ExitReq），
		// 上一轮自建 BtExit@(211,5) 属臆造，已移除。GetAll 真实坐标 (154,35)，非旧 (70,278)。
		if (root["BtGetAll"])
			buttons[Buttons::BtGetAll] = std::make_unique<MapleButton>(root["BtGetAll"], Point<int16_t>(154, 35));

		mesolabel.change_text(Locale::format("storebank.mesos", "0"));
		// 与仓库窗口径一致：强制居中（原 center_if_position_unset 在拖动过时不生效）
		set_layout_policy(LayoutPolicy::Center);
		center_on_screen();

		LOG(LOG_DEBUG, "UIStoreBank: open");
#endif
	}

	void UIStoreBank::load(int32_t m, std::vector<FredrickItem> list)
	{
		mesos = m;
		items = std::move(list);
		mesolabel.change_text(Locale::format("storebank.mesos", std::to_string(mesos)));
		notice.change_text("");
		LOG(LOG_DEBUG, "UIStoreBank: load mesos=" << mesos << " items=" << items.size());
	}

	void UIStoreBank::show_notice(const std::string& msg)
	{
		notice.change_text(msg);
	}

	// 照搬 UIShop::reset：Npc/<7位id>.img/stand/0
	void UIStoreBank::set_npc(int32_t npcid)
	{
		std::string strid = string_format::extend_id(npcid, 7);
		npc = Texture(entity::node("Npc", strid + ".img")["stand"]["0"]);
		has_npc = static_cast<bool>(npc);
	}

	void UIStoreBank::clear_and_close()
	{
		items.clear();
		mesos = 0;
		mesolabel.change_text(Locale::format("storebank.mesos", "0"));
		send_exit();
	}

	void UIStoreBank::send_exit()
	{
		FredrickExitPacket().dispatch();
		deactivate();
	}

	void UIStoreBank::draw(float inter) const
	{
		if (!has_assets)
			return;
		if (backgrnd)
			backgrnd.draw(position);

		// 人偶（照搬 UIShop.cpp:305-306）：左上 Fredrick NPC + 右上角色 CharLook。
		// StoreBank 背景 232×318，米色顶框 y≈5..84；坐标按框位落，真机可微调。
		if (has_npc)
			npc.draw(DrawArgument(position + Point<int16_t>(8, 60)));
		const CharLook& look = Stage::get().get_player().get_look();
		look.draw(position + Point<int16_t>(120, 60), false, Stance::Id::STAND1, Expression::Id::DEFAULT);

		// "Mesos: 0" 框与底部金币条是背景烘焙（与截图逐像素一致）；数字为动态文本。
		mesolabel.draw(position + Point<int16_t>(20, 48));

		// 083 原生列表容器 id1001 = 矩形 (1,3,210,88)（OnCreate@0x79A35A，权威 §2），
		// en(199×35) 是条目框；容器高 88 ≈ 2 行 ×35 + 余量。逐图标 draw 公式 IDA 未取到
		// （绘制在 sub_9DEB57 巨型虚函数内），按容器起点 + en 行高保守落位，不外推 5 行×40。
		// 上一轮 ROW_Y0=88/ROW_STEP=40/5行 是像素猜测（权威 §3 已证伪），已移除。
		constexpr int16_t LIST_X = 1;
		constexpr int16_t LIST_Y = 3;
		constexpr int16_t ROW_H = 35;   // en 条目框高度
		constexpr int16_t VISIBLE = 2;  // 容器高 88 / 35 ≈ 2 行可见
		for (size_t i = 0; i < items.size() && i < VISIBLE; i++)
		{
			Point<int16_t> rowpos = position + Point<int16_t>(LIST_X + 4, static_cast<int16_t>(LIST_Y + i * ROW_H));
			if (en)
				en.draw(position + Point<int16_t>(LIST_X, static_cast<int16_t>(LIST_Y + i * ROW_H)));
			const Texture& icon = ItemData::get(items[i].itemid).get_icon(false);
			if (icon)
				icon.draw(rowpos + Point<int16_t>(4, 3));
			if (items[i].quantity > 1)
			{
				Text qty(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::WHITE);
				qty.change_text(std::to_string(items[i].quantity));
				qty.draw(rowpos + Point<int16_t>(176, 4));
			}
		}

		if (!notice.get_text().empty())
			notice.draw(position + Point<int16_t>(16, static_cast<int16_t>(dimension.y() - 58)));

		UIElement::draw_buttons(inter);
	}

	void UIStoreBank::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape) {
			send_exit();
			return;
		}
		if (!pressed) return;
		if (keycode == 'G' || keycode == 'g' || keycode == 'A' || keycode == 'a') {
			FredrickGetAllPacket().dispatch();
			show_notice(Locale::text("storebank.getall_sent"));
			LOG(LOG_DEBUG, "UIStoreBank: GetAll");
		} else if (keycode == 'S' || keycode == 's') {
			
		} else if (keycode == 'R' || keycode == 'r') {
			RemoteStorePacket().dispatch();
			show_notice("RemoteStore");
			LOG(LOG_DEBUG, "UIStoreBank: RemoteStore");
		} else if (keycode == 'X' || keycode == 'x') {
			send_exit();
		}
	}

	UIElement::Type UIStoreBank::get_type() const { return TYPE; }

	Button::State UIStoreBank::button_pressed(uint16_t buttonid)
	{
		switch (buttonid)
		{
			case Buttons::BtExit:
				send_exit();
				break;
			case Buttons::BtGetAll:
				LOG(LOG_DEBUG, "UIStoreBank: BtGetAll");
				FredrickGetAllPacket().dispatch();
				break;
			default:
				break;
		}
		return Button::State::NORMAL;
	}
}

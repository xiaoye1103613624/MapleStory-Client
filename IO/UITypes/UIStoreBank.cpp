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
		// 数字画在底部白框内，白字不可见 → 深色字
		mesolabel(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::BLACK),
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

		// 金币数字画在背景烘焙的底部白框内（PNG 像素实测内白区 x=43..196,y=296..309）；
		// 上一轮 (20,48) 是顶部 Mesos 标题区、且白字在白框上不可见 → 改 (43,296)+深色字。
		mesolabel.draw(position + Point<int16_t>(43, 296));

		// 083 IDA sub_79AC4A 实证：列表 5 行、行高 40、y 从 88 起（88/128/168/208/248），
		// 图标 x 步进 28。上一轮 LIST_Y=3/ROW_H=35/VISIBLE=2 是猜测，已更正。
		constexpr int16_t LIST_Y0 = 88;
		constexpr int16_t ROW_STEP = 40;
		constexpr int16_t VISIBLE = 5;
		for (int i = 0; i < VISIBLE; i++)
		{
			int idx = i;
			int16_t lineY = static_cast<int16_t>(LIST_Y0 + i * ROW_STEP);
			if (idx >= 0 && idx < static_cast<int>(items.size()))
			{
				const FredrickItem& it = items[idx];
				if (en)
					en.draw(position + Point<int16_t>(0, static_cast<int16_t>(lineY)));
				const Texture& icon = ItemData::get(it.itemid).get_icon(false);
				if (icon)
					icon.draw(position + Point<int16_t>(7, static_cast<int16_t>(lineY + 3)));
				if (it.quantity > 1)
				{
					Text qty(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::BLACK);
					qty.change_text(std::to_string(it.quantity));
					qty.draw(position + Point<int16_t>(175, static_cast<int16_t>(lineY + 4)));
				}
			}
			else
			{
				if (en)
					en.draw(position + Point<int16_t>(0, static_cast<int16_t>(lineY)));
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

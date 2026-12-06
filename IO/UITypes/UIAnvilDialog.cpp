////////////////////////////////////////////////////////////////////////////////////
// UIAnvilDialog.cpp — 融合外观窗（参考包原生 Synthesizing 窗，见 .h 头注释资源依据）。
// 资源：nl::nx::UI["Synthesizing.img"]["Synthesizing"]/{backgrnd,BtOk,BtCancel,BtExit,Effect/0..11}
// （由 lead 从 E:\MXD\扩展改动\融合外观\Anvil WZ\UI.wz 导入 live，GMS key，orange-wz 实证）。
//
// 分级日志：INFO = 开窗/发包/校验通过/提示；WARN = 资源缺失/校验拒绝；
// DEBUG = 拖拽/槽位细节（联调期，功能闭环后保留为默认关闭的调试级）。
////////////////////////////////////////////////////////////////////////////////////
#include "UIAnvilDialog.h"

#include "../UI.h"
#include "../Components/AreaButton.h"
#include "../Components/MapleButton.h"
#include "../Components/Icon.h"
#include "../UITypes/UIEquipInventory.h"
#include "../UITypes/UIItemInventory.h"
#include "../UITypes/UINotice.h"   // UIOk：原生提示窗（成功/拒绝原因）
#include "../../Audio/Audio.h"     // Sound：发包音效（复用 BUTTONCLICK，见 apply_packet 注释）
#include "../../Gameplay/Stage.h"
#include "../../Character/Player.h"
#include "../../Character/Inventory/Inventory.h"
#include "../../Character/Inventory/InventoryType.h"
#include "../../Character/Look/EquipSlot.h"   // 并发会话 include 笔误修正：EquipSlot 真身在此（原 ../../Character/Inventory/EquipSlot.h 不存在）
#include "../../Character/Inventory/Weapon.h"
#include "../../Data/EquipData.h"
#include "../../Data/ItemData.h"
#include "../../Net/Packets/FusionAnvilPackets.h"
#include "../../Util/UiAssetResolve.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

#include <string>

namespace ms
{
	namespace
	{
		// 道具 id（契约:5,206-217）：现金道具 5900000，category 590，不参与装备校验。
		constexpr int32_t ANVIL_CASH_ITEM_ID = 5900000;

		// 校验拒绝文案（走 UIOk 原生提示；中文客户端窄字符串，项目内 UIOk 负责编码）。
		const char* const REASON_NEED_TWO =
			"融合外观需要两件装备：左槽放被牺牲的外观件，右槽放保留的本体件。";
		const char* const REASON_NOT_EQUIP =
			"两个槽位都必须是装备（防具/武器/饰品），其它道具不能融合。";
		const char* const REASON_SAME_ID =
			"两件装备的道具 ID 相同，无法融合。";
		const char* const REASON_DIFF_BODY =
			"两件装备的部位不同，必须同部位才能融合。";
		const char* const REASON_DIFF_WEAPON =
			"两件武器的子类型不同（如单手剑与双手剑），不能融合。";
		const char* const MSG_SUCCESS =
			"融合外观已提交，请稍后查看本体装备的外观。";
	}

	void UIAnvilDialog::ensure_open(int16_t cash_slot)
	{
		auto ui = UI::get().get_element<UIAnvilDialog>();
		if (!ui)
			ui = UI::get().emplace<UIAnvilDialog>(cash_slot);
		else
		{
			if (cash_slot > 0)
				ui->cash_slot = cash_slot;   // 二次双击更新现金槽
			ui->makeactive();
		}
		LOG(LOG_INFO, "[AnvilDialog] ensure_open cashSlot=" << cash_slot
			<< " ok=" << static_cast<bool>(ui));
	}

	UIAnvilDialog::UIAnvilDialog(int16_t cash_slot)
		: cash_slot(cash_slot),
		  hint(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE,
			"左槽：被牺牲的外观  右槽：保留的本体"),
		  skin_label(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, ""),
		  base_label(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, "")
	{
		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, TITLE_H);
		layout_policy = LayoutPolicy::SavedPosClamped;

#ifdef USE_NX
		// —— 参考包原生窗：Synthesizing.img/Synthesizing（GMS key 独立 img，orange-wz 实证真 PNG）——
		// 不用 UiAssetResolve::window()（那会从 UIWindow*.img 找），直接按契约:135 取独立 img。
		nl::node synth = nl::nx::UI["Synthesizing.img"]["Synthesizing"];
		if (UiAssetResolve::usable(synth))
		{
			nl::node bg = synth["backgrnd"];
			if (UiAssetResolve::usable(bg))
			{
				backgrnd = Texture(bg);   // 原生 186x195 origin(0,0)，直接 draw 铺满，无需拉伸
				has_assets = true;
				LOG(LOG_INFO, "[AnvilDialog] Synthesizing/backgrnd loaded "
					<< backgrnd.width() << "x" << backgrnd.height());
			}
			else
				LOG(LOG_WARN, "[AnvilDialog] Synthesizing/backgrnd missing — 纯色底降级");

			// Effect/0..11 装饰动画帧（契约:139；orange-wz 实证 12 帧 172x86 origin(-7,-76)）。
			// 逐帧读 Texture 自带 origin，draw 时传 org 即自动定位到窗口 (7,76)，见 draw()。
			for (int i = 0; i < FX_FRAMES; ++i)
			{
				nl::node frame = synth["Effect"][std::to_string(i)];
				if (UiAssetResolve::usable(frame))
					effect[i] = Texture(frame);
				else
					LOG(LOG_WARN, "[AnvilDialog] Synthesizing/Effect/" << i << " missing");
			}

			// OK / Cancel / Exit 四态（Synthesizing 原生钮，normal/pressed/disabled/mouseOver 齐全）。
			// try_maple_btn position 传素材左上角；这些钮 origin 全负（见 .h），内部补回后
			// MapleButton 锚点 = 左上角 + origin = (0,0)，配合 draw 再减 origin 正好落在
			// 原生布局位置 (51,167)/(95,167)/(166,6)。命中区来自按钮自身 bounds。
			if (!try_maple_btn(buttons, BtOK, synth["BtOk"],
				Point<int16_t>(BTN_OK_X, BTN_OK_Y), "anvil BtOk"))
				LOG(LOG_WARN, "[AnvilDialog] Synthesizing/BtOk missing");
			if (!try_maple_btn(buttons, BtCancel, synth["BtCancel"],
				Point<int16_t>(BTN_CANCEL_X, BTN_CANCEL_Y), "anvil BtCancel"))
				LOG(LOG_WARN, "[AnvilDialog] Synthesizing/BtCancel missing");
			if (!try_maple_btn(buttons, BtExit, synth["BtExit"],
				Point<int16_t>(CLOSE_X, CLOSE_Y), "anvil BtExit"))
				LOG(LOG_WARN, "[AnvilDialog] Synthesizing/BtExit missing");
		}
		else
			LOG(LOG_WARN, "[AnvilDialog] Synthesizing.img/Synthesizing missing — 纯色底 + AreaButton 降级");
#endif

		// 资源/按钮缺失时以透明命中区兜底，保证四态按钮仍可点（不崩、不静默失效）。
		// 尺寸按 Synthesizing 原生实测：BtOk/BtCancel 40x16、BtExit 13x13（orange-wz 实证）。
		if (!buttons.count(BtOK))
			buttons[BtOK] = std::make_unique<AreaButton>(
				Point<int16_t>(BTN_OK_X, BTN_OK_Y), Point<int16_t>(40, 16));
		if (!buttons.count(BtCancel))
			buttons[BtCancel] = std::make_unique<AreaButton>(
				Point<int16_t>(BTN_CANCEL_X, BTN_CANCEL_Y), Point<int16_t>(40, 16));
		if (!buttons.count(BtExit))
			buttons[BtExit] = std::make_unique<AreaButton>(
				Point<int16_t>(CLOSE_X, CLOSE_Y), Point<int16_t>(13, 13));

		refresh_buttons();
		center_if_position_unset(dimension);
		LOG(LOG_INFO, "[AnvilDialog] opened 186x195 assets="
#ifdef USE_NX
			<< has_assets
#else
			<< 0
#endif
		);
	}

	bool UIAnvilDialog::is_in_skin(Point<int16_t> local) const
	{
		return local.x() >= SLOT_SKIN_L && local.x() < SLOT_SKIN_R
			&& local.y() >= SLOT_SKIN_T && local.y() < SLOT_SKIN_B;
	}

	bool UIAnvilDialog::is_in_base(Point<int16_t> local) const
	{
		return local.x() >= SLOT_BASE_L && local.x() < SLOT_BASE_R
			&& local.y() >= SLOT_BASE_T && local.y() < SLOT_BASE_B;
	}

	bool UIAnvilDialog::button_contains(uint16_t id, Point<int16_t> local) const
	{
		auto it = buttons.find(id);
		if (it == buttons.end() || !it->second)
			return false;
		return it->second->bounds(Point<int16_t>(0, 0)).contains(local);
	}

	bool UIAnvilDialog::validate(std::string& reason) const
	{
		// 契约 fusionanvil-contract.md:159-161（v83 PutItem 四类校验）：
		//   ① 两件都必须是 Equip；② bodyPart 同；③ 都是武器时子类型同；④ itemId 不同。
		if (!skin.filled || !base.filled)
		{
			reason = REASON_NEED_TWO;
			return false;
		}

		const EquipData& skin_data = EquipData::get(skin.item_id);
		const EquipData& base_data = EquipData::get(base.item_id);
		if (!skin_data.is_valid() || !base_data.is_valid())
		{
			reason = REASON_NOT_EQUIP;
			return false;
		}

		if (skin.item_id == base.item_id)
		{
			reason = REASON_SAME_ID;
			return false;
		}

		// bodyPart：EquipData::get_eqslot() 是 WZ info/islot 归一后的逻辑槽。
		// 契约用 get_bodypart_from_item(itemId, gender=2, &bodyPart, 0)；
		// 本端等价 API 是 EquipData::get_eqslot()（EnumMap 槽位，值 == 官方 BP，见 EquipSlot.h 不变量）。
		if (skin_data.get_eqslot() != base_data.get_eqslot())
		{
			reason = REASON_DIFF_BODY;
			return false;
		}

		// 武器子型：契约用 get_weapon_type 必须相同；本端等价 = itemId/10000（Weapon::Type 枚举值，
		// Weapon.h:26-47：130=单手剑 / 140=双手剑 / 145=弓 …），避免 1302 单手剑与 1402 双手剑混融。
		if (skin_data.is_weapon() && base_data.is_weapon())
		{
			if (Weapon::by_value(skin.item_id / 10000) != Weapon::by_value(base.item_id / 10000))
			{
				reason = REASON_DIFF_WEAPON;
				return false;
			}
		}

		return true;
	}

	bool UIAnvilDialog::fill_from_selection(SlotItem& target, Point<int16_t> local)
	{
		const Player& player = Stage::get().get_player();
		const Inventory& inv = player.get_inventory();

		// 通道一：装备栏（EQUIPPED 已穿戴件）。EquipIcon 未覆写 identity getter，
		// 以 UIEquipInventory::get_selected_eqslot() 为准（同 UIColorPrism::send_icon 范式）。
		if (auto equips = UI::get().get_element<UIEquipInventory>())
		{
			if (equips->is_active())
			{
				EquipSlot::Id eqslot = equips->get_selected_eqslot();
				if (eqslot != EquipSlot::Id::NONE)
				{
					int32_t id = inv.get_item_id(InventoryType::Id::EQUIPPED, eqslot);
					if (id > 0 && EquipData::get(id).is_valid())
					{
						target.filled = true;
						target.inv_type = static_cast<int8_t>(-1);
						target.slot = static_cast<int16_t>(-static_cast<int16_t>(eqslot)); // wire 负
						target.item_id = id;
						target.icon = Texture(ItemData::get_display_icon(id));
						return true;
					}
				}
			}
		}

		// 通道二：背包 EQUIP 栏（背包中未穿戴的装备，契约:158 明确接受两种）。
		if (auto items = UI::get().get_element<UIItemInventory>())
		{
			if (items->is_active() && items->get_tab() == InventoryType::Id::EQUIP)
			{
				int16_t sel = items->get_selected_slot();
				if (sel > 0)
				{
					int32_t id = inv.get_item_id(InventoryType::Id::EQUIP, sel);
					if (id > 0 && EquipData::get(id).is_valid())
					{
						target.filled = true;
						target.inv_type = static_cast<int8_t>(InventoryType::Id::EQUIP);
						target.slot = sel;
						target.item_id = id;
						target.icon = Texture(ItemData::get_display_icon(id));
						return true;
					}
				}
			}
		}

		(void)local;
		return false;
	}

	bool UIAnvilDialog::send_icon(const Icon& icon, Point<int16_t> cursor_position)
	{
		(void)icon;  // Release 下 LOG 为 no-op 时仍显式消费，避免未引用形参告警
		const Point<int16_t> local = cursor_position - position;
		Rectangle<int16_t> win{ position, position + dimension };
		if (!is_in_skin(local) && !is_in_base(local) && !win.contains(cursor_position))
			return true;  // 丢在窗外/非槽区，吞掉图标（不落到地面）

		// 写入左槽（skin = 被牺牲）还是右槽（base = 保留本体），按落点 x 判定（契约:157）。
		SlotItem& target = is_in_skin(local) ? skin : base;
		if (!fill_from_selection(target, local))
		{
			UI::get().emplace<UIOk>(REASON_NOT_EQUIP, [](bool) {});
			LOG(LOG_WARN, "[AnvilDialog] drop rejected: no equippable selection item="
				<< icon.get_item_id());
			return true;
		}
		refresh_buttons();
		LOG(LOG_INFO, "[AnvilDialog] accepted item=" << target.item_id
			<< " slot=" << target.slot << (is_in_skin(local) ? " skin" : " base"));
		return true;
	}

	void UIAnvilDialog::refresh_buttons()
	{
		// 校验全过才点亮 OK（契约:161）：disabled > pressed > hover > normal 的优先级
		// 由 UIElement 按钮状态机处理，这里只切 disabled/normal。
		std::string reason;
		bool ok = validate(reason);
		auto it = buttons.find(BtOK);
		if (it != buttons.end() && it->second && it->second->get_state() != Button::State::PRESSED)
			it->second->set_state(ok ? Button::State::NORMAL : Button::State::DISABLED);
	}

	void UIAnvilDialog::apply_packet()
	{
		std::string reason;
		if (!validate(reason))
		{
			UI::get().emplace<UIOk>(reason, [](bool) {});
			has_result = true;
			result_ok = false;
			LOG(LOG_WARN, "[AnvilDialog] OK rejected: " << reason);
			return;
		}

		// cashSlot：双击带进来的槽优先；侧栏入口（0）则自动在 CASH 栏找 5900000。
		// 服务端 UseCashItemHandler:737-738 会真扣这个槽的道具——绝不写死 0（审计:22 最高风险）。
		const Inventory& inv = Stage::get().get_player().get_inventory();
		int16_t cs = cash_slot;
		if (cs <= 0)
			cs = inv.find_item(InventoryType::Id::CASH, ANVIL_CASH_ITEM_ID);
		if (cs <= 0)
		{
			UI::get().emplace<UIOk>("背包现金栏没有融合外观道具（5900000），请先购买。",
				[](bool) {});
			LOG(LOG_WARN, "[AnvilDialog] OK rejected: no 5900000 in CASH tab");
			return;
		}

		// 发包前播音效：契约:164 原生 play_ui_sound("anvil")。
		// 本端无 anvil 专用音效资源（Audio/Audio.h 枚举无 ANVIL，UI.img 无该 leaf），
		// 等价实现用现有 UI 音 BUTTONCLICK；鼠标点击路径 UIElement.cpp:447 已播一次，
		// 这里仅在直接调用（键盘/脚本）时补播，避免双击叠加两声。
		Sound(Sound::Name::BUTTONCLICK).play();

		// wire 槽：已穿戴为负、背包为正，直接透传（服务端按符号选 EQUIPPED/EQUIP，契约:158,168-175）。
		// 包体顺序 short cashSlot | int 5900000 | short skin | short base（FusionAnvilPackets.h:15-22）。
		FusionAnvilPacket(cs, skin.slot, base.slot).dispatch();
		has_result = true;
		result_ok = true;
		UI::get().emplace<UIOk>(MSG_SUCCESS, [](bool) {});
		LOG(LOG_INFO, "[AnvilDialog] 0x4F fused cashSlot=" << cs
			<< " skin=" << skin.slot << " base=" << base.slot
			<< " skinId=" << skin.item_id << " baseId=" << base.item_id);
		deactivate();
	}

	void UIAnvilDialog::draw(float inter) const
	{
		UIDragElement<PosANVILDIALOG>::draw(inter);
		const Point<int16_t> org = position;

		if (backgrnd)
		{
			// Synthesizing/backgrnd 原生 186x195 origin(0,0)，与窗口尺寸一致，直接 draw 铺满。
			backgrnd.draw(DrawArgument(org));
		}

		// Effect 装饰动画：当前帧 Texture 自带 origin(-7,-76)，draw 传 org 内部减 origin
		// 自动定位到窗口 (7,76)（与 UIBreakthroughStone 特效同范式）。帧推进见 update()。
		if (fx_frame < FX_FRAMES && effect[fx_frame])
			effect[fx_frame].draw(DrawArgument(org));

		hint.draw(org + Point<int16_t>(WIN_W / 2, 26));

		// 双槽可视化：描边格 + 装备图标（契约:143-144 槽矩形；图标 draw 基线 y=135、中心 x=42/111）。
		for (int s = 0; s < 2; ++s)
		{
			const SlotItem& it = (s == 0) ? skin : base;
			const int16_t x = (s == 0) ? SLOT_SKIN_L : SLOT_BASE_L;
			const int16_t y = (s == 0) ? SLOT_SKIN_T : SLOT_BASE_T;
			const int16_t w = (s == 0) ? (SLOT_SKIN_R - SLOT_SKIN_L) : (SLOT_BASE_R - SLOT_BASE_L);
			const int16_t h = (s == 0) ? (SLOT_SKIN_B - SLOT_SKIN_T) : (SLOT_BASE_B - SLOT_BASE_T);
			ColorBox slotbox(w, h, Color::Name::BLACK, it.filled ? 0.45f : 0.25f);
			slotbox.draw(DrawArgument(org + Point<int16_t>(x, y)));
			if (it.icon)
			{
				const Point<int16_t> center = org + Point<int16_t>(
					(s == 0) ? 42 : 111, 135);
				it.icon.draw(DrawArgument(center - Point<int16_t>(ICON_SIZE / 2, ICON_SIZE / 2)));
			}
		}

		skin_label.draw(org + Point<int16_t>(42, 146));
		base_label.draw(org + Point<int16_t>(111, 146));

		UIElement::draw_buttons(inter);
	}

	void UIAnvilDialog::update()
	{
		UIElement::update();
		skin_label.change_text(skin.filled ? std::to_string(skin.item_id)
			: std::string("空"));
		base_label.change_text(base.filled ? std::to_string(base.item_id)
			: std::string("空"));
		refresh_buttons();

		// Effect/0..11 循环装饰动画，100ms/帧（任务书 + 契约:139）。
		// 客户端 update 约 60fps（每 16.7ms 一次）→ 每帧约 6 次 update（≈100ms）。
		// 资源节点实测 delay=120ms（orange-wz 实证），差 20ms 肉眼不可辨，
		// 按任务书/契约取 100ms；证据留此注释。
		if (++fx_delay >= FX_DELAY_MS / 16)
		{
			fx_delay = 0;
			fx_frame = (fx_frame + 1) % FX_FRAMES;
		}
	}

	Cursor::State UIAnvilDialog::send_cursor(bool clicked, Point<int16_t> cursor)
	{
		// 按钮命中优先于窗口拖拽（BtClose 压在标题条内）。
		if (button_contains(BtOK, cursor - position)
			|| button_contains(BtCancel, cursor - position)
			|| button_contains(BtExit, cursor - position))
			return UIElement::send_cursor(clicked, cursor);
		return UIDragElement<PosANVILDIALOG>::send_cursor(clicked, cursor);
	}

	void UIAnvilDialog::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (!pressed)
			return;
		if (escape)
		{
			LOG(LOG_INFO, "[AnvilDialog] ESC close");
			deactivate();
			return;
		}
		// Enter 触发 OK（与 UIViciousHammer 范式一致），键盘路径 apply_packet 自行补音效。
		if (keycode == 13)
			button_pressed(BtOK);
	}

	Button::State UIAnvilDialog::button_pressed(uint16_t id)
	{
		switch (id)
		{
		case BtOK:
			apply_packet();
			return Button::State::PRESSED;
		case BtCancel:
			LOG(LOG_INFO, "[AnvilDialog] cancel");
			deactivate();
			return Button::State::PRESSED;
		case BtExit:
			deactivate();
			return Button::State::PRESSED;
		default:
			return Button::State::DISABLED;
		}
	}

	UIElement::Type UIAnvilDialog::get_type() const { return TYPE; }
}

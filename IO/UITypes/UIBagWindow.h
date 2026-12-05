////////////////////////////////////////////////////////////////////////////////
//  UIBagWindow — 收纳背包（独立额外储物空间，5 分类 tab）
//
//  2026-11-30：5 tab = 装备/消耗/设置/其他/特殊（与主背包 InventoryType 一致），
//  用主背包同款 Tab plate + Locale i18n 文字（不用参考扩展的烘焙 tab 图片）。
//  2026-12-01 资源回归：背景/关闭按钮改用「收纳背包\UI.wz」原生 Bag.img：
//    - 背景 nl::nx::UI["Bag.img"]["Bag"]["backgrnd"]（实测 207x248，与 WIN_W/WIN_H 一致）；
//    - 关闭按钮 nl::nx::UI["Bag.img"]["Bag"]["BtClose"] 四态（实测 12x12，origin 0,0）。
//    - tab 底板仍用 Item/New Tab0/Tab1：Bag.img 的 tabOre/tabScroll/tabChair/tabCash
//      (+Off) 实测仅 17x5 / 33x5 / 25x5 / 23x5（5px 高的小图标，非 34x18 底板），
//      且只有 4 个、语义为矿石/卷轴/椅子/现金，与本窗 5 分类不符 ⇒ 不作底板。
//    - BtOreBag(25x12) 是「打开背包」按钮，归 UIItemInventory 使用，本窗不使用。
//  纠正 README(cashshop-and-storagebag-expansion-2026-11-30/README.md:36) 旧口径
//  （「未使用参考扩展背景图」）：那是把用户「tab 保留 i18n 文字」误读成「整套 UI 资源都不用」。
//  底部 Textfield 支持中文/英文模糊子串搜索；每格数量用 Icon::set_count（ItemNo）。
//  槽位上限 slotLimit 来自服务端快照（2026-12-01 起：独立每类 5 格，每次扩一排 +5，
//  与主背包 slotmax 解耦——见 README「2026-12-01 功能扩展决策」第 48-49 行），显示 N/M 并分页。
//  协议：C→S 0x3724（BagWindowPacket），S→C 0x3725（BagWindowSync::pump）。
//
//  2026-12-01 功能扩展（用户拍板，README:44-50）：
//    · 新增 AUTO / SORT / MERGE / EXPAND 四个操作按钮，派发 C→S action 5/6/3/7。
//    · AUTO：按当前激活 tab 把角色背包同类道具自动收进本窗。做可切换开关 UI
//      （OFF→ON 发包 action5，快照落地后回弹 OFF 可再按）；服务端 s9 为一次性
//      收集语义（StorageBag 无 auto 状态字段），wire 不变。
//    · SORT/MERGE：原 cpp:98-99 建了按钮但 button_pressed 无分支＝死按钮，本轮补全。
//    · EXPAND：弹 UIYesNo 二次确认「1000 点券扩 5 格」，确认才发包；达上限置灰。
//    · 按钮素材：orange-wz 实测 Bag.img/Bag 只有 BtClose/BtOreBag/backgrnd/tab*，
//      无 BtAuto/BtExpand/BtSort（lead 2026-12-01 get_detail 复核纠正早前假阳性），
//      故四钮一律 AreaButton + Text 文字标签，禁用色灰字 + set_state(DISABLED) 置灰。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../Components/Icon.h"
#include "../Components/Slider.h"    // 问题3（2026-12-01）：真 Slider 组件（Basic.img/VScr4）
#include "../Components/Textfield.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"
#include "../../Net/Handlers/BagWindowSync.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ms
{
	class UIBagWindow : public UIDragElement<PosBAGWINDOW>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::BAGWINDOW;
		// 2026-12-01 结构性根治（前 5 轮补分支/调坐标全失败，换本质方案）：
		// FOCUSED=true 使 UIStateGame::send_cursor(:892-902) 在焦点窗 active 时
		// 把全部光标直接 return focusedelement->send_cursor，角色背包/地图永远收不到
		// 点击/drag/tooltip；旧 cpp:549-577 的代理转发是给错误焦点模型打的补丁
		// （只在光标落窗外时手动转给 UIItemInventory，依旧吞掉地图/装备窗/右键）。
		// 改 false → 本窗回归普通层级派发（get_front 命中即送），拖拽/tooltip/点击
		// 全走原生 route，零特例。代价：普通字符键不再直达本窗 send_key，
		// 故搜索框改走 UI::focus_textfield 常规通道（UI.cpp:662-685），
		// 参照 storagebag.cpp:1092-1098「只在搜索框 active 时吃按键」。
		static constexpr bool FOCUSED = false;
		// TOGGLED 保持 false：UI::emplace<T>(UI.h:100-113) 依赖 pre_add 返回
		// 有效迭代器才构造新窗；TOGGLED=true 时 pre_add(:1177-1222) 恒返回 end()
		// → 首次也构造不出本窗。BT_BAG/F9 的 toggle 由 UIItemInventory::button_pressed
		// 自行判断 active→remove（见该文件 BT_BAG 分支），语义等价且不破首开。
		static constexpr bool TOGGLED = false;

		static constexpr int16_t WIN_W = 207;
		static constexpr int16_t WIN_H = 248;
		static constexpr int16_t KINDS = 5;
		static constexpr int16_t COLS = 5;
		static constexpr int16_t ROWS = 5;
		static constexpr int16_t VISIBLE = COLS * ROWS;   // 25
		static constexpr int16_t CELL = 31;
		static constexpr int16_t PITCH_X = 36;
		static constexpr int16_t PITCH_Y = 34;
		static constexpr int16_t GRID_X = 8;
		static constexpr int16_t GRID_Y = 50;

		UIBagWindow();
		~UIBagWindow() override;
		// 2026-12-05 单向联动：外部(主背包关闭)请求关窗，只挂pending_close，
		// 走update()安全remove(先清draggedicon)，禁止直接UI::remove。
		void request_close();

		void draw(float inter) const override;
		void update() override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		// 2026-12-01 互拖修复（问题1）：双击本窗格子 = 取出（原单击立即 withdraw 与拖拽冲突，
		// 改为单击抓起、双击取出，对齐原生 UIItemInventory::doubleclick :876 的分工）。
		// UIStateGame::doubleclick :325-330 命中 front 后转发至此。
		void doubleclick(Point<int16_t> cursorpos) override;
		// 2026-12-01 互拖：角色背包道具拖到本窗格子时由 UIStateGame::drop_icon
		// 调本方法（get_front→send_icon）；从 icon 取来源槽位发 DEPOSIT(action2)。
		// 同时处理"扩展背包自身图标拖到本窗另一格"= MOVE(action4) 同窗重排。
		bool send_icon(const Icon& icon, Point<int16_t> cursorpos) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		// 2026-12-01 结构性补齐：右击本窗格子 = 取出到角色背包（WITHDRAW action1），
		// 与 Repair 版本 slotlock 的「右键存入/取出」语义对齐（本端方向=从扩展背包取出）。
		// UIStateGame::rightclick(:355-360) get_front 命中后转发至此。
		void rightclick(Point<int16_t> cursorpos) override;
		// 问题3（2026-12-01）：滚轮驱动 Slider（与 UIItemInventory::send_scroll 同款入口）。
		void send_scroll(double yoffset) override;
		// 问题3：光标离开窗口时释放 slider 拖拽态（与 UIItemInventory::remove_cursor 同款）。
		void remove_cursor() override;
		// 按钮派发：BT_CLOSE/ESC 只置 pending_close（延迟到 update() 脱栈后关窗，
		// 禁止在此同步 UI::remove 自身）；BT_TAB0..4 切分类；BT_PAGE_UP/DOWN 翻页；
		// BT_AUTO/BT_SORT/BT_MERGE/BT_EXPAND 派发 C→S action 5/6/3/7（见协议注释）。
		Button::State button_pressed(uint16_t buttonid) override;
		UIElement::Type get_type() const override;

		// 由主线程 pump 调用：落地某一分类的快照。
		void apply_snapshot(const BagWindowSnapshot& snap);

	private:
		// 2026-12-01 互拖（拖出方向）：扩展背包格子的拖拽图标载荷。
		// 继承 Icon::Type，携带 bagKind/bagSlot/itemId/quantity，让角色背包
		// UIItemInventory::send_icon 能识别"来自扩展背包"并回发 WITHDRAW(action1)。
		// 识别契约（零 RTTI、零公共枚举改动）：
		//   get_inventory_tab() 返回 NONE —— 角色背包自身 ItemIcon 永远返回真实 tab，
		//     NONE 只可能是扩展背包/非背包来源；再配合 get_item_id()>0 双重确认。
		//   get_inventory_slot() 返回扩展背包真实 slot（WITHDRAW 要用）。
		class BagItemIcon : public Icon::Type
		{
		public:
			BagItemIcon(int8_t k, int16_t s, int32_t id, int16_t q)
				: kind(k), slot(s), itemId(id), quantity(q)
			{}
			// 2026-12-01 问题1「抓取丢掉」：把图标拖到地图/背包外松手时，UIStateGame::drop_icon
			// 的 get_front() 命中不到任何 UI → 走 icon.drop_on_stage()。原先空实现导致道具
			// 从光标消失但服务端没动（幽灵操作）。现发 WITHDRAW(action1) 整栈取出 =
			// 从扩展背包移除（等价于原生背包"拖到地丢弃"的取出语义）。
			void drop_on_stage() const override;
			void drop_on_equips(EquipSlot::Id) const override {}
			bool drop_on_items(InventoryType::Id, EquipSlot::Id, int16_t, bool) const override { return true; }
			void drop_on_bindings(Point<int16_t>, bool) const override {}
			void set_count(int16_t c) override { quantity = c; }
			Icon::IconType get_type() override { return Icon::IconType::ITEM; }
			int16_t get_inventory_slot() const override { return slot; }
			int32_t get_item_id() const override { return itemId; }
			InventoryType::Id get_inventory_tab() const override { return InventoryType::Id::NONE; }
			// 复用 macro_index 通道把 bagKind 透给 UIItemInventory::send_icon（WITHDRAW 要 kind）。
			// 安全：本分支只认 get_inventory_tab()==NONE 且 itemId>0 的扩展背包图标；
			// 技能/宏图标 itemId=0 或带真实 tab，不会误入。
			int32_t get_macro_index() const override { return static_cast<int32_t>(kind); }
			// 供同窗重排 MOVE(action4) 读取来源真实 slot（drop_on_stage 发包用）。
			int16_t get_bag_slot() const { return slot; }
			int8_t get_bag_kind() const { return kind; }
		private:
			int8_t kind;
			int16_t slot;
			int32_t itemId;
			int16_t quantity;
		};

		enum Buttons : uint16_t
		{
			BT_TAB0 = 0,
			BT_TAB4 = BT_TAB0 + KINDS - 1,
			BT_AUTO,          // action 5：按当前 kind 自动收集（一次后灰，重开恢复）
			BT_SORT,          // action 6：整理（原死按钮，本轮接通）
			BT_MERGE,         // action 3：合并同类（原死按钮，本轮接通）
			BT_EXPAND,        // action 7：扩 5 格（确认窗 + 达上限置灰）
			BT_CLOSE,
			BT_PAGE_UP,
			BT_PAGE_DOWN
		};

		void rebuild_icons();
		// 问题3：按当前分类经搜索过滤后的条目数刷新 Slider 的 rowmax（每档=一页25格）。
		void sync_slider();
		size_t slot_at(Point<int16_t> cursorpos) const;   // 返回可见格索引，VISIBLE=未命中
		void request_open();
		// 文字兜底按钮绘制（BA_AUTO/SORT/MERGE/EXPAND）：按钮自身 AreaButton 无贴图，
		// 这里按按钮当前 state 选白/灰字 + 半透明底框；置灰时灰字且 is_active()=false。
		void draw_text_button(Point<int16_t> at, Point<int16_t> dim,
		                      const std::string& label, bool disabled) const;
		// 把 auto_on/at_capacity 反映到四个按钮的 Button::State（DISABLED 时
		// UIElement.cpp:418 is_active()=false，点击不会被派发）；构造/快照落地/AUTO 执行后调用。
		void sync_action_buttons();

		// 2026-12-01 tooltip 补齐：hover 本窗格子时按 itemId 走 UI::show_item/
		// show_equip（与 UIItemInventory::show_item:1852-1863 同款），离开时 clear。
		// parent 用 ITEMINVENTORY：Tooltip::Parent 无 BAGWINDOW 枚举
		// （Components/Tooltip.h:41-53），复用 ITEMINVENTORY 槽位不与该窗共存冲突
		// （两窗 tooltip 由 UIStateGame 单例互斥，同帧 clear→show 无闪烁）。
		void show_slot_tooltip(size_t slot);
		void clear_tooltip();
		// 2026-12-03 问题1：右上角四操作按钮 hover 命中（返回 0..3=AUTO/SORT/MERGE/EXPAND，-1=未命中）。
		// 光标绝对坐标 → 减本窗 position → 与 ACTION_X/ACTION_Y/ACTION_W/ACTION_H 比对（几何在 cpp 匿名 namespace）。
		int action_at(Point<int16_t> cursorpos) const;

		// 2026-12-01 位置记忆：UIDragElement<PosBAGWINDOW> 基类已在拖动松手时
		// Setting<T>::save(position)（UIDragElement.h:33-43/64-72）并在构造 load(:84)，
		// 但旧构造 cpp:205-213 无条件 anchor_right_of_box/center 覆盖已保存位置。
		// 修法在构造内联判定「用户是否已拖过」（load != 默认）→ 保留位置不覆盖。

		// 2026-12-04 吸附跟随宿主展开收缩（bag-ui-sticky-audit 方案）：
		// 构造期 anchor 只算一次，宿主 enable_full 改 dimension 后本窗不跟随。
		// last_host_dim 记录上次锚定时的宿主尺寸；update() 开头检测变化即重锚。
		// anchor_follow_enabled = !user_moved —— 用户拖过的位置是权威，禁止自动重锚。
		// 2026-12-05 吸附跟随：宿主位置也纳入检测（拖动主背包时只改position不改dimension）。
		Point<int16_t> last_host_pos = Point<int16_t>(0, 0);
		Point<int16_t> last_host_dim = Point<int16_t>(0, 0);
		bool anchor_follow_enabled = true;

		// 2026-12-01 拖拽图标来源标记：drag_icon 持 icons[s].get() 裸指针跨窗存活
		// （UIStateGame::draggedicon=Optional<Icon> 仅存指针，Template/Optional.h:25-59）。
		// 关窗析构 icons 数组后该裸指针悬空 = UAF。本标志记录「本窗正在提供拖拽图标」，
		// pending_close 路径据此先清全局 draggedicon 再 remove(TYPE)。
		bool drag_source_active = false;
		Icon* drag_source_icon = nullptr;
		// 2026-12-02 double-click equip (two-step, no server direct-equip action):
		// >0 = itemId waiting to be auto-equipped after WITHDRAW lands it in
		// the player inventory; update() polls UIItemInventory::find_item_slot
		// and sends EquipItemPacket once the item appears. 0 = idle.
		int32_t pending_equip_itemid = 0;
		EquipSlot::Id pending_equip_slot = EquipSlot::Id::NONE;
		bool pending_equip_cash = false;
		int32_t pending_equip_ticks = 0;   // safety timeout (~10s at 60fps)
   // 指向本窗被拖起的 icons[s]，仅用于关窗时来源精确比对

		// 问题3（2026-12-01 真机截图修正）：白格区右侧需要真正的上下滚动组件，
		// 不是 BT_PAGE_UP/DOWN 翻页按钮。参照 UIItemInventory.cpp:446-455 的 Slider 用法：
		// type=4 → Slider.cpp:44 拼 VScr4（本端 Basic.img/VScr4 实测存在，thumb 15x13），
		// vertical=Range(GRID_Y, GRID_Y+ROWS*PITCH_Y) 覆盖 5 行网格，x=白格区右侧。
		// 按当前分类经搜索过滤后的条目数动态 setrows（rowmax = ceil(count/COLS)）。
		Slider slider;
		Texture backgrnd;
		// 2026-12-01 问题4：tab 视觉/交互整体换成角色背包 UIItemInventory 分支——
		// 底板用 TwoSpriteButton(Tab0 灰 / Tab1 粉)，文字用 Item["Tab"]["disabled"/"enabled"]
		// 烘焙贴图，选中态用 Button::State::PRESSED/NORMAL 切换（原生
		// UIItemInventory.cpp:264-295 / :589-598 / :861-864 同款）。不再用 Locale::text+自绘。
		Texture tab_text_normal[KINDS];
		Texture tab_text_pressed[KINDS];
		// 2026-12-02 问题④：右上角四操作原生 12x12 图标（live UIWindow.img/Item
		// 实测存在，orange-wz 导出确认红底白线原生配色）。缺节点则 is_valid()=false
		// → draw() 回退改进版文字按钮，零崩溃。
		Texture action_icons[4];
		// 2026-12-03 问题5：未解锁槽位原生占位贴图 = Item["disabled"]（32×32，角色背包同款）。
		Texture slot_disabled_icon;
		std::array<std::unique_ptr<Icon>, VISIBLE> icons;
		std::vector<BagSlotItem> items[KINDS];   // 每个分类的全量道具（按 slot）
		int16_t slot_limits[KINDS] = {};

		// 2026-12-01 扩展语义（README:46-49）：
		//  auto_on  AUTO 开关态。服务端权威 s9 BagWindowHandler action=5 是
		//  「一次性自动收集」而非状态开关（StorageBag 无 auto 标志，wire 只带
		//  byte action+kind），故本端实现为开关式 UI：OFF→ON 发 action5 并收集，
		//  收集快照落地后回弹 OFF（明示"本次已执行"），再按一次重新收集。
		//  这样"按一次=一次收集"语义与服务端一致，UI 上呈现可切换状态而非一次性置灰。
		//  slot_limit  当前激活 kind 的槽位上限（= slot_limits[kind]，快照驱动；默认每类 5）。
		//  at_capacity 当前 kind 是否已达上限（快照 atCapacity；EXPAND 置灰依据）。
		bool auto_on = false;
		int16_t slot_limit = 0;
		bool at_capacity = false;
		// 快照按 kind 落地，AUTO/EXPAND 只作用于当前激活 kind；切 tab 时用数组回灌上面两个镜像。
		bool at_capacity_flags[KINDS] = {};

		int8_t kind = 0;          // 当前分类 0..4
		int16_t page = 0;         // 当前页（每页 25 格）
		bool has_data[KINDS] = {};

		// P0 关闭闪退（0xc0000409 / STATUS_STACK_BUFFER_OVERRUN / ucrtbase fastfail）：
		// 关闭请求只在此挂旗，真正 UI::remove(TYPE) 延迟到 update() 末尾执行。
		// 根因链（audit 已定位，逐行核实）：
		//   UIStateGame.cpp:891  focused->send_cursor
		//   → UIBagWindow.cpp send_cursor → UIElement.cpp:402 send_cursor
		//   → UIElement.cpp:413  for (auto& btit : buttons)  迭代中
		//   → UIElement.cpp:436  btit.second->set_state(button_pressed(btit.first))
		//   → UIBagWindow::button_pressed 旧实现同步 UI::get().remove(TYPE)
		//   → UI.cpp:740  state->remove(type)
		//   → UIStateGame.cpp:1277  element.reset()  析构自身（~UIBagWindow）
		//   → UIElement.h buttons map 销毁 → 回卷到 UIElement.cpp:436 对已释放 Button 写状态 = UAF
		//     + UIElement.cpp:413 ++iter 遍历已销毁容器 = 二次 UAF → CRT fastfail。
		// 反证：UIStateLogin::remove 用 release() 不析构，故 UICharSelect 同类写法不崩；
		//       仅 UIStateGame::remove 用 reset()，全工程只有本窗在 button_pressed 内同步 remove 自身。
		// 结论：button_pressed/send_key 内禁止直接 remove，必须走本旗标 + update() 延迟关闭。
		bool pending_close = false;

		Textfield search_field;
		Text count_label;
		Text page_label;
	};
}

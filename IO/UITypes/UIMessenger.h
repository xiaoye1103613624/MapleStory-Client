//////////////////////////////////////////////////////////////////////////////////
//	Wave A · Messenger 聊天室（协议闭环：出站 122 / 入站 313）
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../Components/Textfield.h"

#include "../../Graphics/Texture.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Animation.h"
#include "../../Character/Look/CharLook.h"
#include "../../Net/Login.h"

#include <array>
#include <deque>
#include <memory>
#include <string>

namespace ms
{
	class UIMessenger : public UIDragElement<PosMESSENGER>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::MESSENGER;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIMessenger();

		void draw(float inter) const override;
		void update() override;
		// SavedPosClamped：PosMESSENGER 越界夹回视口。
		void update_screen(int16_t new_width, int16_t new_height) override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		void send_scroll(double yoffset) override; // 2026-12-03 历史滑动（原生CCtrlScrollBar）
		UIElement::Type get_type() const override;

		void toggle_active() override;

		/// 用户主动开窗时建房（messengerid=0）；已在房 / 仅被邀请进房则 noop。
		void try_create_room();
		void set_state(uint8_t s); // 2026-12-03 三态切换
		uint8_t get_state() const { return state; }

		void set_local_pos(int8_t pos);
		void set_member(int8_t pos, const std::string& name, int8_t channel, const LookEntry& look);
		void clear_member(int8_t pos);
		void append_chat(const std::string& line);
		/// s2c mode=6：区分真聊天（含 " : "）与打字指示（尾字符 0/1，对照 Angel 083 CUIMessenger::OnChat @ 0x8515d7）。
		void handle_messenger_chat(const std::string& text);
		bool in_room() const { return in_room_; }

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		enum Buttons : uint16_t
		{
			BtClose,
			BtEnter,
			BtMin,   // 2026-12-03 三态最小化（原生 id1001）
			BtMax    // 2026-12-03 三态最大化（原生 id1002）
		};

		struct Slot
		{
			bool occupied = false;
			bool typing = false; // 对方正在输入（chatBalloon GA_REPEAT）
			std::string name;
			int8_t channel = 0;
			LookEntry look;
			std::unique_ptr<CharLook> charlook;
			Animation balloon; // 每座独立动画时钟
		};

		// 底板画了 4 枚名牌（NameBar/0..3，灰/蓝/红/绿，三上一中），模型却只留 3 格
		// ⇒ 服务端发到 pos=3 时 set_member 直接 return，第 4 枚名牌永远是空的。
		// 按绘制面收敛成 4（UIWhisperTargetDlg 同族教训：绘制与命中/取数必须同源）。
		static constexpr size_t NAMEBAR_COUNT = 4;
		static constexpr size_t SLOT_COUNT = 4;
		static constexpr size_t CHAT_LINES = 8;

		// —— 版式常量：全部是窗口内坐标（Messenger 一族切片 origin 都是 (0,0)，
		//    所以 draw 点 == 可见左上角）。逐条测量依据见
		//    docs/features/ui-v83-window-restore/evidence/w4-chatbar/messenger-layers.md
		//
		// 聊天历史白框：backgrnd 的 WHITE 带是 y150..301，但 240 高的 backgrnd2
		// 叠在它上面盖住了 y0..239，所以可见白框只有 y240..301（62 行）。
		// A11M 未加 text_shift 时字形顶 ≈ draw_y + 10，故首行 draw_y = 231 → 字形 241。
		static constexpr int16_t CHAT_LOG_TOP = 231;
		static constexpr int16_t CHAT_LOG_LINE_H = 14;
		// 4 行 = 字形 241..296，离框底 301 还留 5，第 5 行就会顶出白框
		static constexpr size_t CHAT_LOG_VISIBLE = 4;
		// 输入槽：Angel 083 CUIMessenger::SetCtrl @ 0x8505e2（展开态）
		// CCtrlEdit::Create(..., id=1005, x=9, y=318, w=207, h=15)。
		// 烤图黑边仍是 y317/y333、x9..245；右侧留给 BtEnter(247,322)。
		static constexpr int16_t CHAT_INPUT_X = 9;
		static constexpr int16_t CHAT_INPUT_Y = 318;
		static constexpr int16_t CHAT_INPUT_W = 207;
		static constexpr int16_t CHAT_INPUT_H = 15;
		// 与 UIChatBar 同一套（那边真机验过）：把字形从 bounds 顶 +10 抬回槽内。
		static constexpr int16_t CHAT_INPUT_TEXT_SHIFT_Y = -9;
		// BtEnter 39x17。真机逐格（evidence/w4-chatbar/messenger-layers.md §7）：
		// 原生帧里橙色 ENTER 徽标在窗口坐标 x252..279，本贴图徽标在钮内 x5..32
		// ⇒ 钮左上 x = 252-5 = 247。
		// （R14-10 曾按「参考图 local x250」把它从 247 改成 245，那是漏算了参考帧
		//   左边被裁掉的 2px：同一帧里输入槽读成 x7..243，而切片 backgrnd 自己是
		//   x9..245，四枚名牌、backgrnd3 页签条也都差这 2px。补回 2px 后三处烘焙层
		//   与徽标同时归零，245 才是把钮挪偏的那一步。）
		static constexpr int16_t BT_ENTER_X = 247;
		static constexpr int16_t BT_ENTER_Y = 322;
		// 关闭钮：Angel 083 CUIMessenger::SetCtrl @ 0x8505e2 m_nState!=2 时
		// CCtrlButton::Create(…, x=276, y=6)，资源串 UI/Basic.img/BtClose3。
		// 本包无可用 BtClose3 → close_btn()（BtClose 12×12）；坐标仍按 IDA 立即数。
		static constexpr int16_t BT_CLOSE_X = 276;
		static constexpr int16_t BT_CLOSE_Y = 6;

		// 立绘脚点（相对 NameBar 左上）：NameBar 89×19 → 水平中线 44；
		// 垂直贴名牌上沿再上抬 10（TAN 面板 y26..117，脚点≈98 时 0.70 身高约 50px 不撞标题）。
		// 证据：messenger-layers.md §2–3；r495/r474 缩放经验值（无原生 oracle，待真机微调）。
		static constexpr float LOOK_SCALE = 0.70f;
		static constexpr int16_t LOOK_FOOT_DX = 44;
		static constexpr int16_t LOOK_FOOT_DY = -10;
		static constexpr int16_t LOOK_NAME_DX = 44;
		static constexpr int16_t LOOK_NAME_DY = 2;

		// chatBalloon：Angel 083 CUIMessenger::SetAvatar @ 0x84f44b 两处图层位移 (-45,4) 与 (-28,-100)；本端以 y -100 为主、脚点 + 0.70 缩放
		// → 近似 (-45*0.70, -100*0.70) ≈ (-31,-70)。083 无 (-45,-100) 这一对，见 drop 面外 round55 notes §1.3。
		static constexpr int16_t BALLOON_DX = -31;
		static constexpr int16_t BALLOON_DY = -70;

		// blink：Angel 083 CUIMessenger::Update @ 0x84e930 置 m_nBlink=30；每 tick -1，==15 隐、==0 重置并显。
		// 原生仅 m_nState==2（最小化标题条）才闪；本端无 Min 态，收消息时在标题条右上闪烁。
		static constexpr int16_t BLINK_TICKS = 30;
		static constexpr int16_t BLINK_HALF = 15;
		static constexpr int16_t BLINK_DRAW_X = 260; // 295-21(close)-14 ≈ 标题条右
		static constexpr int16_t BLINK_DRAW_Y = 4;

		// 打字状态节流：Angel 083 CUIMessenger::Update @ 0x84e930 m_tRestUpdateState=3000（ms 量级）。
		static constexpr int32_t TYPING_THROTTLE_MS = 3000;

		void leave_room();
		void prompt_invite();
		void send_chat(const std::string& text);
		/// s9 建房/进房对本机只发 joinMessenger(pos) 不带 look；用本机 Player::CharLook 填座位。
		void fill_local_look(int8_t pos);
		void start_blink();
		void set_slot_typing(int8_t pos, bool typing);
		void send_typing(bool typing);
		int8_t find_slot_by_name(const std::string& name) const;

		bool has_assets;
		bool in_room_;
		bool create_sent;
		bool input_typing_sent; // 已上报「正在输入」
		int8_t local_pos;
		uint8_t state = 0; // 2026-12-03 Messenger三态
		int16_t blink_ticks; // >0 闪烁中；偶半显、奇半隐（对齐 ToggleBlink）
		int32_t typing_throttle_ms;
		std::string selected_name;

		Texture backgrnd;
		Texture backgrnd2;
		Texture backgrnd3;
		Texture blink; // UIWindow.img/Messenger/blink 12×10 橙标
		Animation balloon_proto; // chatBalloon/0..4 样板，座位拷贝用
		std::array<Texture, NAMEBAR_COUNT> namebars;
		std::array<Point<int16_t>, NAMEBAR_COUNT> namebar_pos;
		std::array<Slot, SLOT_COUNT> slots;
		std::array<Text, SLOT_COUNT> slot_labels;

		std::deque<std::string> chat_log;
		std::deque<Text> chat_labels;
		size_t chat_scroll = 0; // 2026-12-03 历史滚动偏移
		Textfield chat_input;
	};
}

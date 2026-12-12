//////////////////////////////////////////////////////////////////////////////////
// UIChatEmoticon — Kaentake 动态聊天表情选择窗（原生移植 2026-11-18）
//
// 入口：聊天栏表情按钮（UIChatBar::BtChatEmoticon）。
// 数据：Effect/ChatEmoticon.img/Dynamic{0..3}/{id}/effect/{frame}（资源已入 live）。
// 发包：ChatEmoticonPacket(id) → s9 ChatEmoticonHandler → 同图广播 → 他人头顶动画。
// 协议：CHAT_EMOTICON C 0x3715 / S 0x3716；白名单 ID 四组，与服务端 handler 一致。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Graphics/Geometry.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ms
{
	class UIChatEmoticon : public UIDragElement<PosCHATEMOTICON>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::CHATEMOTICON;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIChatEmoticon();

		void draw(float inter) const override;
		void update() override;
		Button::State button_pressed(uint16_t buttonid) override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void send_scroll(double yoffset) override;   // 滚轮翻页（滚动条可靠交互）
		UIElement::Type get_type() const override;

		// 头顶动画播放（由收包 handler 调用，在目标角色 charId 对应位置显示）。
		static void show_overhead(int32_t char_id, int32_t emoticon_id);
		static void update_overhead();
		// 由 Stage 绘制链每帧调用，绘制所有活动头顶表情动画。
		// viewpos = camera.position(alpha)，与角色屏幕坐标口径一致（MapChars.cpp:42）。
		static void draw_overhead(Point<int16_t> viewpos, float alpha);

	private:
		enum Buttons : uint16_t
		{
			BtClose = 1000,
			BtTabBase = 2000,   // 2000..2003 = Dynamic0..3
			// B 方案 P1：翻页按钮（原实现只有 tab 无翻页，270 个 ID 仅前 35/页可达）。
			// 用不可见 AreaButton 命中区，箭头与页码在 draw() 内绘制，与 tab/close 同款。
			BtPagePrev = 3000,
			BtPageNext = 3001,
		};

		struct EmoticonEntry
		{
			int32_t id;
			Texture icon;   // 首帧缩略图（可能为空）
			bool usable = false;
		};

		// 对齐移植包 DLL 原生布局（chatemoticon.cpp:35-42）：
		// 窗口 384x314，网格原点 (9,51)，单元格 85x60，4列×4行；表情帧实测正是
		// 85x60(ARGB4444)，按原尺寸居中即可（DLL BlitCentered:206-216 不缩放）。
		static constexpr int16_t WIN_W = 384;
		static constexpr int16_t WIN_H = 314;
		static constexpr int16_t HEADER_H = 36;
		static constexpr int16_t GRID_LEFT = 9;
		static constexpr int16_t GRID_TOP = 51;
		static constexpr int16_t CELL_W = 85;
		static constexpr int16_t CELL_H = 60;
		static constexpr int16_t COLS = 4;
		static constexpr int16_t ROWS = 4;
		static constexpr int16_t PER_PAGE = COLS * ROWS;
		static constexpr int16_t TAB_COUNT = 4;
		// 原生竖向滚动条（DLL chatemoticon.cpp:47-49,525-549）：
		// x=364、轨道顶=47、长=253，四段 12x12 贴图 VScr/enabled/{prev0,next0,base,thumb0}。
		static constexpr int16_t SCROLL_X = 364;
		static constexpr int16_t SCROLL_TOP = 47;
		static constexpr int16_t SCROLL_LEN = 253;
		static constexpr int16_t SCROLL_BTN = 12;

		void build_ids();
		void load_page_icons();
		int32_t page_count() const;
		int16_t cell_at(Point<int16_t> cursorpos) const;

		// B3：绘制所需成员 —— 任务描述里的 "page_label" 原文件并不存在，这里新增。
		// page_label 常驻实例避免每帧构造 Text；tab 标签为静态 4 个，draw 内按需构造。
		mutable Text page_label;  // draw() const 内 change_text，需 mutable

		// 原生滚动条四段贴图（构造时从 Basic.img/VScr/enabled 加载）。
		Texture scroll_base;
		Texture scroll_prev;
		Texture scroll_next;
		Texture scroll_thumb;

		int16_t tab = 0;
		int16_t page = 0;
		std::vector<std::vector<int32_t>> ids_by_tab;   // 每类的全部 ID
		std::vector<EmoticonEntry> page_entries;         // 当前页条目（含缩略图）
	};
}

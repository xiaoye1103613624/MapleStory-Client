//////////////////////////////////////////////////////////////////////////////////
//	Left-side vertical icon dock — SideMenu tree + folder flyout (1A).
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIElement.h"
#include "../../Util/SideMenuConfig.h"
#include "../../Graphics/Text.h"

#include <string>
#include <vector>

namespace ms
{
	class UISideIconBar : public UIElement
	{
	public:
		static constexpr Type TYPE = UIElement::Type::SIDEICONBAR;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = false;

		UISideIconBar();

		void draw(float inter) const override;
		void update() override;
		void update_screen(int16_t new_width, int16_t new_height) override;

		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void remove_cursor() override;

		UIElement::Type get_type() const override;

		void reload_config();

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		// 点击回调运行在 UIElement::send_cursor 遍历 buttons 的循环内；此处若直接
		// rebuild_buttons()（buttons.clear()）会使正在遍历的迭代器失效 → 下一次
		// UIElement.cpp:386 btit.second->bounds() 访问野指针 c0000005（WER 实测）。
		// 因此点击里只改数据+置脏，真正的 clear/重建延迟到 update() 里做。
		void defer_rebuild();

		enum Buttons : uint16_t
		{
			BT_MAIN = 0,
			BT_ROOT0 = 1,
			BT_FLY0 = 200
		};

		// 目录右侧 flyout：1A 约定只横排成员图标（贴目录右，无底板/无出现动画）。
		static constexpr int16_t SLOT_GAP = 4;
		static constexpr int16_t FLY_GAP = 8;
		static constexpr int16_t FLY_PITCH_X = 56;
		static constexpr int16_t FLY_PITCH_Y = 62;   // 图标 34 + 标题一行空间
		static constexpr int16_t FLY_COLS = 6;
		static constexpr int16_t ICON_SIZE = 34;    // 所有成员/目录图标统一渲染尺寸
		static constexpr int16_t TITLE_H = 14;      // 成员底部标题行高
		static constexpr int16_t MARGIN_X = 4;
		static constexpr int16_t MAX_ROOT = 16;
		static constexpr int16_t MAX_FLY = 24;
		static constexpr size_t ATLAS_BASE = 0x534D4E55ull; // 'SMNU'

		void rebuild_buttons();
		void layout_buttons();
		void layout_flyout();
		void clear_flyout_buttons();
		void toggle_folder(const std::string& folder_id);
		void close_flyout();
		void dispatch_item(const SideMenuConfig::Item& item);
		void dispatch_npc_script(const std::string& arg);
		bool try_make_frame_button(uint16_t id, const std::string& icon_key, size_t atlas_slot, bool has_update = false);
		bool make_btmain_button();

		SideMenuConfig::Document doc;
		std::vector<SideMenuConfig::Item> root;
		std::vector<uint16_t> root_button_ids;
		std::vector<SideMenuConfig::Item> fly_items;
		std::vector<uint16_t> fly_button_ids;
		std::vector<Text> fly_titles;        // 与 fly_button_ids 一一对应，图标底部标题
		// 192 ShortCutUI/newIcon/{0..3} 更新角标（4 帧动画）
		std::vector<Texture> new_icon_frames;
		bool has_new_icon = false;
		Text arrow_text;    // 192 成员展开箭头（有子项时显示）
		std::string expanded_folder_id;
		int16_t hover_folder_id_index = -1;  // 当前 hover 的目录（tooltip 去重）
		int16_t hover_fly_index = -1;        // 当前 hover 的 flyout 叶子（标题 tooltip 去重）
		int16_t view_w = 800;
		int16_t view_h = 600;
		int reload_cooldown = 0;
		bool hover_main_opened = false;
		bool rebuild_pending = false; // defer_rebuild() 置位，下一帧 update() 统一重建
		// 每次 rebuild_buttons() 递增。send_cursor 遍历按钮时若 generation 变化，
		// 说明 dispatch→emplace 间接触发了重建，正在遍历的 unique_ptr 已析构 → 必须中止遍历。
		uint32_t buttons_generation = 0;
	};
}

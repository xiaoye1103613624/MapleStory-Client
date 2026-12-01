//////////////////////////////////////////////////////////////////////////////////
//	Wave A #2 · PartySearch（队长自动匹配；s9 START/UPDATE，无列表板回包）
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"

#include "../../Graphics/Texture.h"
#include "../../Graphics/Text.h"
#include "../Components/Textfield.h"
#include <array>
#include <functional>

namespace ms
{
	class UIPartySearch : public UIDragElement<PosPARTYSEARCH>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::PARTYSEARCH;
		// Esc 需优先落到本窗（否则外层 GameMenu/脏焦点会吞掉关闭）。
		static constexpr bool FOCUSED = true;
		static constexpr bool TOGGLED = true;

		UIPartySearch();

		void draw(float inter) const override;
		void update() override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		UIElement::Type get_type() const override;

		void toggle_active() override;
		void set_searching(bool on);
		bool is_searching() const { return searching; }

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		enum Buttons : uint16_t
		{
			BtClose,
			BtStart,
			BtStop,
			BtPause,
			BtCancel,
			BtReg
		};

		void start_search();
		void recompute_jobs_mask(); // 2026-12-01：按职业复选框勾选重算 jobs_mask
		void sync_fields();         // 2026-12-01：输入框文本 → min/max/members
		// 三端原生对齐（Angel TabPartySearch@0x879364/0x8793a1）：
		// hold=暂挂（保留报名设置/窗口，仅发注销包），stop=停止（清设置+关窗）。
		void hold_search();
		void stop_search();

		bool has_assets;
		bool searching;
		bool held; // 原生 state=2：暂挂（保留设置），区别于 stop 的 state=0
		int32_t min_level;
		int32_t max_level;
		int32_t jobs_mask;

		// 2026-12-01：完整筛选面板（截图形态）——等级/人数输入 + 26 职业复选框。
		Textfield lv_min_field;
		Textfield lv_max_field;
		Textfield members_field;
		std::array<bool, 26> job_checked{};
		std::array<Text, 26> job_labels;
		Texture check_off;
		Texture check_on;

		Texture backgrnd;
		Text status_label;
	};
}

//////////////////////////////////////////////////////////////////////////////////
//	This file is part of the continued Journey MMORPG client					//
//	Copyright (C) 2015-2019  Daniel Allendorf, Ryan Payton						//
//																				//
//	This program is free software: you can redistribute it and/or modify		//
//	it under the terms of the GNU Affero General Public License as published by	//
//	the Free Software Foundation, either version 3 of the License, or			//
//	(at your option) any later version.											//
//																				//
//	This program is distributed in the hope that it will be useful,				//
//	but WITHOUT ANY WARRANTY; without even the implied warranty of				//
//	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the				//
//	GNU Affero General Public License for more details.							//
//																				//
//	You should have received a copy of the GNU Affero General Public License	//
//	along with this program.  If not, see <https://www.gnu.org/licenses/>.		//
//////////////////////////////////////////////////////////////////////////////////
#include "UIOptionMenu.h"

#include "UIMiscShells.h"
#include "UISoftKey.h"

#include "../UI.h"
#include "../Window.h"
#include "../KeyAction.h"

#include "../Components/AreaButton.h"
#include "../Components/MapleButton.h"
#include "../Components/MapleComboBox.h"
#include "../Components/TwoSpriteButton.h"

#include "../../Audio/Audio.h"
#include "../../Configuration.h"
#include "../../Constants.h"
#include "../../Gameplay/Stage.h"
#include "../../Net/Packets/MiscOutPackets.h"
#include "../../Net/Packets/MessagingPackets.h"
#include "../../Util/Locale.h"
#include "../../Util/Misc.h"
#include "../../Util/PerfLog.h"
#include "../../Util/ResolutionTiers.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/UiWindowOpen.h"
#include "../../Util/UiTheme.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	UIOptionMenu::UIOptionMenu() : UIDragElement<PosOPTIONMENU>(), selected_tab(0)
	{
		nl::node OptionMenu = nl::nx::UI["StatusBar3.img"]["OptionMenu"];

		if (!UiAssetResolve::usable(OptionMenu))
		{
			nl::node GameOpt = UiAssetResolve::window("GameOpt");
			nl::node SysOpt = UiAssetResolve::window("SysOpt");
			nl::node fallback = UiAssetResolve::usable(GameOpt) ? GameOpt : SysOpt;

			if (!UiAssetResolve::usable(fallback) || !fallback["backgrnd"])
			{
				active = false;
				dimension = Point<int16_t>(0, 0);
				return;
			}

			sprites.emplace_back(fallback["backgrnd"]);
			dimension = Texture(fallback["backgrnd"]).get_dimensions();
			dragarea = Point<int16_t>(dimension.x(), 20);
			return;
		}

		nl::node backgrnd = OptionMenu["backgrnd"];

		sprites.emplace_back(backgrnd);
		sprites.emplace_back(OptionMenu["backgrnd2"]);

		nl::node graphic = OptionMenu["graphic"];

		tab_background[Buttons::TAB0] = graphic["layer:backgrnd"];
		tab_background[Buttons::TAB1] = OptionMenu["sound"]["layer:backgrnd"];
		tab_background[Buttons::TAB2] = OptionMenu["game"]["layer:backgrnd"];
		tab_background[Buttons::TAB3] = OptionMenu["invite"]["layer:backgrnd"];
		tab_background[Buttons::TAB4] = OptionMenu["screenshot"]["layer:backgrnd"];

		buttons[Buttons::CANCEL] = std::make_unique<MapleButton>(OptionMenu["button:Cancel"]);
		buttons[Buttons::OK] = std::make_unique<MapleButton>(OptionMenu["button:OK"]);
		buttons[Buttons::UIRESET] = std::make_unique<MapleButton>(OptionMenu["button:UIReset"]);

		nl::node tab = OptionMenu["tab"];
		nl::node tab_disabled = tab["disabled"];
		nl::node tab_enabled = tab["enabled"];

		for (size_t i = Buttons::TAB0; i < Buttons::CANCEL; i++)
			buttons[i] = std::make_unique<TwoSpriteButton>(tab_disabled[i], tab_enabled[i]);

		// sButtonUOL 末位是 MapleComboBox::Type 的数字后缀（如 ".../ComboBox1"）。
		// get_string() 在节点缺失 / 非 string 类型时返回空串（nlnx/node.cpp:199-217）；
		// 空串 .back() 是 UB，std::stoi("") / 非数字字符会抛 invalid_argument，构造期崩。
		// 空串或末位非数字 → 回退 DEFAULT（同 UIGender.cpp:56 口径），合法数字路径逐字等价。
		MapleComboBox::Type type = MapleComboBox::Type::DEFAULT;
		std::string sButtonUOL = graphic["combo:resolution"]["sButtonUOL"].get_string();

		if (!sButtonUOL.empty())
		{
			char ctype = sButtonUOL.back();

			if (ctype >= '0' && ctype <= '9')
				type = static_cast<MapleComboBox::Type>(std::stoi(std::string(1, ctype)));
		}

		// 2026-12-17：档位单一真源改为 ResolutionTiers（与 SysOpt「窗口大小」下拉
		// 同一张 13 档表），避免这里残留一份 6 项旧列表造成两套口径。
		std::vector<std::string> resolutions;
		resolutions.reserve(ResolutionTiers::TIER_COUNT);
		for (int i = 0; i < ResolutionTiers::TIER_COUNT; i++)
			resolutions.emplace_back(ResolutionTiers::LABELS[i]);

		int16_t screen_width = Constants::Constants::get().get_viewwidth();
		int16_t screen_height = Constants::Constants::get().get_viewheight();
		uint16_t default_option = static_cast<uint16_t>(
			ResolutionTiers::tier_from_dims(screen_width, screen_height));

		int64_t combobox_width = graphic["combo:resolution"]["boxWidth"].get_integer();
		Point<int16_t> lt = Point<int16_t>(graphic["combo:resolution"]["lt"]);

		buttons[Buttons::SELECT_RES] = std::make_unique<MapleComboBox>(type, resolutions, default_option, position, lt, combobox_width);

		Point<int16_t> bg_dimensions = Texture(backgrnd).get_dimensions();

		dimension = bg_dimensions;
		dragarea = Point<int16_t>(bg_dimensions.x(), 20);

		change_tab(Buttons::TAB2);
	}

	void UIOptionMenu::draw(float inter) const
	{
		UIElement::draw_sprites(inter);

		if (tab_background[selected_tab].is_valid())
			tab_background[selected_tab].draw(position);

		UIElement::draw_buttons(inter);
	}

	Button::State UIOptionMenu::button_pressed(uint16_t buttonid)
	{
		switch (buttonid)
		{
		case Buttons::TAB0:
		case Buttons::TAB1:
		case Buttons::TAB2:
		case Buttons::TAB3:
		case Buttons::TAB4:
			change_tab(buttonid);
			return Button::State::IDENTITY;
		case Buttons::CANCEL:
			deactivate();
			return Button::State::NORMAL;
		case Buttons::OK:
			switch (selected_tab)
			{
			case Buttons::TAB0:
			{
				auto it = buttons.find(Buttons::SELECT_RES);
				if (it == buttons.end() || !it->second)
					break;

				uint16_t selected_value = it->second->get_selected();

				// 2026-12-17：档位尺寸取 ResolutionTiers 单一真源（原为本地 switch）。
				// 老壳保持原有「确定即实时切视口」行为；同时把档位写进 game_* 三键，
				// 与 SysOpt / 进图 apply_game_viewsize 口径一致。window.width/height
				// 仍是登录基准，不在此处改（与 SysOpt 落地口径相同）。
				if (ResolutionTiers::valid(static_cast<int>(selected_value)))
				{
					int16_t width = Constants::Constants::get().get_viewwidth();
					int16_t height = Constants::Constants::get().get_viewheight();
					ResolutionTiers::dims_from_tier(static_cast<int>(selected_value), width, height);

					Setting<GameTier>::get().save(static_cast<uint8_t>(selected_value));
					Setting<GameWidth>::get().save(static_cast<uint16_t>(width));
					Setting<GameHeight>::get().save(static_cast<uint16_t>(height));

					Constants::Constants::get().set_viewwidth(width);
					Constants::Constants::get().set_viewheight(height);
				}
			}
			break;
			case Buttons::TAB1:
			case Buttons::TAB2:
			case Buttons::TAB3:
			case Buttons::TAB4:
			default:
				break;
			}

			deactivate();
			return Button::State::NORMAL;
		case Buttons::UIRESET:
		{
			// 打开 AP/SP SoftKey 壳（UIReset）
			open_window_gated<UIReset>("Reset", "Reset");
			return Button::State::NORMAL;
		}
		case Buttons::SELECT_RES:
			if (auto it = buttons.find(Buttons::SELECT_RES); it != buttons.end() && it->second)
				it->second->toggle_pressed();
			return Button::State::NORMAL;
		default:
			return Button::State::DISABLED;
		}
	}

	Cursor::State UIOptionMenu::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		Cursor::State dstate = UIDragElement::send_cursor(clicked, cursorpos);

		if (dragged)
			return dstate;

		auto& button = buttons[Buttons::SELECT_RES];

		if (button && button->is_pressed())
		{
			if (button->in_combobox(cursorpos))
			{
				if (Cursor::State new_state = button->send_cursor(clicked, cursorpos))
					return new_state;
			}
			else
			{
				remove_cursor();
			}
		}

		return UIElement::send_cursor(clicked, cursorpos);
	}

	void UIOptionMenu::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed)
		{
			if (escape)
				deactivate();
			else if (keycode == KeyAction::Id::RETURN)
				button_pressed(Buttons::OK);
			else if (keycode == 'S' || keycode == 's' || keycode == 'T' || keycode == 't'
				|| keycode == 'O' || keycode == 'o')
			{
				
			}
		}
	}

	UIElement::Type UIOptionMenu::get_type() const
	{
		return TYPE;
	}

	void UIOptionMenu::change_tab(uint16_t tabid)
	{
		auto it_old = buttons.find(selected_tab);
		auto it_new = buttons.find(tabid);

		if (it_old != buttons.end() && it_old->second)
			it_old->second->set_state(Button::State::NORMAL);
		if (it_new != buttons.end() && it_new->second)
			it_new->second->set_state(Button::State::PRESSED);

		selected_tab = tabid;

		auto it_res = buttons.find(Buttons::SELECT_RES);

		if (it_res == buttons.end() || !it_res->second)
			return;

		switch (tabid)
		{
		case Buttons::TAB0:
			it_res->second->set_active(true);
			break;
		case Buttons::TAB1:
		case Buttons::TAB2:
		case Buttons::TAB3:
		case Buttons::TAB4:
			it_res->second->set_active(false);
			break;
		default:
			break;
		}
	}

	////////////////////////////////////////////////////////////////////////////////
	// SettingsSlider —— Basic.img/Slider 拼出的横向设置滑条
	////////////////////////////////////////////////////////////////////////////////

	void SettingsSlider::init(int16_t x0, int16_t x1, int16_t y)
	{
		nl::node slider = nl::nx::UI["Basic.img"]["Slider"];

		track_left = Texture(slider["left"]);
		track_mid = Texture(slider["mid"]);
		track_right = Texture(slider["right"]);
		thumb = Texture(slider["thumbNormal"]);

		track_x0 = x0;
		track_x1 = x1;
		row_y = y;
	}

	void SettingsSlider::set_value(uint8_t v)
	{
		value = v > 100 ? 100 : v;
	}

	uint8_t SettingsSlider::get_value() const
	{
		return value;
	}

	int16_t SettingsSlider::thumb_x() const
	{
		// 滑钮左沿的可行程 = [track_x0, track_x1 - THUMB_W + 1]
		int16_t span = track_x1 - track_x0 + 1 - THUMB_W;

		if (span < 1)
			span = 1;

		return static_cast<int16_t>(track_x0 + (static_cast<int32_t>(value) * span) / 100);
	}

	void SettingsSlider::draw(Point<int16_t> parent) const
	{
		// Slider 三件的 origin 是 (0, -2)，绘制点比视觉顶边低 2；实测轨道视觉
		// 顶边在 row_y + 3，所以绘制 y = row_y + 1（见 _settings_map2.txt 行剖）。
		int16_t track_y = row_y + 1;

		Point<int16_t> lp(parent.x() + track_x0, parent.y() + track_y);

		track_left.draw(lp);
		lp.shift_x(track_left.width());

		int16_t mid_last = track_x1 - track_right.width() + 1;
		int16_t mid_w = track_mid.width();

		if (mid_w < 1)
			mid_w = 1;

		while (lp.x() - parent.x() < mid_last)
		{
			track_mid.draw(lp);
			lp.shift_x(mid_w);
		}

		track_right.draw(Point<int16_t>(parent.x() + mid_last, parent.y() + track_y));

		// thumbNormal 的 origin 是 (0, 0)，直接落在实测行上。
		thumb.draw(Point<int16_t>(parent.x() + thumb_x(), parent.y() + row_y));
	}

	Rectangle<int16_t> SettingsSlider::bounds(Point<int16_t> parent) const
	{
		Point<int16_t> lt(parent.x() + track_x0, parent.y() + row_y);
		Point<int16_t> rb(parent.x() + track_x1 + 1, parent.y() + row_y + thumb.height());

		return Rectangle<int16_t>(lt, rb);
	}

	bool SettingsSlider::apply_cursor(Point<int16_t> parent, Point<int16_t> cursor, bool pressed)
	{
		if (!pressed)
		{
			dragging = false;
			return false;
		}

		// 只有「按下时就在轨道里」或「已经在拖」才接管本次光标。
		if (!dragging && !bounds(parent).contains(cursor))
			return false;

		dragging = true;

		int16_t span = track_x1 - track_x0 + 1 - THUMB_W;

		if (span < 1)
			span = 1;

		// 光标对准滑钮中心，而不是让滑钮左上角跟着指针。
		int32_t local = cursor.x() - parent.x() - THUMB_W / 2 - track_x0;
		int32_t v = (local * 100) / span;

		if (v < 0)
			v = 0;
		else if (v > 100)
			v = 100;

		value = static_cast<uint8_t>(v);

		return true;
	}

	////////////////////////////////////////////////////////////////////////////////
	// UIGameOpt —— v83「游戏设置」
	//
	// 12 个同意/拒绝位落盘于 ui.gameopt.mask；消费方 = UIGameOpt::accepts(Option)。
	// 邀请/频道拦截已接（2026-11-06）：Party/Trade/Messenger/FamilyJoin/FamilySummon
	// 与 Whisper/Buddy/Alliance 聊天入站；未接项见 docs/features/gameopt-invite-mask/。
	////////////////////////////////////////////////////////////////////////////////

	UIGameOpt::UIGameOpt()
		: UIDragElement<PosGAMEOPT>(), mask(0xFFF), dirty(false)
	{
		nl::node GameOpt = UiAssetResolve::window("GameOpt");

		if (!UiAssetResolve::usable(GameOpt) || !GameOpt["backgrnd"])
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			UiAssetResolve::diag_once("uigameopt bg", "UIWindow.img/GameOpt/backgrnd missing");
			return;
		}

		backgrnd = Texture(GameOpt["backgrnd"]);
		dimension = backgrnd.get_dimensions();
		dragarea = Point<int16_t>(dimension.x(), 20);

		// 首次打开（未拖动过）按视口居中，避免固定默认坐标在大窗口下偏左上。
		center_if_position_unset(dimension);

		nl::node Basic = nl::nx::UI["Basic.img"];
		nl::node checkbox = Basic["CheckBox"];

		if (UiAssetResolve::usable(checkbox))
		{
			cb_off = Texture(checkbox[0]);
			cb_on = Texture(checkbox[1]);
		}
		else
		{
			UiAssetResolve::diag_once("uigameopt cb", "Basic.img/CheckBox missing");
		}

		mask = Setting<GameOptMask>::get().load();

		// 12 个 12x12 命中区：勾选态由 mask 现算，所以钮本身用不可见的 AreaButton，
		// 避免 TwoSpriteButton 的「悬浮=选中」语义把未勾的行画成已勾。
		for (uint16_t i = 0; i < OPTION_COUNT; i++)
			buttons[i] = std::make_unique<AreaButton>(
				Point<int16_t>(CHECK_X, static_cast<int16_t>(CHECK_TOP + i * CHECK_PITCH)),
				Point<int16_t>(12, 12));

		// try_maple_btn / MapleButton 吃的是**按钮根节点**（内部自己取 normal/pressed/
		// mouseOver/disabled）；传 ["normal"][0] 那片叶子会让四态全空、画不出任何东西，
		// 而且 usable() 仍为真，连 diag 都不会报——实测就是这么丢的 确定/取消。
		nl::node bt_ok = Basic["BtOK2"];
		nl::node bt_cancel = Basic["BtCancel2"];

		// try_maple_btn 会把 normal 态 origin 加回去：实测格位是**贴图左上角**，
		// 而 MapleButton 把 position 当锚点（draw = pos - origin）。
		if (!try_maple_btn(buttons, OPTIONOK, bt_ok, Point<int16_t>(OK_X, BTN_Y), "uigameopt ok"))
			UiAssetResolve::diag_once("uigameopt ok", "Basic.img/BtOK2 missing");

		if (!try_maple_btn(buttons, OPTIONCANCEL, bt_cancel, Point<int16_t>(CANCEL_X, BTN_Y), "uigameopt cancel"))
			UiAssetResolve::diag_once("uigameopt cancel", "Basic.img/BtCancel2 missing");
	}

	void UIGameOpt::draw(float inter) const
	{
		backgrnd.draw(position);

		for (uint16_t i = 0; i < OPTION_COUNT; i++)
		{
			const Texture& state = (mask & (1 << i)) ? cb_on : cb_off;

			if (!state.is_valid())
				continue;

			state.draw(Point<int16_t>(position.x() + CHECK_X,
				position.y() + CHECK_TOP + static_cast<int16_t>(i * CHECK_PITCH)));
		}

		UIElement::draw_buttons(inter);
	}

	void UIGameOpt::update()
	{
		UIElement::update();
	}

	Button::State UIGameOpt::button_pressed(uint16_t buttonid)
	{
		if (buttonid < OPTION_COUNT)
		{
			mask ^= static_cast<uint16_t>(1 << buttonid);
			dirty = true;

			// IDENTITY => 不改 Button 状态（AreaButton 本来就无态），勾选由 mask 决定。
			return Button::State::IDENTITY;
		}

		switch (buttonid)
		{
		case Buttons::OPTIONOK:
			commit();
			deactivate();
			return Button::State::NORMAL;
		case Buttons::OPTIONCANCEL:
			// 取消 = 丢弃未提交的勾选，回到打开时的存档值。
			mask = Setting<GameOptMask>::get().load();
			dirty = false;
			deactivate();
			return Button::State::NORMAL;
		default:
			return Button::State::DISABLED;
		}
	}

	void UIGameOpt::commit()
	{
		if (!dirty)
			return;

		Setting<GameOptMask>::get().save(mask);
		// Setting<> 只改内存项；落盘要显式 save()（见 Configuration.h 顶部约定）。
		Configuration::get().save();

		dirty = false;

		LOG(LOG_INFO, "UIGameOpt: accept mask saved = " << mask);
	}

	void UIGameOpt::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (!pressed)
			return;

		if (escape)
			deactivate();
	}

	Cursor::State UIGameOpt::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		return UIDragElement::send_cursor(clicked, cursorpos);
	}

	bool UIGameOpt::accepts(Option option)
	{
		if (option >= OPTION_COUNT)
			return true;

		uint16_t saved = Setting<GameOptMask>::get().load();

		return (saved & (1 << option)) != 0;
	}

	UIElement::Type UIGameOpt::get_type() const
	{
		return TYPE;
	}

	////////////////////////////////////////////////////////////////////////////////
	// UISysOpt —— v83「系统设置」
	//
	// 消费方现状（B7-4）：
	//   背景音乐 / 效果音响 两滑条 + 两个静音勾 —— 接 Audio（真生效）。
	//   画质 / 鼠标速度 / HP·MP 警报 / 画面效果 / 画面模式两勾 —— 见 PLAN-R28 §B4。
	//   两个下拉（截图保存位置 / 怪物情报）：收起态画当前项，点盒体在正下方展开
	//   条目列表，点条目即改序号（原生即「只有选择框列表选择」，不是点击循环切换）。
	////////////////////////////////////////////////////////////////////////////////

	namespace
	{
		// 两个下拉的条目文案键前缀 + 序号 = 原生注册表里存的那个值。
		//
		// 条目顺序取自原生汉化表 ijl15.dll（BeiDou-ClientV17.7）：
		//   @0x293ec 起四条以 \0 紧邻分隔 —— 不显示 / 只显示名字 / 只显示HP / 名字和HP都显示；
		//   @0x2177c 起两条紧邻 —— MapleStory文件夹 / 桌面。
		// 交叉验证：原生截帧「系统设置.png」当前显示「名字和HP都显示」且注册表
		// soMobInfo=3、「MapleStory文件夹」且 soScreenShot=0 ⇒ 序号自 0 起、顺序一致。
		constexpr const char* MOB_INFO_KEY = "sysopt.combo.mobinfo.";
		constexpr const char* SCREENSHOT_PATH_KEY = "sysopt.combo.screenshot.";

		std::string combo_item(const char* prefix, uint8_t ordinal)
		{
			return Locale::text(std::string(prefix) + std::to_string(ordinal));
		}

		// 展开的是哪一个下拉（0 = 都收起）。放在文件作用域而不是类里：
		// UIOptionMenu.h 被 4 个 TU 包含，给它加数据成员要走全量 Rebuild。
		// 窗体每次打开都由 UI::emplace 重建（UIMiscShells.cpp），构造函数里复位。
		uint16_t sysopt_open = 0;
		// 语言 / 主题下拉的展开态（0=收起），与 sysopt_open 互斥。
		uint16_t lang_open = 0;
		uint16_t theme_open = 0;

		// 多分辨率：全部放文件作用域，不给 UIOptionMenu.h 加数据成员
		// （该类头被多个 TU 包含，加成员会踩增量构建旧 obj 坑、需整工程 Rebuild）。
		uint8_t sysopt_res_tier = 2;	// 新表 tier2 = 1280x720（HD）；构造期 load_values() 会按配置重设
		bool sysopt_res_open = false;
		// 插件 rs.cpp L2011-2025：OK 时立即落盘，窗口销毁后再切分辨率，
		// 避免模态窗内 UIStatusBar 重建竞态。这里延迟到「下一帧 update」应用。
		bool sysopt_pending_apply = false;
		int16_t sysopt_pending_w = 0;
		int16_t sysopt_pending_h = 0;
		// 普通「确定」（无分辨率变更）落盘后也要关窗；commit 只排队，本窗下一帧
		// update 见到此标记即销毁（与分辨率变更走同一「先关窗再切档」口径）。
		bool sysopt_committed = false;
		// HUD ThemePack 下拉序号：0=083(Classic083) / 1=192(StatusBar2_192)。
		// 095 为预留置灰项（无对应 ThemeId），不落盘、不切换。移除旧的 modern 语义。
		uint8_t sysopt_hud_theme = 0;
	}

	UISysOpt::UISysOpt()
		: UIDragElement<PosSYSOPT>(), bgm_stash(50), sfx_stash(50)
		, skill_effects(true), window_mode(false), alt_enter(false)
		, mob_info(0), screenshot_path(0)
	{
		nl::node SysOpt = UiAssetResolve::window("SysOpt");

		if (!UiAssetResolve::usable(SysOpt) || !SysOpt["backgrnd"])
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			UiAssetResolve::diag_once("uisysopt bg", "UIWindow.img/SysOpt/backgrnd missing");
			return;
		}

		backgrnd = Texture(SysOpt["backgrnd"]);
		dimension = backgrnd.get_dimensions();

		// SysOpt/backgrnd 实测 299×365，但确定/取消（BTN_Y=372）与语言切换
		// （LANG_Y=366）落在底板之外；若窗口命中区按底板高 365 收口，这两个
		// 命中区永远收不到光标事件 → 「确定/取消点击无效果」。把窗口高度撑到
		// 容纳底部按钮，使它们真正可点（底板之下是透明区，按钮照常绘制）。
		if (dimension.y() < BTN_Y + 26)
			dimension = Point<int16_t>(dimension.x(), BTN_Y + 26);

		dragarea = Point<int16_t>(dimension.x(), 20);

		// 首次打开（未拖动过）按视口居中，避免固定默认坐标在大窗口下偏左上。
		center_if_position_unset(dimension);

		nl::node Basic = nl::nx::UI["Basic.img"];
		nl::node checkbox = Basic["CheckBox"];

		if (UiAssetResolve::usable(checkbox))
		{
			cb_off = Texture(checkbox[0]);
			cb_on = Texture(checkbox[1]);
		}
		else
		{
			UiAssetResolve::diag_once("uisysopt cb", "Basic.img/CheckBox missing");
		}

		for (uint8_t i = 0; i < SL_COUNT; i++)
			sliders[i].init(TRACK_X0, TRACK_X1, SLIDER_ROW[i]);

		// 5 个勾选命中区（12x12），位置同 CHECK_BOX 表。
		for (uint8_t i = 0; i < 5; i++)
		{
			static constexpr uint16_t ids[] = { MUTE_BGM, MUTE_SFX, SKILL_EFFECTS, WINDOW_MODE, ALT_ENTER };

			buttons[ids[i]] = std::make_unique<AreaButton>(
				Point<int16_t>(CHECK_BOX[i][0], CHECK_BOX[i][1]), Point<int16_t>(12, 12));
		}

		// 两个下拉：盒体整块 83x17（5 + 60 + 18）作为「展开/收起」的命中区。
		buttons[SCREENSHOT_PATH] = std::make_unique<AreaButton>(
			Point<int16_t>(COMBO_X, COMBO_Y_PATH),
			Point<int16_t>(COMBO_TOTAL_W, COMBO_H));
		buttons[MOB_INFO] = std::make_unique<AreaButton>(
			Point<int16_t>(COMBO_X, COMBO_Y_MOB),
			Point<int16_t>(COMBO_TOTAL_W, COMBO_H));

		// 展开后的条目命中区，行顶 = 盒体下沿 + 行高*i；收起时整排置灰不激活。
		sysopt_open = 0;
		lang_open = 0;
		theme_open = 0;
		sysopt_committed = false;

		for (uint8_t i = 0; i < SCREENSHOT_PATH_COUNT; i++)
			buttons[PATH_OPT0 + i] = std::make_unique<AreaButton>(
				Point<int16_t>(COMBO_X, COMBO_Y_PATH - COMBO_H * (i + 1)),
				Point<int16_t>(COMBO_TOTAL_W, COMBO_H));

		for (uint8_t i = 0; i < MOB_INFO_COUNT; i++)
			buttons[MOB_OPT0 + i] = std::make_unique<AreaButton>(
				Point<int16_t>(COMBO_X, COMBO_Y_MOB - COMBO_H * (i + 1)),
				Point<int16_t>(COMBO_TOTAL_W, COMBO_H));

		// 多分辨率：第三个下拉盒体 (76,343,200,18) + 13 个向上展开的条目（本端盒体顶边取 343，对齐新底图）。
		sysopt_res_open = false;
		buttons[RESOLUTION] = std::make_unique<AreaButton>(
			Point<int16_t>(RES_COMBO_X, RES_COMBO_Y),
			Point<int16_t>(RES_COMBO_W, RES_COMBO_H));

		for (uint8_t i = 0; i < RES_COUNT; i++)
			buttons[RES_OPT0 + i] = std::make_unique<AreaButton>(
				Point<int16_t>(RES_COMBO_X, RES_LIST_Y + RES_COMBO_H * i),
				Point<int16_t>(RES_COMBO_W, RES_COMBO_H));

		set_combo_rows(false, false);

		// 语言下拉盒体：点击展开 CN/EN 两条（向上展开，避免超出窗口命中区）。
		buttons[LANGUAGE] = std::make_unique<AreaButton>(
			Point<int16_t>(LANG_X, LANG_Y), Point<int16_t>(LANG_W + 18, COMBO_H));
		for (uint8_t i = 0; i < LANG_COUNT; i++)
			buttons[LANG_OPT0 + i] = std::make_unique<AreaButton>(
				Point<int16_t>(LANG_X, LANG_Y - COMBO_H * (LANG_COUNT - i)),
				Point<int16_t>(LANG_W + 18, COMBO_H));

		// 2026-12-08: 移除主题切换下拉（只保留083单主题，主题锁死见UiTheme::resolve）。

		// 展开条目默认置灰不激活，点盒体展开时才由 set_meta_rows 打开。
		set_meta_rows(false, false);

		// 同 UIGameOpt：传按钮根节点，不是 ["normal"][0] 叶子。
		nl::node bt_ok = Basic["BtOK2"];
		nl::node bt_cancel = Basic["BtCancel2"];

		if (!try_maple_btn(buttons, OK, bt_ok, Point<int16_t>(OK_X, BTN_Y), "uisysopt ok"))
			UiAssetResolve::diag_once("uisysopt ok", "Basic.img/BtOK2 missing");

		if (!try_maple_btn(buttons, CANCEL, bt_cancel, Point<int16_t>(CANCEL_X, BTN_Y), "uisysopt cancel"))
			UiAssetResolve::diag_once("uisysopt cancel", "Basic.img/BtCancel2 missing");

		load_values();
	}

	void UISysOpt::load_values()
	{
		sliders[SL_QUALITY].set_value(Setting<SysOptQuality>::get().load());
		sliders[SL_BGM].set_value(Setting<BGMVolume>::get().load());
		sliders[SL_SFX].set_value(Setting<SFXVolume>::get().load());
		sliders[SL_MOUSE].set_value(Setting<SysOptMouseSpeed>::get().load());
		sliders[SL_HP].set_value(Setting<SysOptHpWarn>::get().load());
		sliders[SL_MP].set_value(Setting<SysOptMpWarn>::get().load());

		// 静音 = 该路音量为 0；取消静音时恢复到静音前的值。
		mute_state(bgm_stash, sliders[SL_BGM]);
		mute_state(sfx_stash, sliders[SL_SFX]);

		skill_effects = Setting<SysOptSkillEffects>::get().load();
		window_mode = Setting<SysOptWindowMode>::get().load();
		alt_enter = Setting<SysOptAltEnter>::get().load();
		mob_info = Setting<SysOptMobInfo>::get().load();
		screenshot_path = Setting<SysOptScreenshotPath>::get().load();
		// 当前语言序号：ui.language 是 zh-CN（默认）/ en-US。
		language = (Configuration::get().get_ui_language() == "en-US") ? 1 : 0;

		// 设置界面只暴露 083 / 192 两档（095 预留置灰、Modern 已移除）。
		// resolve() 可能落到 ModernStatusBar3：映射回 083，避免下拉无对应高亮。
		const UiTheme::ThemeId cur_theme = UiTheme::resolve();
		sysopt_hud_theme = (cur_theme == UiTheme::ThemeId::StatusBar2_192) ? 1 : 0;

		// 多分辨率：显示真实当前档，不能恒显示 0 档（rs.cpp L1988-1996 的坑）。
		// game_tier=255 表示旧配置未显式选档，按 window.game_width/height 反查。
		const uint8_t tier = Setting<GameTier>::get().load();
		const int16_t game_w = static_cast<int16_t>(Setting<GameWidth>::get().load());
		const int16_t game_h = static_cast<int16_t>(Setting<GameHeight>::get().load());
		const int shown = ResolutionTiers::valid(tier)
			? static_cast<int>(tier)
			: ResolutionTiers::tier_from_dims(game_w, game_h);

		sysopt_res_tier = static_cast<uint8_t>(shown);
		sysopt_res_open = false;
		sysopt_pending_apply = false;
		ResolutionTiers::clear_deferred_viewsize();
	}

	void UISysOpt::mute_state(uint8_t& stash, SettingsSlider& slider)
	{
		if (slider.get_value() == 0)
		{
			if (stash == 0)
				stash = 50;
		}
		else
		{
			stash = slider.get_value();
		}
	}

	// 下拉文字垂直定位（定义见本文件 combo_text_y；先声明供 draw 使用）。
	static int16_t combo_text_y(const Text& text, int16_t row_top, int16_t row_h);

	void UISysOpt::draw(float inter) const
	{
		backgrnd.draw(position);

		for (uint8_t i = 0; i < SL_COUNT; i++)
		{
			sliders[i].draw(position);
			// 「小 / 大」端点字已烘焙在 SysOpt/backgrnd 轨道两端；2026-11-22 去掉本端
			// 自绘的重复版本（曾导致「小」出现两次、「大」底部被遮挡后重影）。
		}

		// 勾选态与 CHECK_BOX 表同序：背景音乐静音 / 效果音响静音 / 画面效果 /
		// 画面模式（窗口化）/ 画面模式（ALT+回车可切换）。
		bool checked[5] = {
			sliders[SL_BGM].get_value() == 0,
			sliders[SL_SFX].get_value() == 0,
			skill_effects,
			window_mode,
			alt_enter
		};

		for (uint8_t i = 0; i < 5; i++)
		{
			const Texture& state = checked[i] ? cb_on : cb_off;

			if (!state.is_valid())
				continue;

			state.draw(Point<int16_t>(position.x() + CHECK_BOX[i][0], position.y() + CHECK_BOX[i][1]));
		}

		draw_combo(COMBO_Y_PATH, combo_item(SCREENSHOT_PATH_KEY, screenshot_path));
		draw_combo(COMBO_Y_MOB, combo_item(MOB_INFO_KEY, mob_info));
		draw_resolution_combo();

		// 语言标签 + 下拉盒体（CN / EN）。
		// 2026-12-14：整行左移，标签贴左列（与上方粉底行名同 x≈8），盒体左沿与
		// 上方三个下拉（COMBO_X=68 / RES_COMBO_X=76）对齐；旧 LANG_X=170 使 CN
		// 盒体 x=170..248 压在「确定」钮（OK_X=194）上，且整行偏右不成列。
		// 标签垂直也走 y_for_ink_top（原 +2 基线会偏下），与 CN 文字同排居中。
		Text lang_label(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK,
			Locale::text("sysopt.label.language"));
		lang_label.draw(position + Point<int16_t>(LANG_LABEL_X,
			combo_text_y(lang_label, LANG_Y, COMBO_H)));
		draw_meta_combo(LANG_X, LANG_Y, LANG_W,
			Locale::text(std::string(LANGUAGE_KEY) + std::to_string(language)));

		// 2026-12-08: 主题标签/下拉已移除（只保留083单主题）。

		UIElement::draw_buttons(inter);

		// 展开的列表压在窗体（含底部确定/取消钮）之上，故排在 draw_buttons 之后。
		if (sysopt_res_open)
			draw_resolution_list();
		else if (sysopt_open == MOB_INFO)
			draw_combo_list(COMBO_Y_MOB, MOB_INFO_COUNT, MOB_INFO_KEY, mob_info);
		else if (sysopt_open == SCREENSHOT_PATH)
			draw_combo_list(COMBO_Y_PATH, SCREENSHOT_PATH_COUNT, SCREENSHOT_PATH_KEY, screenshot_path);
		else if (lang_open)
			draw_meta_list(LANG_X, LANG_Y, LANG_W, LANGUAGE_KEY, LANG_COUNT, language, 0xFF);
		// 2026-12-08: 主题列表绘制已移除。
	}

	// 下拉项文字裁剪到 maxw 像素内，超出加省略号（避免「MapleStory文件夹」等长项溢出盒体）。
	static std::string fit_combo_text(const std::string& s, Text::Font font, int16_t maxw)
	{
		Text full(font, Text::Alignment::LEFT, Color::Name::BLACK, s, 0, false);
		if (full.width() <= maxw)
			return s;
		std::string out = s;
		while (out.size() > 0)
		{
			out.pop_back();
			Text meas(font, Text::Alignment::LEFT, Color::Name::BLACK, out + "…", 0, false);
			if (meas.width() <= maxw)
				return out + "…";
		}
		return "…";
	}

	// 下拉文字的统一定位口径（2026-12-14 四下拉通病修复）：
	// Text::draw 的 y 是「基线」，墨迹顶 = y + ink_offset()（Text.h:152-170，
	// GraphicsGL.cpp:1982 char_y = y + ay - bt），所以旧代码写死的 +2/+3 会把
	// 整行字压到盒体/行带下沿甚至溢出到下一行（截图 20:07/20:08 实测墨迹
	// 落在行底）。改为：先按本串字形实测墨迹高 ink_h = height()-ink_offset()，
	// 再把墨迹带垂直居中于 row_top..row_top+row_h，最后 y_for_ink_top 反解绘制点。
	// 字体/字号变化（宋体↔思源、A11↔A12）自动跟随，不再手抄像素常数。
	static int16_t combo_text_y(const Text& text, int16_t row_top, int16_t row_h)
	{
		const int16_t ink_h = static_cast<int16_t>(text.height() - text.ink_offset());
		return text.y_for_ink_top(static_cast<int16_t>(row_top + (row_h - ink_h) / 2));
	}

	void UISysOpt::draw_combo(int16_t y, const std::string& option) const
	{
		nl::node src = nl::nx::UI["Basic.img"]["ComboBox"]["normal"][0];

		if (!UiAssetResolve::usable(src))
			return;

		Texture left(src);
		Texture mid(nl::nx::UI["Basic.img"]["ComboBox"]["normal"][1]);
		Texture arrow(nl::nx::UI["Basic.img"]["ComboBox"]["normal"][2]);

		Point<int16_t> lp(position.x() + COMBO_X, position.y() + y);

		left.draw(lp);
		lp.shift_x(left.width());

		int16_t mid_w = mid.width();

		if (mid_w < 1)
			mid_w = 1;

		int16_t drawn = 0;

		while (drawn < COMBO_W)
		{
			mid.draw(lp);
			lp.shift_x(mid_w);
			drawn += mid_w;
		}

		arrow.draw(lp);

		// 当前项文字限制在盒体内部（左内边距 6px，右预留箭头）；fit_combo_text
		// 先把超长项裁剪加省略号，避免「MapleStory文件夹」溢出盒体或折行飘到中部。
		// 垂直：整条 Text 按墨迹带居中于 17px 白色盒体，笔迹顶不再压盒底。
		const std::string label = fit_combo_text(option, Text::Font::A12M, COMBO_W - 24);
		Text current(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::BLACK,
			label, COMBO_W - 24, false);
		current.draw(Point<int16_t>(position.x() + COMBO_X + 6,
			position.y() + combo_text_y(current, y, COMBO_H)));
	}

	void UISysOpt::draw_combo_list(int16_t y, uint8_t count, const char* key_prefix, uint8_t selected) const
	{
		const Point<int16_t> lt(position.x() + COMBO_X, position.y() + y - COMBO_H * count);

		// 三层：外框 / 内底 / 当前序号那一行的高亮。配色沿用引擎自带 MapleComboBox
		// 的那一套（DUSTYGRAY + GALLERY + GRAYOLIVE）—— 原生展开态没有截帧依据，
		// 不自造观感；行高取盒体贴图的 17，与收起态同一把尺。
		ColorBox frame(COMBO_TOTAL_W, COMBO_H * count + 2, Color::Name::DUSTYGRAY, 1.0f);
		ColorBox inner(COMBO_TOTAL_W - 2, COMBO_H * count, Color::Name::GALLERY, 1.0f);

		frame.draw(lt);
		inner.draw(lt + Point<int16_t>(1, 1));

		if (selected < count)
		{
			ColorBox current(COMBO_TOTAL_W - 2, COMBO_H - 2, Color::Name::GRAYOLIVE, 1.0f);

			current.draw(lt + Point<int16_t>(1, 1 + COMBO_H * selected));
		}

		for (uint8_t i = 0; i < count; i++)
		{
			Text row(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK,
				fit_combo_text(combo_item(key_prefix, i), Text::Font::A11M, COMBO_TOTAL_W - 24));
			// 行带顶 = lt.y + i*COMBO_H；高亮块画在 lt+(1, 1+i*COMBO_H)、高 15px。
			// 文字墨迹带按同一行带居中，保证高亮行 ↔ 当前项文字严丝合缝对齐。
			row.draw(Point<int16_t>(lt.x() + 6,
				combo_text_y(row, static_cast<int16_t>(lt.y() + COMBO_H * i), COMBO_H)));
		}
	}

	// 通用下拉盒体：Basic.img/ComboBox 三段贴图铺出 (w+18)x17，当前项文字用 A11M 防溢出。
	void UISysOpt::draw_meta_combo(int16_t x, int16_t y, int16_t w, const std::string& current) const
	{
		nl::node src = nl::nx::UI["Basic.img"]["ComboBox"]["normal"][0];
		if (!UiAssetResolve::usable(src))
			return;

		Texture left(src);
		Texture mid(nl::nx::UI["Basic.img"]["ComboBox"]["normal"][1]);
		Texture arrow(nl::nx::UI["Basic.img"]["ComboBox"]["normal"][2]);

		Point<int16_t> lp(position.x() + x, position.y() + y);
		left.draw(lp);
		lp.shift_x(left.width());
		int16_t mid_w = mid.width() < 1 ? 1 : mid.width();
		int16_t drawn = 0;
		while (drawn < w)
		{
			mid.draw(lp);
			lp.shift_x(mid_w);
			drawn += mid_w;
		}
		arrow.draw(lp);

		// A11M（较小字号）+ 省略号裁剪，保证 CN/EN、083/192/095 不溢出盒体。
		// 与 draw_combo 同口径：墨迹带垂直居中于 COMBO_H 白色盒体。
		const std::string label = fit_combo_text(current, Text::Font::A11M, w - 23);
		Text text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK,
			label, w - 23, false);
		text.draw(Point<int16_t>(position.x() + x + 5,
			position.y() + combo_text_y(text, y, COMBO_H)));
	}

	// 通用下拉列表：向上展开（count 行，行顶 = y - count*COMBO_H），高亮当前行，
	// disabled 序号画灰且不可选。文字基线 +2 与收起态一致，避免「选中不对齐」。
	void UISysOpt::draw_meta_list(int16_t x, int16_t y, int16_t w, const char* key_prefix,
		uint8_t count, uint8_t selected, uint8_t disabled) const
	{
		const int16_t total_w = w + 18;
		const Point<int16_t> lt(position.x() + x, position.y() + y - COMBO_H * count);

		ColorBox frame(total_w, COMBO_H * count + 2, Color::Name::DUSTYGRAY, 1.0f);
		ColorBox inner(total_w - 2, COMBO_H * count, Color::Name::GALLERY, 1.0f);
		frame.draw(lt);
		inner.draw(lt + Point<int16_t>(1, 1));

		if (selected < count)
		{
			ColorBox current(total_w - 2, COMBO_H - 2, Color::Name::GRAYOLIVE, 1.0f);
			current.draw(lt + Point<int16_t>(1, 1 + COMBO_H * selected));
		}

		for (uint8_t i = 0; i < count; i++)
		{
			const std::string label = Locale::text(std::string(key_prefix) + std::to_string(i));
			const Color::Name color = (i == disabled) ? Color::Name::GRAY : Color::Name::BLACK;
			Text row(Text::Font::A11M, Text::Alignment::LEFT, color,
				fit_combo_text(label, Text::Font::A11M, total_w - 23));
			row.draw(Point<int16_t>(lt.x() + 5,
				combo_text_y(row, static_cast<int16_t>(lt.y() + COMBO_H * i), COMBO_H)));
		}
	}

	// 展开条目命中区开关（语言 / 主题互斥，收起时整排置灰）。
	void UISysOpt::set_meta_rows(bool show_lang, bool show_theme)
	{
		for (uint8_t i = 0; i < LANG_COUNT; i++)
		{
			if (const auto& row = buttons.find(LANG_OPT0 + i); row != buttons.end())
			{
				row->second->set_active(show_lang);
				row->second->set_state(Button::State::NORMAL);
			}
		}
		for (uint8_t i = 0; i < THEME_COUNT; i++)
		{
			if (const auto& row = buttons.find(THEME_OPT0 + i); row != buttons.end())
			{
				// 095(序号2)永远置灰不可点。
				row->second->set_active(show_theme && i != 2);
				row->second->set_state(Button::State::NORMAL);
			}
		}
	}

	// 多分辨率下拉：复用 Basic.img/ComboBox 三段贴图铺出 166x18 的盒体，
	// 坐标 (76,343) 对齐插件 rs.cpp L1973 同款三段贴图；本端盒体顶边取 343 贴合新底图（窗口大小行）。
	void UISysOpt::draw_resolution_combo() const
	{
		nl::node src = nl::nx::UI["Basic.img"]["ComboBox"]["normal"][0];

		if (!UiAssetResolve::usable(src))
			return;

		Texture left(src);
		Texture mid(nl::nx::UI["Basic.img"]["ComboBox"]["normal"][1]);
		Texture arrow(nl::nx::UI["Basic.img"]["ComboBox"]["normal"][2]);

		if (!mid.is_valid() || !arrow.is_valid())
			return;

		Point<int16_t> lp(position.x() + RES_COMBO_X, position.y() + RES_COMBO_Y);

		left.draw(lp);
		lp.shift_x(left.width());

		int16_t mid_w = mid.width();

		if (mid_w < 1)
			mid_w = 1;

		const int16_t fill_w = RES_COMBO_W - left.width() - arrow.width();
		int16_t drawn = 0;

		while (drawn < fill_w)
		{
			mid.draw(lp);
			lp.shift_x(mid_w);
			drawn += mid_w;
		}

		arrow.draw(lp);

		const std::string label = Locale::text(
			std::string("sysopt.combo.resolution.") + std::to_string(sysopt_res_tier));
		Text current(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::BLACK,
			label, RES_COMBO_W - 23, false);
		current.draw(position + Point<int16_t>(RES_COMBO_X + 6,
			combo_text_y(current, RES_COMBO_Y, RES_COMBO_H)));
	}

		// 13 条档位向上展开（y=109..343），完整落在 299x396 底板内，不会盖住底部按钮。
	void UISysOpt::draw_resolution_list() const
	{
		const Point<int16_t> lt(position.x() + RES_COMBO_X, position.y() + RES_LIST_Y);
		const int16_t list_h = RES_COUNT * RES_COMBO_H;

		ColorBox frame(RES_COMBO_W, list_h + 2, Color::Name::DUSTYGRAY, 1.0f);
		ColorBox inner(RES_COMBO_W - 2, list_h, Color::Name::GALLERY, 1.0f);

		frame.draw(lt);
		inner.draw(lt + Point<int16_t>(1, 1));

		if (sysopt_res_tier < RES_COUNT)
		{
			ColorBox current(RES_COMBO_W - 2, RES_COMBO_H - 2, Color::Name::GRAYOLIVE, 1.0f);

			current.draw(lt + Point<int16_t>(1,
				static_cast<int16_t>(1 + RES_COMBO_H * sysopt_res_tier)));
		}

		for (uint8_t i = 0; i < RES_COUNT; i++)
		{
			Text row(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::BLACK,
				fit_combo_text(Locale::text(std::string("sysopt.combo.resolution.") + std::to_string(i)),
					Text::Font::A12M, RES_COMBO_W - 24));
			row.draw(Point<int16_t>(lt.x() + 6,
				combo_text_y(row, static_cast<int16_t>(lt.y() + RES_COMBO_H * i), RES_COMBO_H)));
		}
	}

	void UISysOpt::set_res_rows(bool show)
	{
		for (uint8_t i = 0; i < RES_COUNT; i++)
		{
			if (const auto& row = buttons.find(RES_OPT0 + i); row != buttons.end())
			{
				row->second->set_active(show);
				row->second->set_state(Button::State::NORMAL);
			}
		}
	}

	void UISysOpt::apply_hud_theme_pref(uint8_t ordinal)
	{
		// 设置界面两档：0=083(Classic083) / 1=192(StatusBar2_192)。095 预留不进此路径。
		const UiTheme::ThemeId want = (ordinal == 1)
			? UiTheme::ThemeId::StatusBar2_192
			: UiTheme::ThemeId::Classic083;
		const UiTheme::ThemeId applied = UiTheme::set_theme(want, true);
		Configuration::get().save();
		UI::get().apply_hud_theme();
		sysopt_hud_theme = (applied == UiTheme::ThemeId::StatusBar2_192) ? 1 : 0;
		LOG(LOG_INFO, "UISysOpt: HUD theme -> " << UiTheme::to_config(applied));
	}

	void UISysOpt::apply_language(uint8_t ordinal)
	{
		const std::string lang_tag = (ordinal == 0) ? "zh-CN" : "en-US";

		// 与当前语言相同则跳过（避免重复落盘 / reload / 发包）。
		if (lang_tag == Configuration::get().get_ui_language())
			return;

		// 服务器语言码：zh-CN=3 / en-US=2（见服务端 CharsetConstants.LANGUAGE_CN/US）。
		const int server_code = (ordinal == 0) ? 3 : 2;

		// 1) 写客户端 ui.language 并落盘；2) 重读 locale ini 并 ++generation，
		//    已开着的窗靠 LocaleBindings 每帧随代次刷新；3) 发 !changel 让服务器
		//    侧按本账号语言解析消息 + 封包 GBK 编码随之切换。
		Configuration::get().set_ui_language(lang_tag);
		Configuration::get().save();
		Locale::get().reload();
		GeneralChatPacket("!changel " + std::to_string(server_code), true).dispatch();

		LOG(LOG_INFO, "UISysOpt: language switched to " << lang_tag);
	}

	void UISysOpt::set_combo_rows(bool show_mob, bool show_path)
	{
		for (uint8_t i = 0; i < MOB_INFO_COUNT; i++)
		{
			if (const auto& row = buttons.find(MOB_OPT0 + i); row != buttons.end())
			{
				row->second->set_active(show_mob);
				// 收起时复位，否则 MOUSEOVER 残留会让下次展开的第一下点击落空。
				row->second->set_state(Button::State::NORMAL);
			}
		}

		for (uint8_t i = 0; i < SCREENSHOT_PATH_COUNT; i++)
		{
			if (const auto& row = buttons.find(PATH_OPT0 + i); row != buttons.end())
			{
				row->second->set_active(show_path);
				row->second->set_state(Button::State::NORMAL);
			}
		}
	}

	void UISysOpt::update()
	{
		// 插件口径：先销毁/关闭模态，下一帧再切视口（见 ResolutionTiers::queue_viewsize）。
		// 禁止在本窗仍 active 时 apply_viewsize —— 否则下一帧 StatusBar recreate
		// 与 SysOpt 残留态叠在一起，真机表现为切档后卡死再 0xC0000374。
		if (sysopt_pending_apply)
		{
			sysopt_pending_apply = false;
			ResolutionTiers::queue_viewsize(sysopt_pending_w, sysopt_pending_h);
			LOG(LOG_INFO, "[MR] queued game viewport " << sysopt_pending_w
				<< "x" << sysopt_pending_h << " tier=" << unsigned(sysopt_res_tier));
			deactivate();
		}
		else if (sysopt_committed)
		{
			// 普通「确定」：落盘后关窗（不切分辨率）。
			sysopt_committed = false;
			deactivate();
		}

		UIElement::update();
	}

	Button::State UISysOpt::button_pressed(uint16_t buttonid)
	{
		switch (buttonid)
		{
		case Buttons::MUTE_BGM:
			toggle_mute(bgm_stash, sliders[SL_BGM]);
			return Button::State::IDENTITY;
		case Buttons::MUTE_SFX:
			toggle_mute(sfx_stash, sliders[SL_SFX]);
			return Button::State::IDENTITY;
		case Buttons::SKILL_EFFECTS:
			skill_effects = !skill_effects;
			return Button::State::IDENTITY;
		case Buttons::WINDOW_MODE:
			window_mode = !window_mode;
			return Button::State::IDENTITY;
		case Buttons::ALT_ENTER:
			alt_enter = !alt_enter;
			return Button::State::IDENTITY;
		case Buttons::MOB_INFO:
		case Buttons::SCREENSHOT_PATH:
		{
			// 点盒体只切展开态，不改值；展开另一个时先收起这一个。
			const bool reopen = (sysopt_open != buttonid);

			sysopt_open = reopen ? buttonid : 0;
			sysopt_res_open = false;
			lang_open = false;
			theme_open = false;
			set_res_rows(false);
			set_meta_rows(false, false);
			set_combo_rows(sysopt_open == Buttons::MOB_INFO, sysopt_open == Buttons::SCREENSHOT_PATH);

			LOG(LOG_INFO, "UISysOpt: combo " << buttonid << " " << (sysopt_open ? "expanded" : "collapsed"));

			return Button::State::IDENTITY;
		}
		case Buttons::LANGUAGE:
			// 点盒体展开/收起 CN/EN（不再直接切换），与其它下拉互斥。
			lang_open = !lang_open;
			theme_open = false;
			sysopt_open = 0;
			sysopt_res_open = false;
			set_combo_rows(false, false);
			set_res_rows(false);
			set_meta_rows(lang_open, false);
			return Button::State::IDENTITY;
		case Buttons::HUD_THEME:
			// 点盒体展开/收起 083/192/095（095 置灰）。
			theme_open = !theme_open;
			lang_open = false;
			sysopt_open = 0;
			sysopt_res_open = false;
			set_combo_rows(false, false);
			set_res_rows(false);
			set_meta_rows(false, theme_open);
			return Button::State::IDENTITY;
		case Buttons::LANG_OPT0:
		case Buttons::LANG_OPT1:
			language = static_cast<uint8_t>(buttonid - Buttons::LANG_OPT0);
			apply_language(language);
			lang_open = false;
			set_meta_rows(false, false);
			LOG(LOG_INFO, "UISysOpt: language ordinal " << unsigned(language));
			return Button::State::IDENTITY;
		case Buttons::THEME_OPT0:
		case Buttons::THEME_OPT1:
		{
			const uint8_t ordinal = static_cast<uint8_t>(buttonid - Buttons::THEME_OPT0);
			if (ordinal == 2) // 095 预留置灰：不应用
			{
				LOG(LOG_INFO, "UISysOpt: theme 095 reserved (no-op)");
				return Button::State::IDENTITY;
			}
			const UiTheme::ThemeId want = (ordinal == 1)
				? UiTheme::ThemeId::StatusBar2_192
				: UiTheme::ThemeId::Classic083;
			if (!UiTheme::can_use(want))
			{
				LOG(LOG_WARN, "UISysOpt: HUD theme pack missing for "
					<< UiTheme::to_config(want));
				return Button::State::IDENTITY;
			}
			sysopt_hud_theme = ordinal;
			apply_hud_theme_pref(ordinal);
			theme_open = false;
			set_meta_rows(false, false);
			return Button::State::IDENTITY;
		}
		case Buttons::MOB_OPT0:
		case Buttons::MOB_OPT1:
		case Buttons::MOB_OPT2:
		case Buttons::MOB_OPT3:
			mob_info = static_cast<uint8_t>(buttonid - Buttons::MOB_OPT0);

			sysopt_open = 0;
			set_combo_rows(false, false);

			LOG(LOG_INFO, "UISysOpt: mob info ordinal " << unsigned(mob_info));

			return Button::State::IDENTITY;
		case Buttons::PATH_OPT0:
		case Buttons::PATH_OPT1:
			screenshot_path = static_cast<uint8_t>(buttonid - Buttons::PATH_OPT0);

			sysopt_open = 0;
			set_combo_rows(false, false);

			LOG(LOG_INFO, "UISysOpt: screenshot path ordinal " << unsigned(screenshot_path));

			return Button::State::IDENTITY;
		case Buttons::RESOLUTION:
		{
			// 第三个下拉：与另两个及语言/主题互斥，展开时收起它们。
			sysopt_res_open = !sysopt_res_open;
			sysopt_open = 0;
			lang_open = false;
			theme_open = false;
			set_combo_rows(false, false);
			set_meta_rows(false, false);
			set_res_rows(sysopt_res_open);

			LOG(LOG_INFO, "[MR] UISysOpt resolution combo "
				<< (sysopt_res_open ? "expanded" : "collapsed"));

			return Button::State::IDENTITY;
		}
		case Buttons::RES_OPT0:
		case Buttons::RES_OPT1:
		case Buttons::RES_OPT2:
		case Buttons::RES_OPT3:
		case Buttons::RES_OPT4:
		case Buttons::RES_OPT5:
		case Buttons::RES_OPT6:
		case Buttons::RES_OPT7:
		case Buttons::RES_OPT8:
		case Buttons::RES_OPT9:
		case Buttons::RES_OPT10:
		case Buttons::RES_OPT11:
		case Buttons::RES_OPT12:
			sysopt_res_tier = static_cast<uint8_t>(buttonid - Buttons::RES_OPT0);
			sysopt_res_open = false;
			set_res_rows(false);

			LOG(LOG_INFO, "[MR] UISysOpt resolution tier " << unsigned(sysopt_res_tier));

			return Button::State::IDENTITY;
		case Buttons::OK:
			commit();
			// 落盘后由下一帧 update 关窗（无分辨率变更走 sysopt_committed；
			// 有分辨率变更走 sysopt_pending_apply，二者都先关窗再切档）。
			sysopt_committed = true;
			return Button::State::IDENTITY;
		case Buttons::CANCEL:
			load_values();
			sysopt_res_open = false;
			lang_open = false;
			theme_open = false;
			set_res_rows(false);
			set_meta_rows(false, false);
			sysopt_pending_apply = false;
			ResolutionTiers::clear_deferred_viewsize();
			deactivate();
			return Button::State::NORMAL;
		default:
			return Button::State::DISABLED;
		}
	}

	void UISysOpt::toggle_mute(uint8_t& stash, SettingsSlider& slider)
	{
		if (slider.get_value() != 0)
		{
			stash = slider.get_value();
			slider.set_value(0);
		}
		else
		{
			if (stash == 0)
				stash = 50;

			slider.set_value(stash);
		}
	}

	void UISysOpt::commit()
	{
		// 「动过勾才切」的基准必须在覆盖之前取（R28-B4b 修）：下面那排 save() 一执行，
		// 落盘值就和当前值相等，末尾的 saved_window_mode != window_mode 恒为假，
		// 画面模式勾选从 B4 落地起就没真正切过窗口样式 —— 用户点「确定」无响应的实锤之一。
		const bool prev_window_mode = Setting<SysOptWindowMode>::get().load();

		Setting<SysOptQuality>::get().save(sliders[SL_QUALITY].get_value());
		Setting<BGMVolume>::get().save(sliders[SL_BGM].get_value());
		Setting<SFXVolume>::get().save(sliders[SL_SFX].get_value());
		Setting<SysOptMouseSpeed>::get().save(sliders[SL_MOUSE].get_value());
		Setting<SysOptHpWarn>::get().save(sliders[SL_HP].get_value());
		Setting<SysOptMpWarn>::get().save(sliders[SL_MP].get_value());

		// Wave 1-1.1「报警阈值上行」：把本地百分比换算成 s9 挡位（step/20=百分比，
		// 每挡 5%，服务端 HpMpAlertService 限幅 0..19）后发 SET_HPMPALERT(0x1000)。
		// 未登录（无角色）时不发；服务端不在场只是收不到，本地闪铃仍按落盘值工作。
		if (Stage::get().get_player().get_oid() > 0)
		{
			const int hp_pct = sliders[SL_HP].get_value();
			const int mp_pct = sliders[SL_MP].get_value();
			// 百分比 -> 挡位：pct/5 就近取整并钳到 0..19（19=95%，20 不可达）
			auto to_step = [](int pct) -> uint8_t
			{
				int step = (pct + 2) / 5;
				if (step < 0) step = 0;
				if (step > 19) step = 19;
				return static_cast<uint8_t>(step);
			};
			SetHpMpAlertPacket(to_step(hp_pct), to_step(mp_pct)).dispatch();

			// 真机验收判据（perf 通道，Release 可见）：点系统设置「确定」
			// （进游戏态）应出 [PERF] HPA out hp=X mp=Y pct=A/B。
			perf::mark("HPA", std::string("out hp=") + std::to_string(to_step(hp_pct))
				+ " mp=" + std::to_string(to_step(mp_pct))
				+ " pct=" + std::to_string(hp_pct) + "/" + std::to_string(mp_pct));
		}
		Setting<SysOptSkillEffects>::get().save(skill_effects);
		Setting<SysOptWindowMode>::get().save(window_mode);
		Setting<SysOptAltEnter>::get().save(alt_enter);
		Setting<SysOptMobInfo>::get().save(mob_info);
		Setting<SysOptScreenshotPath>::get().save(screenshot_path);

		////////////////////////////////////////////////////////////////////////////////
		// 多分辨率（用户决策 D2/D4）：档位合法性 + 桌面校验 → 写 3 个新键 → 排队延迟应用。
		// 超桌面时回落到最大可用档并给 WARN；连 800x600 都放不下则拒绝并保留原档。
		// 写盘由本函数末尾的 Configuration::get().save() 统一完成（旧空壳 SELECT_RES 漏了它）。
		////////////////////////////////////////////////////////////////////////////////
		const int16_t max_w = Configuration::get().get_max_width();
		const int16_t max_h = Configuration::get().get_max_height();
		const int16_t fallback_w = static_cast<int16_t>(Setting<GameWidth>::get().load());
		const int16_t fallback_h = static_cast<int16_t>(Setting<GameHeight>::get().load());

		int16_t game_w = 0;
		int16_t game_h = 0;
		const int chosen = ResolutionTiers::resolve_game_size(
			sysopt_res_tier, fallback_w, fallback_h, max_w, max_h, game_w, game_h);

		if (chosen < 0)
		{
			LOG(LOG_WARN, "[MR] resolution tier " << unsigned(sysopt_res_tier)
				<< " exceeds desktop " << max_w << "x" << max_h
				<< " and no tier fits; keeping previous setting");
		}
		else
		{
			if (chosen != sysopt_res_tier)
			{
				LOG(LOG_WARN, "[MR] resolution tier " << unsigned(sysopt_res_tier)
					<< " exceeds desktop; fall back to tier " << chosen);
				sysopt_res_tier = static_cast<uint8_t>(chosen);
			}

			Setting<GameTier>::get().save(sysopt_res_tier);
			Setting<GameWidth>::get().save(static_cast<uint16_t>(game_w));
			Setting<GameHeight>::get().save(static_cast<uint16_t>(game_h));

			// 始终落盘；仅游戏态排队实时切档。登录/商城态保留新档，等进图或退出商城再恢复。
			if (UI::get().allows_realtime_resolution())
			{
				sysopt_pending_w = game_w;
				sysopt_pending_h = game_h;
				sysopt_pending_apply = true;
			}
			else
			{
				sysopt_pending_apply = false;
				LOG(LOG_INFO, "[MR] resolution saved "
					<< game_w << "x" << game_h
					<< " (deferred until GAME; state=" << static_cast<int>(UI::get().get_state()) << ")");
			}
		}

		////////////////////////////////////////////////////////////////////////////////
		// 画面模式（B4-4）
		//
		// 「窗口化模式」与 window.fullscreen 是同一件事的两面，启动真源是
		// window.fullscreen（Window::init 启动时把 window_mode 回灌成 !fullscreen，
		// 保证设置窗打开时的勾与实际一致）。这里只在用户真的动过这一勾时才切：
		// prev_window_mode（覆盖前取的）与当前值一比就是"改没改"，不必给类加字段
		// （改公共头类布局会踩增量构建的旧 obj 坑，见 memory:msbuild-header-layout-stale-objs）。
		////////////////////////////////////////////////////////////////////////////////
		if (prev_window_mode != window_mode)
		{
			Window::get().set_fullscreen(!window_mode);

			LOG(LOG_INFO, "UISysOpt: window mode " << (window_mode ? "windowed" : "fullscreen")
				<< " -> fullscreen=" << Window::get().is_fullscreen());
		}

		// 音量立刻生效（与 UI::send_focus 走同一对入口）。
		Music::set_bgmvolume(sliders[SL_BGM].get_value());
		Sound::set_sfxvolume(sliders[SL_SFX].get_value());

		////////////////////////////////////////////////////////////////////////////////
		// 画质调整（B4-2）
		//
		// 原生滑条两端是「普通(快) / 好(慢)」，即低档换帧数、高档换观感。本档只管一处：
		//   特效密度 —— Graphics/EffectLayer.cpp 每次 add 现读 ui.sysopt.quality，无需回灌。
		//
		// 2026-12-16 解耦：旧实现「画质过半即开 VSync」（:1572）没有原生依据，且造成
		// 「画质拉满=VSync 强制开=帧率被锁在显示器刷新率」——用户把画质当帧率旋钮用时会
		// 适得其反（高刷屏上锁 60、60Hz 屏上更难跑满）。VSync 的唯一真值来源改回
		// window.vsync（配置键 / xy-config.yaml 部署级覆盖），设置窗不再写它。
		// 这样「画质」只影响特效密度，「帧率上限」只由 window.vsync 与显示器刷新率决定。
		////////////////////////////////////////////////////////////////////////////////
		Configuration::get().save();

		LOG(LOG_INFO, "UISysOpt: saved bgm=" << static_cast<int>(sliders[SL_BGM].get_value())
			<< " sfx=" << static_cast<int>(sliders[SL_SFX].get_value())
			<< " quality=" << static_cast<int>(sliders[SL_QUALITY].get_value()));
	}

	void UISysOpt::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (!pressed)
			return;

		if (escape)
		{
			// ESC 与「取消」同义：未落盘的分辨率排队必须清掉，不能下一帧偷偷生效。
			sysopt_pending_apply = false;
			ResolutionTiers::clear_deferred_viewsize();
			sysopt_res_open = false;
			lang_open = false;
			theme_open = false;
			set_res_rows(false);
			set_meta_rows(false, false);
			deactivate();
		}
	}

	Cursor::State UISysOpt::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// 2026-12-15 下拉列表点击穿透修复：
		// UIDragElement::send_cursor 内部会调用 UIElement::send_cursor 按 std::map 的
		// button id 顺序派发；底层控件 id 更小（SKILL_EFFECTS=2 勾@(64,251) 压在怪情列表内、
		// MOB_INFO=5 盒@(68,278) 压在分辨率列表内、各滑条 row_y 也被列表覆盖），
		// click_consumed 让它们先吃掉点击，展开的列表项（id>=11）永远轮不到 →
		// 用户所见「点到下拉框后面的控件、选不了」。
		// 修法：列表展开期间进入「模态」——必须在调用基类派发之前拦截，
		// 临时停用不属于本列表的按钮，只让本列表条目参与派发；滑条也一并屏蔽。
		const uint16_t open = sysopt_res_open ? static_cast<uint16_t>(RESOLUTION)
			: lang_open ? static_cast<uint16_t>(LANGUAGE)
			: sysopt_open ? static_cast<uint16_t>(sysopt_open)
			: 0;

		if (open)
		{
			// 展开列表矩形（相对窗体局部坐标），与 draw_*_list 的 lt 几何同源。
			const Rectangle<int16_t> rect = [&]() -> Rectangle<int16_t> {
				switch (open)
				{
				case SCREENSHOT_PATH:
					return Rectangle<int16_t>(Point<int16_t>(COMBO_X, COMBO_Y_PATH - COMBO_H * SCREENSHOT_PATH_COUNT),
						Point<int16_t>(COMBO_X + COMBO_TOTAL_W, COMBO_Y_PATH));
				case MOB_INFO:
					return Rectangle<int16_t>(Point<int16_t>(COMBO_X, COMBO_Y_MOB - COMBO_H * MOB_INFO_COUNT),
						Point<int16_t>(COMBO_X + COMBO_TOTAL_W, COMBO_Y_MOB));
				case RESOLUTION:
					return Rectangle<int16_t>(Point<int16_t>(RES_COMBO_X, RES_LIST_Y),
						Point<int16_t>(RES_COMBO_X + RES_COMBO_W, RES_LIST_Y + RES_COUNT * RES_COMBO_H));
				case LANGUAGE:
					return Rectangle<int16_t>(Point<int16_t>(LANG_X, LANG_Y - COMBO_H * LANG_COUNT),
						Point<int16_t>(LANG_X + LANG_W + 18, LANG_Y));
				default:
					return Rectangle<int16_t>();
				}
			}();
			const Point<int16_t> local(cursorpos.x() - position.x(), cursorpos.y() - position.y());
			const bool in_list = rect.contains(local);

			// 列表条目的 button id 区间：命中区内只保留这些按钮可点。
			uint16_t opt_begin = 0, opt_end = 0;
			switch (open)
			{
			case Buttons::SCREENSHOT_PATH: opt_begin = PATH_OPT0; opt_end = PATH_OPT0 + SCREENSHOT_PATH_COUNT; break;
			case Buttons::MOB_INFO:        opt_begin = MOB_OPT0;  opt_end = MOB_OPT0  + MOB_INFO_COUNT; break;
			case Buttons::RESOLUTION:      opt_begin = RES_OPT0;  opt_end = RES_OPT0  + RES_COUNT; break;
			case Buttons::LANGUAGE:        opt_begin = LANG_OPT0; opt_end = LANG_OPT0 + LANG_COUNT; break;
			}

			if (in_list)
			{
				// 临时停用非列表按钮，杜绝底层勾选/盒体/确定取消抢点击（含基类派发）。
				// 只记录「被我们停用的非列表按钮」；列表条目按钮的 active 由 button_pressed
				// 里的 set_combo_rows/set_res_rows/set_meta_rows 决定（点中即收起→置灰），
				// 不能按保存值还原，否则列表关了条目却仍可点。
				std::vector<std::pair<Button*, bool>> saved;
				saved.reserve(buttons.size());
				for (auto& btit : buttons)
				{
					Button* btn = btit.second.get();
					if (!btn) continue;
					const bool is_opt = btit.first >= opt_begin && btit.first < opt_end;
					if (is_opt) continue;
					if (btn->is_active())
					{
						saved.emplace_back(btn, true);
						btn->set_active(false);
					}
				}
				Cursor::State ret = UIDragElement::send_cursor(clicked, cursorpos);
				for (auto& s : saved) s.first->set_active(s.second);
				return ret;
			}

			// 点列表之外：屏蔽「被列表遮住的底层控件」（勾选/滑条已由按钮 active 控制，
			// 但勾选框/确定/取消/其它下拉盒体要区别对待）——
			// 保留 4 个下拉盒体按钮 active，让「点另一个下拉直接切换」「点本盒体收起」
			// 仍走原生 button_pressed；其余按钮（勾选/确定/取消/列表条目）全部临时停用，
			// 保证这次点击不会落到列表背后被遮住的控件上。
			const auto is_toggle = [](uint16_t id) {
				return id == SCREENSHOT_PATH || id == MOB_INFO || id == RESOLUTION || id == LANGUAGE;
			};
			std::vector<std::pair<Button*, bool>> saved;
			saved.reserve(buttons.size());
			for (auto& btit : buttons)
			{
				Button* btn = btit.second.get();
				if (!btn || is_toggle(btit.first)) continue;
				if (btn->is_active())
				{
					saved.emplace_back(btn, true);
					btn->set_active(false);
				}
			}
			Cursor::State ret = UIDragElement::send_cursor(clicked, cursorpos);
			for (auto& s : saved) s.first->set_active(s.second);

			// 若点的是「非下拉盒体」的空白处，则本次没有任何 toggle 响应 → open 不变 →
			// 主动收起当前列表；若已切到别的下拉或本盒体已收起（open 变化），不重复处理。
			const uint16_t after = sysopt_res_open ? static_cast<uint16_t>(RESOLUTION)
				: lang_open ? static_cast<uint16_t>(LANGUAGE)
				: sysopt_open ? static_cast<uint16_t>(sysopt_open)
				: 0;
			if (clicked && after == open)
			{
				if (open == Buttons::RESOLUTION) { sysopt_res_open = false; set_res_rows(false); }
				else if (open == Buttons::LANGUAGE) { lang_open = false; set_meta_rows(false, false); }
				else { sysopt_open = 0; set_combo_rows(false, false); }
			}
			// 清掉列表条目残留 hover，避免下次展开第一下点空。
			for (uint16_t id = opt_begin; id < opt_end; id++)
				if (auto it = buttons.find(id); it != buttons.end() && it->second)
					it->second->set_state(Button::State::NORMAL);
			return ret;
		}

		Cursor::State dstate = UIDragElement::send_cursor(clicked, cursorpos);
		if (dragged)
			return dstate;

		// 滑条自持拖动：命中即吞掉本次光标，不再走 Button 的「悬浮→点击」派发。
		// apply_cursor 在 clicked=false 时自己就把 dragging 清了，无需额外 release。
		for (uint8_t i = 0; i < SL_COUNT; i++)
		{
			if (sliders[i].apply_cursor(position, cursorpos, clicked))
				return Cursor::State::CLICKING;
		}

		return dstate;
	}

	UIElement::Type UISysOpt::get_type() const
	{
		return TYPE;
	}
}

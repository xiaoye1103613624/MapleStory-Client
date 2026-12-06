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
#include "UILogin.h"

#include "UILoginNotice.h"
#include "UILoginWait.h"
#include "UIRegion.h"
#include "UISoftKey.h"

#include "../../Net/Session.h"

#include "../UI.h"
#include "../Window.h"
#include "../../Graphics/GraphicsGL.h" // 2026-12-03 登录页UV竞态修复
#include "../KeyAction.h"

#include "../LoginBackground.h"

#include "../Components/MapleButton.h"
#include "../Components/TwoSpriteButton.h"

#include "../../Audio/Audio.h"

#include "../../Configuration.h"
#include "../../Util/LoginSkinAssets.h"
#include "../../Net/Packets/LoginPackets.h"

#include <cstring>
#include <cstdint>
#include <SDL3/SDL.h>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	UILogin::UILogin() : UIElement(
			Point<int16_t>(0, 0),
			Point<int16_t>(
				Constants::Constants::get().get_viewwidth(),
				Constants::Constants::get().get_viewheight()
			)
		), title_pos(Point<int16_t>(344, 246)), nexon(false)
	{
		// 登录 BGM：优先 Newtro（高版本），缺失时回退经典 BgmUI.img/Title（BeiDou/v83）。
		std::string login_bgm = Configuration::get().get_login_music_newtro();

#ifdef USE_NX
		// Newtro 仅在高版本 Sound002；BeiDou/v83 用经典 Title。
		// 用 data_type() 判断，避免依赖完整 nl::audio 定义，也避开 node::data 嵌套类型歧义。
		if (nl::nx::Sound002.resolve(login_bgm).data_type() != nl::node::type::audio
			&& nl::nx::Sound.resolve(login_bgm).data_type() != nl::node::type::audio)
		{
			login_bgm = Configuration::get().get_login_music();
		}
#endif

		Music(login_bgm).play();

		std::string version_text = Configuration::get().get_version();
		version = Text(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::BLACK, "Ver. " + version_text);

		// 登录页构造时 skin 已由 reload_if_changed() 读到最新值；把物理窗口
		// 同步到 Constants viewsize（192=1024x768 / 083=1280x720）。
		// 构造期 cwd 未就绪导致 Window 最初按默认 1280x720 建，这里补偿。
		Window::get().sync_viewsize();
		// 2026-12-03 登录页红黑乱码修复：sync_viewsize→reinit→clearinternal 因
		// "quads非空且未locked"延后清理，旧UV配新fontregion→贴图UV落字体区被
		// shader 当字体用GL_RED采样→红黑斜纹。登录页构造期显式全量重传图集。
		GraphicsGL::get().unload_atlas();

		// Login-skin facade: 192 mode resolves Login192.img (aliased), with automatic
		// 083 fallback. Title_new/Title node fallback below already handles both versions.
		nl::node Login = LoginSkinAssets::ui_node("Login.img");
		version_pos = Login["Common"]["version"]["pos"];
		// BeiDou live 端缺 Common/version 节点；正确端「Ver. 0.83」是屏幕右上角固定 HUD。
		if (!version_pos.x() && !version_pos.y())
			version_pos = Point<int16_t>(1061, 9);

		// 品牌字标：已移除 BeiDouMS 本地 PNG 覆盖层，恢复 v83 原生 logo。
		// 原生字标由登录 Map Obj 在 Gameplay/MapleMap/Obj.cpp 换成
		// UI/Login.img/Title/MSTitle（"MapleStory" + 红枫叶 + Beta Version），
		// 经 LoginBackground 先绘制；此处不再覆盖。login_logo 成员保留仅便回滚。
		// 历史：此前为贴合 BeiDou 目标端加过 LoginLogo_override.png 覆盖层，
		// 用户 2026-11-21 要求换回原生（参照 angel/minms），故停用覆盖。

		// 兼容数据命名：部分 v83 私服（如 BeiDou)把登录面板放在 Login.img/Title 而非 Title_new
		nl::node Title_new = Login["Title_new"];
		if (!Title_new)
			Title_new = Login["Title"];
		capslock = Title_new["capslock"];

		nl::node check_src = Title_new["check"];
		check[false] = check_src["0"];
		check[true] = check_src["1"];

		// 兼容数据命名：不同服务端/版本把登录背景放在不同位置。
		// 优先级：Login.img/Common/frame (BeiDou) -> Map001/Back/UI_login.img -> Map001/Back/login.img
		nl::node backgrd = Login["Common"]["frame"];
		if (!backgrd)
			backgrd = LoginSkinAssets::map_back_node("UI_login.img");
		if (!backgrd)
			backgrd = LoginSkinAssets::map_back_node("login.img");

		nl::node backgrd_src = backgrd["back"] ? backgrd["back"]["0"] : backgrd;

		Point<int16_t> screen_center(
			Constants::Constants::get().get_viewwidth() / 2,
			Constants::Constants::get().get_viewheight() / 2
		);
		nl::node titlebg = Title_new["backgrd"];
		if (!titlebg)
			titlebg = Login["Common"]["backgrd"];
		if (titlebg)
			sprites.emplace_back(titlebg, title_pos);

		// 布局路径判定：
		// - 083：Title（无 backgrd/mapleID/PW）→ bedou=true → 硬编码坐标重建。
		// - 192：Title_new（自带 backgrd 332x282 + PosByCenter）→ 原生节点驱动布局；
		//       若走 bedou=true 会用 083 木牌锚点算面板位置而错位。故 192 强制 bedou=false。
		// 背景不由此处绘制：192 的 Common/frame 是 1x1 锚点（origin 512,384），
		// 真实背景由 LoginBackground 从 MapLogin192.img 统一绘制。
		bedou = !titlebg && !LoginSkinAssets::use_192();

		// BeiDou 登录背景（地图 + 外框）由 LoginBackground 统一绘制并跨流程复用，
		// 因此这里不再自行添加背景 sprite。
		bool bg_managed = LoginBackground::get().available();

		if (backgrd_src && !bg_managed)
		{
			sprites.emplace_back(backgrd_src, screen_center);
		}

		Point<int16_t> bpos_login = title_pos;
		Point<int16_t> bpos_save = title_pos;
		Point<int16_t> bpos_lost = title_pos;
		Point<int16_t> bpos_pwlost = title_pos;
		Point<int16_t> bpos_new = title_pos;
		Point<int16_t> bpos_home = title_pos;
		Point<int16_t> bpos_quit = title_pos;

		if (bedou)
		{
			// 先确定目标 step，下面的告示牌锚点要用 step 0 的端点视角。
			LoginBackground::get().set_step(0);

			// 告示牌屏幕左上角作为基准（与地图中 signboard 的绘制锚点完全一致：
			// screen_topleft = map_pos + viewpos - origin）。
			Texture sign_tex(LoginSkinAssets::map_obj_node("login.img")["Title"]["signboard"]["0"]["0"]);
			Point<int16_t> sign_origin = sign_tex.get_origin();
			Point<int16_t> signboard_map_pos(137, 21);
			// 构造期只能用端点视角（r08：用插值起点会让窗口落在半途），并记住该
			// 端点；update() 再按「当前视角 - 端点」平移整窗，使补间滚动或
			// 多分辨率视口变化时输入框与木框雕刻槽始终同源。
			anchor_viewpos = LoginBackground::get().get_target_viewpos();
			Point<int16_t> sign_topleft = signboard_map_pos + anchor_viewpos - sign_origin;

			// CUITitle 窗口原点相对告示牌左上角的偏移。
			//
			// IDA（CUITitle::OnCreate）给出的按钮/输入框坐标都是"相对 CUITitle 窗口"的，
			// 而该窗口自身的屏幕位置在反编译里未确定（见 notes/ida-coords.md §6 未解项），
			// 故此处用参考客户端 1280x720 截图反推：把木牌位图与 7 个按钮位图都做
			// 归一化互相关定位后，"按钮 - 木牌左上角"与 IDA 偏移的差值恒为 (58, 16)
			// （BtLogin/BtLoginIDSave/BtLoginIDLost/BtPasswdLost/BtNew/BtHomePage/BtQuit
			// 逐个一致，匹配度 ncc≈1.000）；保存账号勾选框（窗口内 12,73）实测同样吻合。
			// round74 read-only 083 review: live IDB `CUITitle::OnCreate @0x62054a`
			// gives the 7 button coords (1000..1006 / (213,-5),(37,74),(144,73),(226,74),
			// (14,122),(114,120),(214,120)) and 2 CCtrlEdit boxes (1007 / (67,12) 132x15
			// @0x6209c0, 1008 / (67,40) 120x15 @0x620a2b, limit=12) that match the
			// offsets below byte-for-byte -> this window IS the Angel-083 layout (a reverse
			// case, not a self-made screenshot SAD rebuild). 083 OnCreate has NO window
			// screen-origin immediate, so (58,16) below stays an honest screenshot-derived
			// quantity and is NOT backed by an 083 number. See evidence/logintitle-083-round74.json.
			const Point<int16_t> TITLE_WINDOW_OFFSET(58, 16);

			// 面板原点 = CUITitle 窗口原点，后续按钮/输入框偏移以此为基准。
			// 这样输入框正好落在木牌自带的两个内嵌输入区上（无需另画白底方框位置偏移）。
			panel_pos = sign_topleft + TITLE_WINDOW_OFFSET;

			// 输入框按原版 CUITitle::OnCreate 偏移（账号 67,12 / 密码 67,40，尺寸 132x15 / 120x15）。
			// 083 权威：CUITitle::OnCreate @0x62054a 的 CCtrlEdit 1007 @0x6209c0 (67,12,132,15)
			// 与 1008 @0x620a2b (67,40,120,15)，v75=12 即 TEXTFIELD_LIMIT；逐字一致。
			account_pos = panel_pos + Point<int16_t>(67, 12);
			password_pos = panel_pos + Point<int16_t>(67, 40);

			// 记住 ID 勾选框（位于保存按钮左侧）。
			check_pos = panel_pos + Point<int16_t>(12, 73);

			// 按钮按 IDA 真实偏移；叠加贴图 origin 使贴图左上角对齐原窗口坐标。
			auto button_pos = [&](nl::node btn, int16_t x, int16_t y) -> Point<int16_t> {
				Texture tex(btn["normal"]["0"]);
				return panel_pos + Point<int16_t>(x, y) + tex.get_origin();
			};
			bpos_login = button_pos(Title_new["BtLogin"], 213, -5);
			bpos_save = button_pos(Title_new["BtLoginIDSave"], 37, 74);
			bpos_lost = button_pos(Title_new["BtLoginIDLost"], 144, 73);
			bpos_pwlost = button_pos(Title_new["BtPasswdLost"], 226, 74);
			bpos_new = button_pos(Title_new["BtNew"], 14, 122);
			bpos_home = button_pos(Title_new["BtHomePage"], 114, 120);
			bpos_quit = button_pos(Title_new["BtQuit"], 214, 120);
		}
		else if (LoginSkinAssets::use_192())
		{
			// 192 原生：Title_new/PosByCenter = (-140,-230) 是面板相对视口中心的
			// 左上角偏移（orange-wz 实测，backgrd 332x282）。据此定位面板，
			// 输入框/勾选沿用相对面板的 083 通用偏移（192 Title_new 同样带 mapleID/PW）。
			Point<int16_t> pos_by_center = Title_new["PosByCenter"];
			panel_pos = screen_center + pos_by_center;
			account_pos = panel_pos + Point<int16_t>(27, 69);
			password_pos = account_pos;
			check_pos = panel_pos;
		}
		else
		{
			panel_pos = title_pos;
			account_pos = title_pos + Point<int16_t>(27, 69);
			password_pos = account_pos;
			check_pos = title_pos;
		}

		nl::node Tab = Title_new["Tab"];
		nl::node TabD = Tab["disabled"];
		nl::node TabE = Tab["enabled"];

		// BeiDou：按钮节点为 BtLoginIDSave/BtLoginIDLost，且每个按钮在面板内
		// 有独立的硬编码坐标（来自原客户端 CUITitle::OnCreate）。
		nl::node node_idsave = bedou ? Title_new["BtLoginIDSave"] : Title_new["BtEmailSave"];
		nl::node node_idlost = bedou ? Title_new["BtLoginIDLost"] : Title_new["BtEmailLost"];

		if (!node_idsave)
			node_idsave = Title_new["BtEmailSave"];

		if (!node_idlost)
			node_idlost = Title_new["BtEmailLost"];

		buttons[Buttons::BtLogin] = std::make_unique<MapleButton>(Title_new["BtLogin"], bpos_login);
		buttons[Buttons::BtEmailSave] = std::make_unique<MapleButton>(node_idsave, bpos_save);
		buttons[Buttons::BtEmailLost] = std::make_unique<MapleButton>(node_idlost, bpos_lost);
		buttons[Buttons::BtPasswdLost] = std::make_unique<MapleButton>(Title_new["BtPasswdLost"], bpos_pwlost);
		buttons[Buttons::BtNew] = std::make_unique<MapleButton>(Title_new["BtNew"], bpos_new);
		buttons[Buttons::BtHomePage] = std::make_unique<MapleButton>(Title_new["BtHomePage"], bpos_home);
		buttons[Buttons::BtQuit] = std::make_unique<MapleButton>(Title_new["BtQuit"], bpos_quit);
		// Tab 按钮：192 用面板原点 + 192 实测偏移；083 沿用原硬编码 (344,246)。
		Point<int16_t> tab_pos = LoginSkinAssets::use_192()
			? panel_pos + Point<int16_t>(0, -16)
			: Point<int16_t>(344, 246);
		buttons[Buttons::BtMapleID] = std::make_unique<TwoSpriteButton>(TabD["0"], TabE["0"], tab_pos);
		buttons[Buttons::BtNexonID] = std::make_unique<TwoSpriteButton>(TabD["1"], TabE["1"], tab_pos);

		if (nexon)
		{
			buttons[Buttons::BtNexonID]->set_state(Button::State::PRESSED);
			buttons[Buttons::BtMapleID]->set_state(Button::State::NORMAL);
		}
		else
		{
			buttons[Buttons::BtNexonID]->set_state(Button::State::NORMAL);
			buttons[Buttons::BtMapleID]->set_state(Button::State::PRESSED);
		}

		background = ColorBox(dimension.x(), dimension.y(), Color::Name::BLACK, 1.0f);

		Point<int16_t> textfield_pos = bedou ? account_pos : title_pos + Point<int16_t>(27, 69);

#pragma region Account
		Texture account_src = Texture(Title_new["mapleID"]);
		account_src_dim = account_src.get_dimensions();

		// BeiDou 数据缺少输入框贴图，按原版 CUITitle 输入区尺寸兜底 (132x15)。
		// round74 运行时 open_merge 探针实测 Login.img/Title 仅 13 节点：MSTitle 397x219 +
		// 7 Bt* + check/effect，mapleID/PW/backgrnd 全缺、Title_new 缺、Common/backgrnd 缺
		// => bedou=true 属实；兜底尺寸 (132,15)/(120,15) 与 083 CCtrlEdit 宽高一致，非自造。
		// 文字略上移，避免在木牌雕刻槽内显得贴底；不另铺白底（木牌自带输入区）。
		if (bedou)
		{
			account_src_dim = Point<int16_t>(132, 15);
			textfield_pos = account_pos + Point<int16_t>(2, 0);
		}

		// BeiDou carved wood slots are only 15px tall. A11M (linespace ≈15)
		// fits the trough; A13M baseline sat below the slot so glyphs vanished.
		// 2026-11-12：用户要求账号/密码字色改回白色（Angel/083 木槽可见性以 WHITE 为准）。
		account = Textfield(
			bedou ? Text::Font::A11M : Text::Font::A13M,
			Text::Alignment::LEFT,
			Color::Name::WHITE,
			Rectangle<int16_t>(textfield_pos, textfield_pos + account_src_dim),
			TEXTFIELD_LIMIT,
			bedou ? static_cast<int16_t>(10) : static_cast<int16_t>(12)
		);

		account.set_key_callback
		(
			KeyAction::Id::TAB, [&]
			{
				account.set_state(Textfield::State::NORMAL);
				password.set_state(Textfield::State::FOCUSED);
			}
		);

		account.set_enter_callback
		(
			[&](std::string msg)
			{
				login();
			}
		);

		account_bg[false] = account_src;
		account_bg[true] = Title_new["nexonID"];
#pragma endregion

#pragma region Password
		if (bedou)
			textfield_pos = password_pos;
		else
			textfield_pos.shift_y(account_src_dim.y() + 1);

		// 083 CCtrlEdit 1008 @0x620a2b 密码框 (67,40) 120x15；bedou 兜底沿用该宽高。
		Texture password_src = Title_new["PW"];
		password_src_dim = password_src.get_dimensions();

		if (bedou)
		{
			password_src_dim = Point<int16_t>(120, 15);
			textfield_pos = password_pos + Point<int16_t>(2, 0);
		}

		password = Textfield(
			bedou ? Text::Font::A11M : Text::Font::A13M,
			Text::Alignment::LEFT,
			Color::Name::WHITE,
			Rectangle<int16_t>(textfield_pos, textfield_pos + password_src_dim),
			TEXTFIELD_LIMIT,
			bedou ? static_cast<int16_t>(10) : static_cast<int16_t>(12)
		);

		password.set_key_callback
		(
			KeyAction::Id::TAB, [&]
			{
				account.set_state(Textfield::State::FOCUSED);
				password.set_state(Textfield::State::NORMAL);
			}
		);

		password.set_enter_callback
		(
			[&](std::string msg)
			{
				login();
			}
		);

		password.set_cryptchar('*');
		password_bg = password_src;

		// 账号/密码槽允许 UTF-8（中文账号、中文密码）。
		// Textfield::accept_unicode 默认 false，会让 IO/UI.cpp::focus_textfield 走
		// end_ascii_text_input() → SDL_StopTextInput，IME 组合串根本到不了 send_text；
		// 打开后才能经 SDL_EVENT_TEXT_INPUT → UI::send_text → add_string 落字。
		account.set_accept_unicode(true);
		password.set_accept_unicode(true);

		// BeiDou 木牌内嵌槽高 15px、A11M 数字墨迹高约 8px。FreeType 以 linespace(15)
		// 为基线起点，drawtext 中 char_y = y + linespace - bitmap_top(≈8~9)，
		// 即墨迹顶约在绘制原点下方 6~7px。要让字形在 15px 槽内垂直居中（墨迹顶≈槽顶+3），
		// 绘制原点须比槽顶上移约 3px，故 text_shift.y = -3。此前 -1 会把字形压到槽
		// 下半部（用户实测「偏下、没在输入框里居中」）。横向 +2 保留左内边距。
		if (bedou)
		{
			account.set_text_shift(Point<int16_t>(2, -3));
			password.set_text_shift(Point<int16_t>(2, -3));
		}
#pragma endregion

		saveid = Setting<SaveLogin>::get().load();

		if (saveid)
		{
			account.change_text(Setting<DefaultAccount>::get().load());
			password.set_state(Textfield::State::FOCUSED);
		}
		else
		{
			account.set_state(Textfield::State::FOCUSED);
		}

		if (Configuration::get().get_auto_login())
		{
			// opt-in 自动登录：构造期只预填账号密码并挂起，推迟到首个 update 帧再走完整 login()
			// （与手动点「连接」同一就绪路径）。避免在 UI 构造期 emplace<UILoginWait>/dispatch 因
			// UI/Session 尚未就绪而丢包、收不到登录响应。
			account.change_text(Configuration::get().get_auto_acc());
			password.change_text(Configuration::get().get_auto_pass());
			auto_login_pending = true;
		}
	}

	void UILogin::draw(float alpha) const
	{
		// BeiDou 下背景由 LoginBackground 统一绘制，这里只画面板控件。
		if (!LoginBackground::get().available())
			background.draw(position + Point<int16_t>(0, 7));

		UIElement::draw(alpha);

		// 品牌字标由 LoginBackground 的 Map Obj（Obj.cpp → MSTitle）绘制，含 a0/a1 淡入；
		// 原 BeiDouMS 覆盖层已移除，此处不再叠图，露出原生 MapleStory 字标。

		version.draw(version_pos - Point<int16_t>(0, 5));

		if (bedou)
		{
			// 基线已由 set_text_shift 处理；此处只平移整框，勿再负向 nudge 光标。
			account.draw(position);
			password.draw(position);
		}
		else
		{
			account.draw(position + Point<int16_t>(5, 10));
			password.draw(position + Point<int16_t>(5, 13));
		}

		// BeiDou 无标题背景图，告示牌已自带账号/密码提示，故跳过单独的 ID/PW 标签绘制。
		if (!bedou && account.get_state() == Textfield::State::NORMAL && account.empty() && account_bg[nexon].is_valid())
			account_bg[nexon].draw(position + title_pos);

		if (!bedou && password.get_state() == Textfield::State::NORMAL && password.empty() && password_bg.is_valid())
			password_bg.draw(position + title_pos);

		bool has_capslocks = UI::get().has_capslocks();

		if (check[saveid].is_valid())
			check[saveid].draw(position + (bedou ? check_pos : title_pos));

		if (has_capslocks && account.get_state() == Textfield::State::FOCUSED)
			capslock.draw(position + (bedou ? account_pos : title_pos) - Point<int16_t>(0, account_src_dim.y()));

		if (has_capslocks && password.get_state() == Textfield::State::FOCUSED)
			capslock.draw(position + (bedou ? password_pos : title_pos) + Point<int16_t>(password_src_dim.x() - account_src_dim.x(), 0));
	}

	void UILogin::update()
	{
		// 木框由 LoginBackground 每帧按当前 get_viewpos() 绘制，本窗控件按构造期
		// 端点锚定。用二者差值平移整窗，使 step 补间滚动时旧窗口随木框一起滚出
		//（r08 §4 记录的参考端行为），多分辨率视口变化后也不与雕刻槽脱节。
		// 静态（无补间）时 current_offset 即 target_offset，差值为 (0,0)，不改变布局。
		if (bedou && LoginBackground::get().available())
			position = LoginBackground::get().get_viewpos() - anchor_viewpos;

		UIElement::update();

		// 首个 update 帧（UI 已就绪）触发挂起的自动登录，走与手动点击一致的 login()。
		if (auto_login_pending)
		{
			auto_login_pending = false;
			login();
		}

		account.update();
		password.update();
	}

	void UILogin::login()
	{
		account.set_state(Textfield::State::DISABLED);
		password.set_state(Textfield::State::DISABLED);

		std::string account_text = account.get_text();
		std::string password_text = password.get_text();

		// Persist the typed ID when "save account" is checked — do not wait for
		// a successful login packet (that path used to leave login.account empty
		// whenever login failed or the server name field was blank).
		if (saveid && !account_text.empty())
		{
			Setting<DefaultAccount>::get().save(account_text);
			Configuration::get().save();
		}

		std::function<void()> okhandler = [&, password_text]()
		{
			account.set_state(Textfield::State::NORMAL);
			password.set_state(Textfield::State::NORMAL);

			if (!password_text.empty())
				password.set_state(Textfield::State::FOCUSED);
			else
				account.set_state(Textfield::State::FOCUSED);
		};

		if (account_text.empty())
		{
			UI::get().emplace<UILoginNotice>(UILoginNotice::Message::NOT_REGISTERED, okhandler);
			return;
		}

		if (password_text.length() <= 4)
		{
			UI::get().emplace<UILoginNotice>(UILoginNotice::Message::WRONG_PASSWORD, okhandler);
			return;
		}

		// Cancel / 回首页后可能断线；未连接时发包会被静默丢弃 → 一直 Loading。
		if (!Session::get().is_connected())
			Session::get().reconnect();

		if (!Session::get().is_connected())
		{
			UI::get().emplace<UILoginNotice>(UILoginNotice::Message::UNABLE_TO_LOGIN_WITH_IP, okhandler);
			return;
		}

		UI::get().emplace<UILoginWait>(okhandler);

		auto loginwait = UI::get().get_element<UILoginWait>();

		if (loginwait && loginwait->is_active())
		{
			// nexon 渠道走 LOGIN_EMAIL；北斗账号走 LOGIN
			if (nexon)
				LoginEmailPacket(account_text, password_text).dispatch();
			else
				LoginPacket(account_text, password_text).dispatch();
		}
	}

	// 决策点 D-E（口径差异，非布局缺陷）：083 CUITitle::OnButtonClicked @0x620ca5 的
	// 1002..1006 走 5 个 StringPool SP_* 外链常量（FORGOTID/FORGOTPASSWORD/AGECHECK/
	// MAPLESTORYNEXONNET ...）；本端用 4 个 Configuration URL + SDL_OpenURL，属 s9/配置
	// 适配。校准≠改回原生：不照搬 083 SP_ 常量，见 notes 决策点 D-E。
	void UILogin::open_url(uint16_t id)
	{
		std::string url;

		switch (id)
		{
			case Buttons::BtNew:
				url = Configuration::get().get_joinlink();
				break;
			case Buttons::BtHomePage:
				url = Configuration::get().get_website();
				break;
			case Buttons::BtPasswdLost:
				url = Configuration::get().get_findpass();
				break;
			case Buttons::BtEmailLost:
				url = Configuration::get().get_findid();
				break;
			default:
				return;
		}

		SDL_OpenURL(url.c_str());
	}

	Button::State UILogin::button_pressed(uint16_t id)
	{
		switch (id)
		{
			case Buttons::BtLogin:
			{
				login();

				return Button::State::NORMAL;
			}
			case Buttons::BtNew:
			case Buttons::BtHomePage:
			case Buttons::BtPasswdLost:
			case Buttons::BtEmailLost:
			{
				open_url(id);

				return Button::State::NORMAL;
			}
			case Buttons::BtEmailSave:
			{
				saveid = !saveid;

				Setting<SaveLogin>::get().save(saveid);

				// Flush checkbox (and clear stored ID when turning save off).
				if (!saveid)
					Setting<DefaultAccount>::get().save("");
				else if (!account.get_text().empty())
					Setting<DefaultAccount>::get().save(account.get_text());

				Configuration::get().save();

				return Button::State::MOUSEOVER;
			}
			case Buttons::BtQuit:
			{
				UI::get().quit();

				return Button::State::PRESSED;
			}
			case Buttons::BtMapleID:
			{
				nexon = false;

				buttons[Buttons::BtNexonID]->set_state(Button::State::NORMAL);

				account.change_text("");
				password.change_text("");

				account.set_limit(TEXTFIELD_LIMIT);

				return Button::State::PRESSED;
			}
			case Buttons::BtNexonID:
			{
				nexon = true;

				buttons[Buttons::BtMapleID]->set_state(Button::State::NORMAL);

				account.change_text("");
				password.change_text("");
				
				account.set_limit(72);

				return Button::State::PRESSED;
			}
			default:
			{
				return Button::State::DISABLED;
			}
		}
	}

	Cursor::State UILogin::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// Textfield::draw(position) 把 position 叠加到构造期绝对 bounds 上，
		// 但 Textfield::send_cursor 直接对绝对 bounds 判命中。整窗随木框补偿
		// 平移后，这里必须减去同一补偿量，否则输入框点不中（按钮由
		// UIElement::send_cursor 的 bounds(position) 处理，无需修正）。
		Point<int16_t> field_cursor = cursorpos - position;

		if (Cursor::State new_state = account.send_cursor(field_cursor, clicked))
			return new_state;

		if (Cursor::State new_state = password.send_cursor(field_cursor, clicked))
			return new_state;

		return UIElement::send_cursor(clicked, cursorpos);
	}

	void UILogin::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (!pressed) return;
		if (escape) return;
		// v83 原生登录页没有任何软键盘入口：账号/密码靠 Textfield 自身接收键盘
		// 与 IME（见构造函数里的 set_accept_unicode）。历史上的 A/P → UISoftKey
		// 是 softkey 波次的临时接线（docs/features/beidou-v17-parity r177），
		// 会把两者劫持成 PIC 二级密码软键盘（密文最小 6 位、37 键 ASCII），
		// 既打不出中文也让「A/P/S/R」失去输入语义。此处整段移除。
		if (keycode == 'S' || keycode == 's' || keycode == KeyAction::Id::RETURN)
		{
			login();
		}
		else if (keycode == 'R' || keycode == 'r')
		{
			auto ui = UI::get().get_element<UIRegion>();
			if (!ui) ui = UI::get().emplace<UIRegion>();
			else if (!ui->is_active()) ui->makeactive();
		}
	}

	UIElement::Type UILogin::get_type() const
	{
		return TYPE;
	}
}
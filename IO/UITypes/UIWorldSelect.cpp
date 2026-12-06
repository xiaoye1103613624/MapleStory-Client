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
////////////////////////////////////////////////////////////////////////////////
#include "UIWorldSelect.h"

#include "UILogin.h"
#include "UILoginNotice.h"
#include "UINotice.h"
#include "UISoftKey.h"

#include "../../Util/Locale.h"
#include "../../Util/LoginSkinAssets.h"
#include "UILoginWait.h"
#include "UIRegion.h"
#include "UIRecommendWorld.h"

#include "../UI.h"

#include "../LoginBackground.h"

#include "../Components/MapleButton.h"
#include "../Components/TwoSpriteButton.h"
#include "../Components/LocalTwoSpriteButton.h"

#include "../../Graphics/Texture.h"
#include "../../Audio/Audio.h"
#include "../../Util/Randomizer.h"
#include "../../Constants.h"

#include <cmath>

#include "../../Net/Packets/LoginPackets.h"
#include "../../Net/Packets/SelectCharPackets.h"
#include "../../Net/Session.h"

#include "../../Graphics/Geometry.h"
#include "../../Graphics/LocalPngTexture.h"
#include "../../Graphics/SpecialText.h"
#include "../../Graphics/Text.h"

// 卷轴展开动画用 Range<int16_t> 做底板源裁剪。
#include "../../Template/Range.h"

#include <algorithm>
#include <iostream>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	// 版式依据：gms083 IDA ?DrawWorldItems@CUIWorldSelect@@QAEXXZ (0x624e13)。
	// 世界列表为横向一行条幅：最多 30 槽，x 步进 27px；按钮节点为
	// UI/Login.img/WorldSelect/BtWorld/[worldId]，未开放的大区用 BtWorld/e 占位，
	// 世界名图为 WorldSelect/world/[worldId]，大区提示图标为 Login.img/WorldNotice/[worldId]。
	static constexpr int16_t WS_SLOT_STEP_X = 27;
	static constexpr int16_t WS_SLOT_COUNT = 30;

	// 世界按钮槽上限直接取自 UIWorldSelect::WORLD_BUTTON_COUNT
	// （Buttons 枚举的 BtChannel0 / BtGoWorld 均由它推导），不再单独写死数字，避免两处脱钩。
	static constexpr uint16_t WS_MAX_WORLDS = UIWorldSelect::WORLD_BUTTON_COUNT;

	// 越界告警限频标记：每类、每 id 在进程内只告警一次。
	// 世界数与 id 均由服务端下发，异常或恶意服务端可能持续触发，故不可无条件打印。
	static bool WS_BOUNDS_WARNED_WORLD[256] = { false };
	static bool WS_BOUNDS_WARNED_CHANNEL[256] = { false };

	/// <summary>
	/// 记录一次「按钮索引越界」告警（限频：同类同 id 只报一次）。
	/// 定级 WARN：属「服务端下发数据超出客户端容量」的可审计异常事件，
	/// 需在正式环境保留，便于定位服务端配置与客户端版本不匹配的问题。
	/// </summary>
	static void warn_button_index_out_of_range(bool* warned, uint16_t index, const char* kind, uint16_t limit)
	{
		if (index < 256)
		{
			if (warned[index])
				return;

			warned[index] = true;
		}

		// Log text stays ASCII for console readability; Chinese notes live in comments.
		std::cerr << "[UIWorldSelect][WARN] " << kind << " index=" << index
			<< " exceeds client button capacity " << limit << "; operation ignored. "
			<< "(server data does not match client capacity)" << std::endl;
	}

	/// <summary>
	/// 记录一次「服务端下发的频道数超出客户端容量」告警（进程内只报一次）。
	/// 与「索引越界」区分开，语义更明确：整段多余频道都会被忽略。
	/// </summary>
	static void warn_channel_count_out_of_range(uint16_t count)
	{
		static bool warned = false;

		if (warned)
			return;

		warned = true;

		std::cerr << "[UIWorldSelect][WARN] server channel count=" << count
			<< " exceeds client capacity " << UIWorldSelect::CHANNEL_CAPACITY
			<< "; extra channels ignored (only the first "
			<< UIWorldSelect::CHANNEL_CAPACITY << " take effect; UI pages of "
			<< UIWorldSelect::CHANNEL_PAGE_SIZE << ")." << std::endl;
	}

	// 频道面板 chBackgrn 尺寸 449x233（绘制原点在中心）。
	static constexpr int16_t CH_PANEL_W = 449;
	static constexpr int16_t CH_PANEL_H = 233;

	// [192 整链] 帧节点辅助：083 的 normal 直接是 canvas；192 的 normal 下挂 "0" 子帧，多包一层。
	static nl::node ws_frame(nl::node n)
	{
		if (!n) return n;
		if (LoginSkinAssets::use_192() && n["0"]) return n["0"];
		return n;
	}

	// ---- Angel 083 权威锚点（2026-11-12；废弃 BeiDou 截图 / signboard 经验 Δ）----
	// CUIWorldSelect ctor 0x6246CE：CreateDlg(-140,-804,400,100)。
	// m08208 ②：木牌行/旗标经两端 x 互相关定为已对齐
	// （WORLD_PLANK_ROW NCC 0.8704@shift=0、FLAG_SPRITES 0.9873@shift=0），
	// 本常量保持 Angel 083 权威 -140 不动；偏左项实测只有频道格
	// （CHANNEL_GRID NCC 0.4977@shift=-13），由 channel_cell_offset 单独 +13/+1。
	static constexpr Point<int16_t> WS_WORLD_DLG_MAP(-140, -804);
	// CUIChannelSelect ctor 0x628501：窗位 (-176,-688)，448×253。
	static constexpr Point<int16_t> WS_CHANNEL_WND_MAP(-176, -688);
	// 卷轴展开 0x629348：子层局部 (-38,-141)。
	static constexpr Point<int16_t> WS_SCROLL_LOCAL(-38, -141);
	// BtGoWorld OnCreate 0x628702：控件 (320,217) 相对频道窗左上。
	static constexpr Point<int16_t> WS_GOWORLD_WND(320, 217);

	// LoginBackground 不可用时的兜底（屏幕空间）。
	static constexpr int16_t WS_BANNER_FALLBACK_Y = 111;
	static constexpr int16_t CH_PANEL_TOP_GAP = 34;

	// 选中后频道面板轻微 Y 滑入；过大易与 Angel 窗位观感冲突。
	static constexpr int16_t CH_SLIDE_DIST = 24;
	static constexpr float CH_SLIDE_MS = 180.0f;
	static constexpr float CH_EXPAND_MS = 220.0f;

	// 选中世界后 world/[id]（图标+名）相对 chBackgrn 中心。
	// 【2026-11-16 右移】旧值 -222 让名牌左缘≈panel_c.x-222≈439，整体压在公告板
	// （右缘≈472，WS_NOTICE_GAP=-36 使其越过面板左缘 36px）之内被遮挡；正确端
	// 截图（选中频道页.png 1280x720 逐像素）名牌左缘≈474、公告右缘≈472，即名牌
	// 自面板左缘内侧约 38px 起画。面板左缘=panel_c.x-224.5≈436，故 x=-186
	// （436+38≈474），y 不动（旧 y=-114 → 顶缘≈284，与目标≈282 仅差 2px）。
	static constexpr Point<int16_t> WS_WORLD_NAME_ON_PANEL(-186, -114);

	// BtGoWorld：窗内 TL → 相对面板中心。
	static constexpr Point<int16_t> WS_GOWORLD_OFF(
		static_cast<int16_t>(WS_GOWORLD_WND.x() - CH_PANEL_W / 2),
		static_cast<int16_t>(WS_GOWORLD_WND.y() - CH_PANEL_H / 2)
	);

	// 左侧侧栏对照原生截图（1280×720 实测，正确端截图
	// docs/features/beidou-v17-parity/notes/evidence/r20/correct_shots/选择频道页.png）：
	//   step/1（150×57，暗红带在精灵内 y=3..56）绘于 (0,33) → 可见带 y=36..85、x=0..145；
	//   BtViewChoice「查看世界地图」（99×35）(0,127)；BtViewAll「查看所有角色」（99×35）(0,377)；
	//   BtStart「回到首页」（98×34）(0,427)。第一钮与第二钮之间是大段留白（参考端如此），
	//   结束游戏独立左上角 (8,8)。侧栏贴屏幕左缘（x=0）。
	static constexpr int16_t WS_SIDEBAR_X = 0;
	static constexpr int16_t WS_SIDEBAR_STEP_Y = 33;	// step「选择频道」
	static constexpr int16_t WS_SIDEBAR_Y0 = 127;		// BtViewChoice
	static constexpr int16_t WS_SIDEBAR_Y1 = 377;		// BtViewAll
	static constexpr int16_t WS_SIDEBAR_Y2 = 427;		// BtStart
	// WS_EXIT_POS(8,8) 已删：正确端登录链路无「结束游戏」木牌（m08836 实测），
	// Common/BtExit 是进图后页面组件；ESC→退出确认走 id 分发不需按钮实例。

	// 公告板（Login.img/WorldNotice/BalloonForLoginProcess 九宫，静止外框 192x74）
	// 相对频道面板的定位。面板 chBackgrn(449x233) 左缘 x≈436、顶缘 y≈282。
	// 公式 notice_x = panel_topleft.x - world_notice.width() - WS_NOTICE_GAP，
	// 且 nw 角渲染左缘 = notice_x（见 ChatBalloon::draw，nw origin(22,40) 抵消 cl）。
	// 【真角件定标】orange-wz 真 nw/ne/se 模板在两端帧 alpha-NCC
	// （ui_r3/real_corners_settle.json）：TARGET nw@280 ne@450 se@352，
	// OURS(v1: box_w=184/GAP=-33) nw@285 ne@447 se@344。
	// span=ne_left-nw_left=box_w-22：OURS 184-22=162 自洽，TARGET 170 ⇒ box_w=192。
	// 代入 280=436-192-GAP ⇒ GAP=-36。此时 ne_left=280+192-22=450、框右缘=472，
	// 与目标真角件三锚全中。
	// 【196/-40 已证伪】只用左半部 title/nw 两锚反推会过拟合，右缘推到 476 过冲 4px。
	// Y 不整体移：框顶 T297/O296、nw 角 T296/O295 均已对齐；标题偏上 12px 是
	// ChatBalloon::draw 的 title_y 内部偏移（已修 top+18）。框底/se 尚有约 8px
	// 残差（TARGET se@352 vs OURS@344），因 box_h 增大经正文居中公式会把本已偏低的
	// 正文再下推、且正文像素判据噪声大，本轮不动垂直几何，残差如实披露。
	// 【旧值 -48 被实机证伪】旧版框宽按自适应 tile 铺行算出 ≈135，代入同公式后
	// 板被推入面板内部遮挡频道列表；旧注释还把右缘量到红圈 481 上（199 宽系误测）。
	static constexpr int16_t WS_NOTICE_GAP = -36;

	// 频道按钮/负载条在频道面板内的网格偏移。
	static Point<int16_t> channel_cell_offset(uint16_t i)
	{
		constexpr int16_t COLS = 4;
		constexpr int16_t CELL_W = 94;   // 亚像素 NCC 实测参照帧列 step=94（原 100→96→94）
		constexpr int16_t CELL_H = 32;   // 实测参照帧行 step=32（原 34，每行漂 2px）

		div_t d = std::div(static_cast<int>(i), static_cast<int>(COLS));

		// m08208 ②：channel/0 模板 NCC TARGET@(659,369) vs OURS@(646,368)，
		// 目标首格 (471,337) vs 本端 (458,336) => +13/+1。Gauge/红圈/次页标签
		// 覆盖均走本函数，联动收敛；panel_topleft=(436,280) 保持不变。
		return Point<int16_t>(35 + CELL_W * d.rem, 57 + CELL_H * d.quot);
	}

	// 负载条（chgauge 73x9 彩虹条）相对单元格原点的落点：负载槽烘焙在单元
	// 位图 channel/N/normal (92x30) 的 (6..80, 18..26)，条 73x9 居中放入
	// ⇒ (+7,+18)。旧实现画在原点 (0,0)，彩虹条盖住 CH.N 标签
	// （选中频道页.png 逐像素取证 2026-11-02）。
	static constexpr Point<int16_t> CH_GAUGE_OFFSET(7, 18);

	// 频道翻页箭头（alert/BtArrowL/R，28x30，origin(0,0)）相对面板左上。
	// 旧值 (12, CH_PANEL_H-28)=(12,205) 把 PREV/NEXT 画进第 5 行 CH.17
	// 格子 (458..550, 464..494) 的负载条 (465..538, 482..491)：真机
	// channel20_pixel_audit.json 记 CH.17 gauge_band_mean_abs=16.1，
	// 而同排 CH.18/19/20 只有 10.2x，差 5.9 全是按钮遮挡。
	// 新落点 y=217（绝对 497）在第 5 行格子底缘 494 之下、x=210（绝对 646）
	// 在 GoWorld(756..915) 左侧，两块箭头 646..714/497..527 不压任何
	// 原生格子、负载条、红圈、公告或进入按钮。30/60 频道才由 refresh
	// 激活；20 频道态不画，仍与目标帧逐像素一致（扩展 UI 如实披露）。
	static constexpr Point<int16_t> CH_PAGER_OFF(210, 217);

	// 选中频道红圈（chSelect 末帧 59x33）相对单元格原点的落点 (-2,-9)。
	// 依据（选中频道页.png 逐像素定标 2026-11-02）：
	//   · CH.1 文字核在单元位图内 x10..27/y5..11，与参照图 x481..498/y342..348
	//     逐行吻合（7 行全对齐）⇒ 参照图中单元格原点 (471,337)；
	//   · 末帧红弧 bbox 帧内 x1..58/y0..31，参照图 x470..520/y328..359
	//     ⇒ 帧左上 (469,328) = 单元格原点 + (-2,-9)。
	// 【origin 三源矛盾，get_origin() 补偿必须保留】打包 UI.wz（MapleLib dump）
	// 无 origin 节点、.nxcache/UI.nx 给 (29,16)，而游戏实际读取的
	// Data/UI/Login.img 实测为 (12,16)（实机渲染反推：draw=(cell-2,-9) 时弧
	// 左/上/下边 439/330/361 与右缘被光标手套 480+ 遮挡全部吻合）。像素级
	// 结论一律以 Data 运行时数据为准（R1/R2），故绘制参数须加回 get_origin()
	// 抵消纹理 origin，使渲染左上恰好落在单元格原点 + (-2,-9) + 逐帧居中。
	// 旧硬编码 (2,-9) 的 Y 对、X 差 4px，后被整体移除，残余 (+2,+9) 偏差。
	static constexpr Point<int16_t> CH_SELECT_CIRCLE_OFFSET(-2, -9);

	UIWorldSelect::UIWorldSelect() : UIElement(
			Point<int16_t>(0, 0),
			Point<int16_t>(
				Constants::Constants::get().get_viewwidth(),
				Constants::Constants::get().get_viewheight()
			)
		), worldcount(0), world_selected(false), channel_slide(1.0f), notice_slide(1.0f),
		scroll_playing(false), scroll_has_anim(false), world_status(0), status_notified_world(-1)
	{
		std::string version_text = Configuration::get().get_version();
		version = Text(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::BLACK, "Ver. " + version_text);
		version_pos = LoginSkinAssets::ui_node("Login.img")["Common"]["version"]["pos"];
		if (!version_pos.x() && !version_pos.y())
			version_pos = Point<int16_t>(1061, 9);

		int16_t vieww = Constants::Constants::get().get_viewwidth();
		int16_t viewh = Constants::Constants::get().get_viewheight();

		// 背景由 LoginBackground 统一绘制（地图 + 外框），这里走 step=1 的大区选择视角。
		bool bg_managed = LoginBackground::get().available();

		if (bg_managed)
			LoginBackground::get().set_step(1);

		Point<int16_t> viewpos = bg_managed
			? LoginBackground::get().get_target_viewpos()
			: Point<int16_t>(vieww / 2, viewh / 2);

		int16_t slotline_w = static_cast<int16_t>(WS_SLOT_STEP_X * WS_MAX_WORLDS);

		if (bg_managed)
		{
			// Angel：世界条 / 频道窗均为登录画布坐标（bScreenCoord=0），
			// 屏幕落点 = viewpos + CreateDlg/CreateFadeWnd 左上。
			// MapLogin signboard 仅作 LoginBackground 装饰，不参与 UI 锚点。
			worldsrc_pos = viewpos + WS_WORLD_DLG_MAP;
			const Point<int16_t> channel_wnd_tl = viewpos + WS_CHANNEL_WND_MAP;
			channelsrc_pos = channel_wnd_tl + Point<int16_t>(
				static_cast<int16_t>(CH_PANEL_W / 2),
				static_cast<int16_t>(CH_PANEL_H / 2)
			);
		}
		else
		{
			worldsrc_pos = Point<int16_t>(
				static_cast<int16_t>((vieww - slotline_w) / 2),
				WS_BANNER_FALLBACK_Y
			);
			channelsrc_pos = Point<int16_t>(
				static_cast<int16_t>((vieww - CH_PANEL_W) / 2),
				static_cast<int16_t>(WS_BANNER_FALLBACK_Y + CH_PANEL_TOP_GAP + CH_PANEL_H / 2)
			);
		}

		worldid = Setting<DefaultWorld>::get().load();
		channelid = Setting<DefaultChannel>::get().load();

		nl::node Login = LoginSkinAssets::ui_node("Login.img");
		nl::node Common = Login["Common"];
		nl::node WorldSelect = Login["WorldSelect"];

		// [192 整链] 192 模式世界页节点体系与 083 不同层，做受控映射：
		//   083 worldsrc=BtWorld/<id>  ← 192 BtWorld/release 下 button:N（每个含 id 属性）
		//   083 channelsrc/channel/N   ← 192 BtChannel/button:N
		//   083 BtGoworld              ← 192 BtChannel/button:GoWorld
		// 世界名/频道底板在 192 无对应位图节点，保持空 Texture（不崩），由 LoginBackground 背景承托。
		const bool skin192 = LoginSkinAssets::use_192();
		nl::node ws_gateway = LoginSkinAssets::ui_node("Gateway.img");
		if (skin192)
		{
			worldsrc = WorldSelect["BtWorld"]["release"];
			channelsrc = WorldSelect["BtChannel"];
			// 192 频道底板：Gateway.img/WorldSelect/backgrnd2（1024×768），挂到 Texture。
			if (nl::node bg192 = ws_gateway["WorldSelect"]["backgrnd2"])
				channels_background = Texture(bg192);
		}
		else
		{
			worldsrc = WorldSelect["BtWorld"];
			channelsrc = WorldSelect["channel"];
		}
		worldnamesrc = WorldSelect["world"];  // 192 无此节点，取空（world_textures 空）

		// 禁止再挂静态 WorldSelect/scroll/0/0（双卷轴）。展开仅由 scroll_open
		// 播于 Angel 频道窗局部 (-38,-141)；地图 signboard 装饰不叠 UI 静态帧。

		// m08208 追加：正确端「选择频道页.png」左上角 (9..160,8..36) darkfrac=0.032
		// —— 原生登录链路（登录/频道/选角/建角）都无「结束游戏」木牌；它是进图后
		// 页面专属组件（进入游戏页等 in-game 帧 frac≈0.59）。此牌原钉 (8,8) 系
		// :163 旧注释错引截图，实测证伪后移除绘制；ESC→退出确认走
		// button_pressed(BtExit) 的 id 分发，不依赖按钮实例，键位行为保留。
		nl::node goworld_node = skin192 ? WorldSelect["BtChannel"]["button:GoWorld"]
		                                : WorldSelect["BtGoworld"];
		buttons[Buttons::BtGoWorld] = std::make_unique<MapleButton>(
			goworld_node,
			channelsrc_pos + WS_GOWORLD_OFF
		);
		buttons[Buttons::BtGoWorld]->set_active(false);

		// 频道翻页：复用 WorldSelect/alert 的 BtArrowL/R（与 UIRecommendWorld 同源）。
		// 落点：频道板底缘内侧；无资源时仍建空槽，refresh 时保持 inactive。
		{
			nl::node alert = WorldSelect["alert"];
			Point<int16_t> page_base = channelsrc_pos
				- Point<int16_t>(CH_PANEL_W / 2, CH_PANEL_H / 2)
				+ CH_PAGER_OFF;
			if (alert["BtArrowL"])
				buttons[Buttons::BtChPagePrev] = std::make_unique<MapleButton>(
					alert["BtArrowL"], page_base);
			else
				buttons[Buttons::BtChPagePrev] = std::make_unique<MapleButton>(
					WorldSelect["BtGoworld"], page_base);
			if (alert["BtArrowR"])
				buttons[Buttons::BtChPageNext] = std::make_unique<MapleButton>(
					alert["BtArrowR"], page_base + Point<int16_t>(40, 0));
			else
				buttons[Buttons::BtChPageNext] = std::make_unique<MapleButton>(
					WorldSelect["BtGoworld"], page_base + Point<int16_t>(40, 0));
			buttons[Buttons::BtChPagePrev]->set_active(false);
			buttons[Buttons::BtChPageNext]->set_active(false);
		}

		// 左侧侧栏：step 装饰 + 地图/全角色 stub + 回到首页（坐标见上方实测注释）。
		step_channel = Sprite(Common["step"]["1"], Point<int16_t>(WS_SIDEBAR_X, WS_SIDEBAR_STEP_Y));

		buttons[Buttons::BtViewChoice] = std::make_unique<MapleButton>(
			WorldSelect["BtViewChoice"],
			Point<int16_t>(WS_SIDEBAR_X, WS_SIDEBAR_Y0)
		);

		// 【2026-11-16 资产去重】orange-wz 核验运行时 Login.img/WorldSelect 证实
		// BtViewAll/normal/0 与 BtViewChoice/normal/0 的 PNG 逐字节完全相同（均为
		// 「查看世界地图」99x35），直接用真资产会让侧栏出现两块同文案木牌。
		// 改用参考端裁出的真「查看所有角色」PNG（UICharSelect/UIRaceSelect 已用），
		// 缺失时回退原 img，保证不崩且维持既有兜底语义。
		LocalPngTexture ws_btva_normal;
		LocalPngTexture ws_btva_pressed;
		constexpr size_t WS_ATLAS_BTVA = 0x57534254ull;	// 'WSBT'
		bool ws_btva_ok = ws_btva_normal.load(WS_ATLAS_BTVA, {
			"UI/Creation/BtViewAll_normal.png",
			"docs/features/login-flow-ui-ida-align/resources/creation/BtViewAll_normal.png" })
			&& ws_btva_pressed.load(WS_ATLAS_BTVA + 1, {
			"UI/Creation/BtViewAll_pressed.png",
			"docs/features/login-flow-ui-ida-align/resources/creation/BtViewAll_pressed.png" });

		if (ws_btva_ok)
			buttons[Buttons::BtViewAll] = std::make_unique<LocalTwoSpriteButton>(
				std::move(ws_btva_normal), std::move(ws_btva_pressed),
				Point<int16_t>(WS_SIDEBAR_X, WS_SIDEBAR_Y1));
		else
			buttons[Buttons::BtViewAll] = std::make_unique<MapleButton>(
				WorldSelect["BtViewAll"],
				Point<int16_t>(WS_SIDEBAR_X, WS_SIDEBAR_Y1)
			);

		buttons[Buttons::BtStart] = std::make_unique<MapleButton>(
			Common["BtStart"],
			Point<int16_t>(WS_SIDEBAR_X, WS_SIDEBAR_Y2)
		);

		if (!skin192)
			channels_background = WorldSelect["chBackgrn"];
		// m08208 ③④：orange-wz 真节点 WorldSelect/scroll/0/3 = 513x401「卷轴打开态」
		// （顶部木轴 + 羊皮纸主体 + 底部卷起木轴）。目标帧全帧 alpha-NCC=0.7546@
		// (398,139)（ui_r4/measure_r4_scroll_full.json）。播完常驻此帧即补上底部卷起
		// 羊皮纸 UI 与「到选择的世界去」按钮下背景，且保持卷轴为打开态。
		if (!skin192)
			channels_scroll_open = WorldSelect["scroll"]["0"]["3"];

		for (uint16_t i = 0; i < Buttons::BtGoWorld - Buttons::BtChannel0; i++)
		{
			std::string channel = std::to_string(i);
			nl::node ch_normal = skin192 ? channelsrc["button:" + channel]["normal"]
			                             : channelsrc[channel]["normal"];
			buttons[Buttons::BtChannel0 + i] = std::make_unique<TwoSpriteButton>(
				ws_frame(ch_normal),
				ws_frame(ch_normal),
				channelsrc_pos - Point<int16_t>(CH_PANEL_W / 2, CH_PANEL_H / 2) + channel_cell_offset(i)
			);
			buttons[Buttons::BtChannel0 + i]->set_active(false);

			// maximum = 条宽；update 传入 0..1 负载比例（见 change_world）。
			Texture gauge_tex(channelsrc[skin192 ? "gauge" : "chgauge"]);
			channel_gauge[i] = Gauge(
				Gauge::Type::WORLDSELECT,
				gauge_tex,
				std::max<int16_t>(1, gauge_tex.width()),
				0.0f
			);
		}

		// 选中频道红圈动画（参考端在选中频道 CH.N 标签上画红圈圈选）。
		// chSelect 是循环动画，手动帧播放并定格末帧（完全展开的红圈）。
		if (nl::node chsel = channelsrc["chSelect"])
		{
			for (const nl::node& f : chsel)
			{
				Frame frame(f);

				if (frame.get_dimensions().x() > 0)
					ch_select_frames.push_back(frame);
			}
		}

		// 不预创建 BtWorld/e 空木牌：Map Obj signboard 已有空挂板，
		// 15 个 active 的 e 会盖住真实世界牌，观感就是「木牌全空」。
		// 世界列表到达后由 draw_world() 按实际条目创建。
		// [192 整链] 空牌源：083 用 BtWorld/e；192 无 e，用 release/button:0 作占位。
		nl::node world_empty = skin192 ? worldsrc["button:0"] : worldsrc["e"];
		// 2026-12-04：空牌必须取 ["0"] 帧（ws_frame 在083模式不下探，传父canvas画不出）。
		for (uint8_t i = 0; i < WS_MAX_WORLDS; i++)
		{
			buttons[Buttons::BtWorld0 + i] = std::make_unique<TwoSpriteButton>(
				ws_frame(world_empty["normal"]["0"]),
				ws_frame(world_empty["mouseOver"]["0"]),
				worldsrc_pos + Point<int16_t>(static_cast<int16_t>(WS_SLOT_STEP_X * i), 0)
			);
			buttons[Buttons::BtWorld0 + i]->set_active(false);
		}

		chatballoon.change_text(Locale::text("worldselect.hint_select_world"));

		// BeiDou：左侧已有「公告」气球，勿再初始化提示气泡（避免双提示框）。
		if (LoginBackground::get().available())
			chatballoon.change_text("");

		for (size_t i = 1; i <= FLAG_SIZE; i++)
			flag_sprites.emplace_back(Login["WorldNotice"][i]);

		if (Configuration::get().get_auto_login())
		{
			uint8_t world = Configuration::get().get_auto_world();
			uint8_t channel = Configuration::get().get_auto_channel();

			Configuration::get().set_worldid(world);
			Configuration::get().set_channelid(channel);

			UI::get().emplace<UILoginWait>();

			auto loginwait = UI::get().get_element<UILoginWait>();

			if (loginwait && loginwait->is_active())
			{
				// 与手工路径（点世界→进频道）一致：下发的是「槽位 → 真实世界 id」
				// 映射后的 id，而不是配置里的原始槽位值。
				const uint16_t worldid = get_worldbyid(world);

				CharlistRequestPacket(worldid, channel).dispatch();
			}
		}
	}

	Point<int16_t> UIWorldSelect::channel_panel_center() const
	{
		return channelsrc_pos;
	}

	Point<int16_t> UIWorldSelect::channel_panel_visual_center() const
	{
		// t=0: panel sits CH_SLIDE_DIST above rest; t=1: at rest.
		// 用 lround 消抖：旧的 static_cast 截断会在相邻帧在 N/N+1 间跳，
		// 再叠加每帧 layout_channel_controls，羊皮纸就「抖」。
		const int16_t dy = static_cast<int16_t>(
			std::lround(static_cast<double>(1.0f - channel_slide) * static_cast<double>(-CH_SLIDE_DIST)));
		return channelsrc_pos + Point<int16_t>(0, dy);
	}

	void UIWorldSelect::layout_channel_controls(Point<int16_t> panel_center)
	{
		Point<int16_t> panel_topleft = panel_center - Point<int16_t>(CH_PANEL_W / 2, CH_PANEL_H / 2);

		if (Button* go = buttons[Buttons::BtGoWorld].get())
			go->set_position(panel_center + WS_GOWORLD_OFF);

		for (uint16_t i = 0; i < CHANNEL_BUTTON_COUNT; i++)
		{
			if (Button* ch = get_channel_button(i))
				ch->set_position(panel_topleft + channel_cell_offset(i));
		}

		const Point<int16_t> page_pos = panel_topleft + CH_PAGER_OFF;
		if (auto it = buttons.find(Buttons::BtChPagePrev); it != buttons.end() && it->second)
			it->second->set_position(page_pos);
		if (auto it = buttons.find(Buttons::BtChPageNext); it != buttons.end() && it->second)
			it->second->set_position(page_pos + Point<int16_t>(40, 0));
	}

	void UIWorldSelect::update()
	{
		UIElement::update();

		// 卷轴展开：0→1，完成后激活频道/进入按钮。
		if (world_selected && panel_expand < 1.0f)
		{
			panel_expand += static_cast<float>(Constants::TIMESTEP) / CH_EXPAND_MS;

			if (panel_expand >= 1.0f)
			{
				panel_expand = 1.0f;
				activate_panel_controls();
			}
		}

		if (world_selected && channel_slide < 1.0f)
		{
			channel_slide += static_cast<float>(Constants::TIMESTEP) / CH_SLIDE_MS;

			if (channel_slide > 1.0f)
				channel_slide = 1.0f;

			// 仅当像素级 dy 变化时才重排按钮，避免同像素内反复 set_position 抖。
			const Point<int16_t> visual = channel_panel_visual_center();
			static Point<int16_t> last_visual(0, 0);
			static bool have_last = false;

			if (!have_last || visual != last_visual)
			{
				layout_channel_controls(visual);
				last_visual = visual;
				have_last = true;
			}
		}

		// 公告展开与频道滑入同拍。
		if (world_selected && notice_slide < 1.0f)
		{
			notice_slide += static_cast<float>(Constants::TIMESTEP) / CH_SLIDE_MS;

			if (notice_slide > 1.0f)
				notice_slide = 1.0f;
		}

		if (scroll_playing)
		{
			if (scroll_open.update())
			{
				// 播完一轮后定格为静态频道底板，避免 rewind 闪回首帧。
				scroll_playing = false;
			}
		}

		// 选中频道红圈动画推进；播完定格末帧（圈选静态停留在选中频道上）。
		if (ch_select_playing)
		{
			ch_select_elapsed = static_cast<uint16_t>(ch_select_elapsed + Constants::TIMESTEP);

			while (ch_select_playing)
			{
				uint16_t delay = ch_select_frames[static_cast<size_t>(ch_select_frame)].get_delay();

				if (ch_select_elapsed < delay)
					break;

				ch_select_elapsed = static_cast<uint16_t>(ch_select_elapsed - delay);
				ch_select_frame++;

				if (ch_select_frame >= static_cast<int16_t>(ch_select_frames.size()))
				{
					ch_select_frame = static_cast<int16_t>(ch_select_frames.size() - 1);
					ch_select_playing = false;
					break;
				}
			}
		}
	}

	uint16_t UIWorldSelect::channel_page_base() const
	{
		return static_cast<uint16_t>(channel_page) * CHANNEL_PAGE_SIZE;
	}

	uint16_t UIWorldSelect::channel_page_visible() const
	{
		const uint16_t base = channel_page_base();

		if (pending_channel_limit <= base)
			return 0;

		return static_cast<uint16_t>(
			std::min<uint16_t>(CHANNEL_PAGE_SIZE, pending_channel_limit - base));
	}

	void UIWorldSelect::set_channel_page(uint8_t page)
	{
		const uint16_t pages = pending_channel_limit == 0
			? 1U
			: static_cast<uint16_t>((pending_channel_limit + CHANNEL_PAGE_SIZE - 1) / CHANNEL_PAGE_SIZE);
		const uint8_t max_page = static_cast<uint8_t>(pages > 0 ? pages - 1 : 0);

		if (page > max_page)
			page = max_page;

		channel_page = page;
		refresh_channel_page();
	}

	void UIWorldSelect::refresh_channel_page()
	{
		const uint16_t base = channel_page_base();
		const uint16_t visible = channel_page_visible();

		for (uint16_t i = 0; i < CHANNEL_BUTTON_COUNT; ++i)
		{
			if (Button* channel_btn = get_channel_button(i))
			{
				const bool on = i < visible;
				channel_btn->set_active(on);

				if (!on)
				{
					channel_btn->set_state(Button::State::NORMAL);
					continue;
				}

				const uint16_t logical = static_cast<uint16_t>(base + i);
				if (channelid != 0xFF && channelid == logical)
					channel_btn->set_state(Button::State::PRESSED);
				else
					channel_btn->set_state(Button::State::NORMAL);

				if (logical < channel_loads.size())
				{
					float load = static_cast<float>(channel_loads[logical])
						/ static_cast<float>(CHANNEL_LOAD);
					if (load < 0.0f) load = 0.0f;
					if (load > 1.0f) load = 1.0f;
					channel_gauge[i].update(load);
				}
			}
		}

		const bool multi = pending_channel_limit > CHANNEL_PAGE_SIZE;
		if (auto it = buttons.find(Buttons::BtChPagePrev); it != buttons.end() && it->second)
		{
			it->second->set_active(multi);
			it->second->set_state(channel_page > 0 ? Button::State::NORMAL : Button::State::DISABLED);
		}
		if (auto it = buttons.find(Buttons::BtChPageNext); it != buttons.end() && it->second)
		{
			const uint16_t pages = pending_channel_limit == 0
				? 1U
				: static_cast<uint16_t>((pending_channel_limit + CHANNEL_PAGE_SIZE - 1) / CHANNEL_PAGE_SIZE);
			it->second->set_active(multi);
			it->second->set_state(
				channel_page + 1 < pages ? Button::State::NORMAL : Button::State::DISABLED);
		}

		if (auto it = buttons.find(Buttons::BtGoWorld); it != buttons.end() && it->second)
			it->second->set_active(true);

		LOG(LOG_DEBUG, "[WorldSelect] channel page=" << static_cast<int>(channel_page)
			<< " visible=" << visible << " total=" << pending_channel_limit);
	}

	void UIWorldSelect::activate_panel_controls()
	{
		// 展开完成后才让频道按钮可点：展开过程中板还没铺开，按钮悬空可点会很违和。
		refresh_channel_page();
	}

	void UIWorldSelect::draw(float alpha) const
	{
		UIElement::draw_sprites(alpha);

		step_channel.draw(position, alpha);

		for (size_t i = 0; i < worlds.size(); i++)
		{
			World world = worlds[i];

			if (world.flag > 0 && world.flag <= FLAG_SIZE)
				flag_sprites[world.flag - 1].draw(
					position + worldsrc_pos + Point<int16_t>(static_cast<int16_t>(WS_SLOT_STEP_X * i) + 5, 0),
					alpha
				);
		}

		Point<int16_t> panel_c = channel_panel_visual_center();

		if (world_selected)
		{
			if (scroll_playing && scroll_has_anim)
			{
				// Angel 0x629348：卷轴子层相对频道窗左上 (-38,-141)。
				// 窗左上 = panel_c - (CH_PANEL_W/2, CH_PANEL_H/2)；随 channel_slide 同移。
				const Point<int16_t> scroll_tl =
					panel_c - Point<int16_t>(CH_PANEL_W / 2, CH_PANEL_H / 2) + WS_SCROLL_LOCAL;
				scroll_open.draw(position + scroll_tl, alpha);
			}
			else if (channels_scroll_open.is_valid())
			{
				// m08208 ③④：真帧 scroll/0/3 打开态在目标帧 alpha-NCC=0.7546@(398,139)。
				// 选中世界动画播完后常驻此帧（不再切回 chBackgrn 平板），落点与展开
				// 动画共用同一 scroll_tl；稳态 panel_expand=1 => 整帧绘制，无跳变。
				const Point<int16_t> scroll_tl =
					panel_c - Point<int16_t>(CH_PANEL_W / 2, CH_PANEL_H / 2) + WS_SCROLL_LOCAL;
				const int16_t full_h = channels_scroll_open.get_dimensions().y();
				int16_t reveal = static_cast<int16_t>(full_h * panel_expand);

				if (reveal < 1)
					reveal = 1;

				if (reveal < full_h)
					channels_scroll_open.draw(
						DrawArgument(position + scroll_tl),
						Range<int16_t>(0, static_cast<int16_t>(full_h - reveal))
					);
				else
					channels_scroll_open.draw(position + scroll_tl);
			}
			else
			{
				// 无 scroll/0/3 资源时保留原 chBackgrn 纵向揭示，保证不崩、不黑屏。
				const int16_t full_h = channels_background.get_dimensions().y();
				int16_t reveal = static_cast<int16_t>(full_h * panel_expand);

				if (reveal < 1)
					reveal = 1;

				if (reveal < full_h)
					channels_background.draw(
						DrawArgument(position + panel_c),
						Range<int16_t>(0, static_cast<int16_t>(full_h - reveal))
					);
				else
					channels_background.draw(position + panel_c);
			}
		}

		UIElement::draw_buttons(alpha);

		if (world_selected && worldid < worlds.size())
		{
			World selectedWorld = worlds[worldid];
			const uint16_t page_vis = channel_page_visible();
			const uint16_t page_base = channel_page_base();

			// 内容随展开进度淡入：板没铺开前不画世界名/负载条/公告。
			// 注意：draw(alpha) 的 alpha 是帧间插值系数（每帧 0→1 往复），
			// 绝不能当不透明度乘进来——否则世界名条每帧透明度都不同，
			// 表现为「蓝蜗牛一直闪烁」（用户实测 GIF 反馈）。
			const float panel_a = panel_expand < 0.0f ? 0.0f : (panel_expand > 1.0f ? 1.0f : panel_expand);
			const float content_alpha = panel_a;

			if (content_alpha > 0.0f)
			{
				Texture world_name(worldnamesrc[std::to_string(selectedWorld.id)]);
				world_name.draw(DrawArgument(position + panel_c + WS_WORLD_NAME_ON_PANEL, content_alpha));

				Point<int16_t> panel_topleft = panel_c - Point<int16_t>(CH_PANEL_W / 2, CH_PANEL_H / 2);

				// 第 2/3 页复用 WZ 的 channel/0..19 按钮贴图；这些贴图左上角烘焙了
				// CH.1..CH.20，若直接复用会把逻辑频道 CH.21..CH.60 显示成旧标签。
				// 用 WZ 标签区实测底色 (238,204,153) 盖掉 40×15，再叠 A11B 描边字。
				// 第 1 页保持原生烘焙标签不动，避免破坏已验收的 20 格 NCC。
				if (page_base != 0 && page_vis > 0)
				{
					const ColorBox label_mask(
						40, 15,
						Color(238.0f / 255.0f, 204.0f / 255.0f, 153.0f / 255.0f, 1.0f),
						1.0f
					);
					OutlinedText label(
						Text::Font::A11B,
						Text::Alignment::LEFT,
						Color::Name::CREAM,
						Color::Name::JAMBALAYA
					);

					for (uint16_t i = 0; i < page_vis; i++)
					{
						const uint16_t logical = static_cast<uint16_t>(page_base + i);
						const Point<int16_t> cell =
							position + panel_topleft + channel_cell_offset(i);

						label_mask.draw(DrawArgument(cell, content_alpha));
						label.change_text("CH." + std::to_string(logical + 1));

						const Point<int16_t> label_pos = cell + Point<int16_t>(
							8, label.y_for_ink_top(4));
						const DrawArgument label_args(label_pos, content_alpha);

						label.l.draw(DrawArgument(label_pos + Point<int16_t>(-1, 0), content_alpha));
						label.r.draw(DrawArgument(label_pos + Point<int16_t>(1, 0), content_alpha));
						label.t.draw(DrawArgument(label_pos + Point<int16_t>(0, -1), content_alpha));
						label.b.draw(DrawArgument(label_pos + Point<int16_t>(0, 1), content_alpha));
						label.inner.draw(label_args);
					}
				}

				for (uint16_t i = 0; i < page_vis; i++)
				{
					channel_gauge[i].draw(
						DrawArgument(
							position + panel_topleft
								+ channel_cell_offset(i) + CH_GAUGE_OFFSET,
							content_alpha
						)
					);
				}

				// 选中频道红圈圈选（channel/chSelect，播完定格末帧）。
				// 各帧以末帧几何中心为基准居中展开（帧位图裁到红弧紧贴边框，
				// 同左上落点会往右下生长；参照端圈绕 CH.N 标签中心收放），
				// 末帧落点 = 单元格原点 + CH_SELECT_CIRCLE_OFFSET（实测依据见常量注释）。
				// 必须加回 get_origin() 抵消纹理 origin（运行时 Data/UI/Login.img
				// 实测 (12,16)，三源不一致见常量注释），否则渲染会整体偏移 origin。
				// channelid 为逻辑频道；仅当前页内才画圈。
				if (channelid != 0xFF
					&& channelid >= page_base
					&& channelid < page_base + page_vis
					&& !ch_select_frames.empty())
				{
					const uint8_t slot = static_cast<uint8_t>(channelid - page_base);
					const Frame& circle = ch_select_frames[static_cast<size_t>(
						ch_select_playing ? ch_select_frame : ch_select_frames.size() - 1
					)];
					const Point<int16_t> last_dims = ch_select_frames.back().get_dimensions();
					const Point<int16_t> centering(
						static_cast<int16_t>((last_dims.x() - circle.get_dimensions().x()) / 2),
						static_cast<int16_t>((last_dims.y() - circle.get_dimensions().y()) / 2)
					);

					circle.draw(DrawArgument(
						position + panel_topleft + channel_cell_offset(slot)
							+ CH_SELECT_CIRCLE_OFFSET + centering + circle.get_origin(),
						content_alpha
					));
				}

				if (!world_notice.empty())
				{
					// 公告随 channel_slide 自上方滑入（与卷轴展开同步）。
					// LoginProcessNotice::draw 只接受坐标，无 alpha 通道，故不参与淡入。
					const int16_t notice_dy = static_cast<int16_t>((1.0f - notice_slide) * (-40));
					// 公告板：右缘越过面板左缘 36px（WS_NOTICE_GAP=-36，原生叠在面板前，
					// 且绘制顺序在本块——板右缘裁切 CH.1 红圈，与参考图一致）；
					// 顶缘 = panel_topleft.y + 15（选中频道页.png 实测 297-282=15）。
					const int16_t notice_x = static_cast<int16_t>(
						panel_c.x() - CH_PANEL_W / 2 - world_notice.width() - WS_NOTICE_GAP
					);
					const int16_t notice_y = static_cast<int16_t>(
						panel_c.y() - CH_PANEL_H / 2 + 15 + notice_dy
					);
					world_notice.draw(position + Point<int16_t>(notice_x, notice_y));
				}
			}
		}

		version.draw(version_pos - Point<int16_t>(0, 5));
		// BeiDou 用左侧「公告」气球；旧版英文 chatballoon 再画会变成两个提示框。
		if (!LoginBackground::get().available())
			chatballoon.draw(position + Point<int16_t>(747, 105));
	}

	Cursor::State UIWorldSelect::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		Point<int16_t> panel_c = channel_panel_visual_center();
		Point<int16_t> panel_topleft = panel_c - Point<int16_t>(CH_PANEL_W / 2, CH_PANEL_H / 2);

		// m08208：卷轴打开态 513x401 从 scroll_tl=(398,139) 覆盖到 (911,540)，完全
		// 包含 chBackgrn 面板 (436,280)..(885,513)；用它做命中框，点顶轴/底卷边
		// 不会误判为「面板外取消选中」。无资源时回退原面板矩形。
		const Point<int16_t> scroll_tl =
			panel_c - Point<int16_t>(CH_PANEL_W / 2, CH_PANEL_H / 2) + WS_SCROLL_LOCAL;
		Rectangle<int16_t> channels_bounds = channels_scroll_open.is_valid()
			? Rectangle<int16_t>(
				position + scroll_tl,
				position + scroll_tl + channels_scroll_open.get_dimensions())
			: Rectangle<int16_t>(
				position + panel_topleft,
				position + panel_topleft + channels_background.get_dimensions());

		// 「到选择的世界去」在卷内右下，仍单独并入命中，避免点按钮边缘被当成面板外取消选中。
		bool inside_goworld = false;

		auto goworld = buttons.find(Buttons::BtGoWorld);

		if (goworld != buttons.end() && goworld->second->is_active())
			inside_goworld = goworld->second->bounds(position).contains(cursorpos);

		if (world_selected && !channels_bounds.contains(cursorpos) && !inside_goworld)
		{
			if (clicked)
			{
				world_selected = false;
				channel_slide = 1.0f;
				panel_expand = 1.0f;
				clear_selected_world();
			}
		}

		Cursor::State ret = clicked ? Cursor::State::CLICKING : Cursor::State::IDLE;

		for (auto& btit : buttons)
		{
			if (btit.second->is_active() && btit.second->bounds(position).contains(cursorpos))
			{
				if (btit.second->get_state() == Button::State::NORMAL)
				{
					Sound(Sound::Name::BUTTONOVER).play();

					btit.second->set_state(Button::State::MOUSEOVER);
					ret = Cursor::State::CANCLICK;
				}
				else if (btit.second->get_state() == Button::State::PRESSED)
				{
					if (clicked)
					{
						Sound(Sound::Name::BUTTONCLICK).play();

						btit.second->set_state(button_pressed(btit.first));

						ret = Cursor::State::IDLE;
					}
					else
					{
						ret = Cursor::State::CANCLICK;
					}
				}
				else if (btit.second->get_state() == Button::State::MOUSEOVER)
				{
					if (clicked)
					{
						Sound(Sound::Name::BUTTONCLICK).play();

						btit.second->set_state(button_pressed(btit.first));

						ret = Cursor::State::IDLE;
					}
					else
					{
						ret = Cursor::State::CANCLICK;
					}
				}
			}
			else if (btit.second->get_state() == Button::State::MOUSEOVER)
			{
				btit.second->set_state(Button::State::NORMAL);
			}
		}

		return ret;
	}

	void UIWorldSelect::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed)
		{
			if (world_selected)
			{
				// 重连 / 新一轮 SERVERLIST 会 clear_worlds() 而 world_selected 可能仍为 true；
				// 与 draw() 的 worldid < worlds.size() 守卫同口径，避免越界读 worlds[worldid]。
				if (worldid >= worlds.size())
					return;

				// 键盘导航按**逻辑频道**（跨页）；方向键只在当前可视页 4 列网格内走，
				// SoftKey / 历史自动选线仍可跨页翻到对应 logical。
				const uint16_t channel_total = pending_channel_limit;

				// 服务端偶发下发 0 频道的畸形世界：columns=0 会让 std::div 除零(UB)，
				// 行数与上下导航随之失真。该世界没有可导航的频道网格，仅保留退出逃生键。
				if (channel_total == 0)
				{
					if (escape)
					{
						world_selected = false;
						channel_slide = 1.0f;
						panel_expand = 1.0f;
						clear_selected_world();
					}

					return;
				}

				const uint16_t page_base = channel_page_base();
				const uint16_t page_vis = channel_page_visible();

				if (page_vis == 0)
					return;

				uint16_t selected_channel =
					(channelid == 0xFF) ? page_base : static_cast<uint16_t>(channelid);

				if (selected_channel >= channel_total
					|| selected_channel < page_base
					|| selected_channel >= page_base + page_vis)
				{
					selected_channel = page_base;
				}

				auto press_logical_channel = [this](uint16_t logical)
				{
					if (logical >= pending_channel_limit)
						return;

					const uint8_t pg = static_cast<uint8_t>(logical / CHANNEL_PAGE_SIZE);
					if (pg != channel_page)
						set_channel_page(pg);
					const uint16_t slot = static_cast<uint16_t>(logical - channel_page_base());
					button_pressed(static_cast<uint16_t>(Buttons::BtChannel0 + slot));
				};

				auto press_current_page_slot = [this, page_base, &press_logical_channel](uint16_t page_slot)
				{
					press_logical_channel(static_cast<uint16_t>(page_base + page_slot));
				};

				const uint16_t slot = static_cast<uint16_t>(selected_channel - page_base);
				const uint8_t columns = COLUMNS;
				const uint8_t rows =
					static_cast<uint8_t>((page_vis - 1) / columns + 1);

				div_t div = std::div(static_cast<int>(slot), static_cast<int>(columns));
				int32_t current_col = div.rem;
				const int32_t current_row = static_cast<int32_t>(slot / columns);

				auto move_vertical = [&](int32_t delta_row)
				{
					int32_t row = current_row;

					for (int32_t tries = 0; tries < rows; ++tries)
					{
						row = (row + delta_row + rows) % rows;
						const int32_t candidate = row * columns + current_col;

						if (candidate >= 0 && candidate < page_vis)
						{
							press_current_page_slot(static_cast<uint16_t>(candidate));
							return;
						}
					}
				};

				if (keycode == KeyAction::Id::UP)
				{
					move_vertical(-1);
				}
				else if (keycode == KeyAction::Id::DOWN)
				{
					move_vertical(1);
				}
				else if (keycode == KeyAction::Id::LEFT || keycode == KeyAction::Id::TAB)
				{
					int32_t next_slot = static_cast<int32_t>(slot) - 1;

					if (next_slot < 0)
						next_slot = static_cast<int32_t>(page_vis - 1);

					press_current_page_slot(static_cast<uint16_t>(next_slot));
				}
				else if (keycode == KeyAction::Id::RIGHT)
				{
					uint16_t next_slot = static_cast<uint16_t>(slot + 1);

					if (next_slot >= page_vis)
						next_slot = 0;

					press_current_page_slot(next_slot);
				}
				else if (escape)
				{
					world_selected = false;
					channel_slide = 1.0f;
					panel_expand = 1.0f;
					clear_selected_world();
				}
				else if (keycode == KeyAction::Id::RETURN)
				{
					// 一路回车：未选线先选第 1 线；已选线再进选角。
					// channelid==0xFF 时 BtGoWorld→enter_world 会直接 return，造成空转。
					if (channelid == 0xFF || pending_channel_limit == 0)
					{
						if (pending_channel_limit == 0)
							return;
						press_logical_channel(page_base);
					}
					else
					{
						button_pressed(Buttons::BtGoWorld);
					}
				}
				else if (keycode == 'S' || keycode == 's' || keycode == 'C' || keycode == 'c')
				{
					
				}
				else if (keycode == 'G' || keycode == 'g')
				{
					button_pressed(Buttons::BtGoWorld);
				}
			}
			else
			{
				auto selected_world = worldid;

				if (keycode == KeyAction::Id::LEFT || keycode == KeyAction::Id::RIGHT || keycode == KeyAction::Id::UP || keycode == KeyAction::Id::DOWN || keycode == KeyAction::Id::TAB)
				{
					// 导航范围取「服务端下发世界数 ∩ 客户端按钮容量」：
					// worldcount 可能大于容量，若直接用它做取模/边界，选中值会落到
					// 不存在的槽位，索引随即越界到频道按钮段。
					const uint16_t navcount = navigable_world_count();

					if (navcount > 0)
					{
						if (worldid >= navcount)
							worldid = 0;

						if (keycode == KeyAction::Id::LEFT || keycode == KeyAction::Id::UP)
							selected_world = (worldid == 0) ? navcount - 1 : worldid - 1;
						else
							selected_world = (worldid + 1 >= navcount) ? 0 : worldid + 1;

						if (Button* previous = get_world_button(worldid))
							previous->set_state(Button::State::NORMAL);

						worldid = static_cast<uint8_t>(selected_world);

						if (Button* current = get_world_button(worldid))
							current->set_state(Button::State::PRESSED);
					}
				}
				else if (escape)
				{
					auto quitconfirm = UI::get().get_element<UIQuitConfirm>();

					if (quitconfirm && quitconfirm->is_active())
						return UI::get().send_key(keycode, pressed);
					else
						button_pressed(Buttons::BtExit);
				}
				else if (keycode == KeyAction::Id::RETURN)
				{
					auto quitconfirm = UI::get().get_element<UIQuitConfirm>();

					if (quitconfirm && quitconfirm->is_active())
					{
						return UI::get().send_key(keycode, pressed);
					}
					else
					{
						// 一路回车：固定选第一个大区（BtWorld0），不走 DefaultWorld 记忆。
						if (navigable_world_count() > 0)
							button_pressed(Buttons::BtWorld0);
					}
				}
				else if (keycode == 'W' || keycode == 'w' || keycode == 'S' || keycode == 's')
				{
					
				}
			}
		}
	}

	UIElement::Type UIWorldSelect::get_type() const
	{
		return TYPE;
	}

	void UIWorldSelect::draw_world()
	{
		world_textures.clear();
		world_map.clear();

		if (worldcount <= 0)
		{
			LOG(LOG_INFO, "[WorldSelect] draw_world: empty world list (count=0)");
			// 正确截图：无世界时仍显示一排空木牌（BtWorld/e）。
			nl::node empty_src = LoginSkinAssets::use_192() ? worldsrc["button:0"] : worldsrc["e"];
			for (uint8_t i = 0; i < WS_MAX_WORLDS; i++)
			{
				buttons[Buttons::BtWorld0 + i] = std::make_unique<TwoSpriteButton>(
					ws_frame(empty_src["normal"]["0"]),
					ws_frame(empty_src["mouseOver"]["0"]),
					worldsrc_pos + Point<int16_t>(static_cast<int16_t>(WS_SLOT_STEP_X * i), 0)
				);
				buttons[Buttons::BtWorld0 + i]->set_active(true);
			}
			return;
		}

		for (size_t i = 0; i < worlds.size() && i < WS_MAX_WORLDS; i++)
		{
			World& world = worlds[i];

			// 若包解析把 count 读小，用 capacities 长度兜底。
			if (world.channel_count < world.channel_capacities.size())
			{
				world.channel_count = static_cast<uint8_t>(
					std::min<size_t>(255, world.channel_capacities.size())
				);
				LOG(LOG_INFO, "[WorldSelect] fixup channel_count id="
					<< static_cast<int>(world.id) << " -> "
					<< static_cast<int>(world.channel_count));
			}

			std::string world_str = std::to_string(world.id);
			// [192 整链] 192 世界牌按 release/button:N（N=0..13，含 id 属性）遍历，
			// 找 id==world.id 的槽取图；找不到回落 button:0。
			nl::node worldbtn;
			if (LoginSkinAssets::use_192())
			{
				worldbtn = worldsrc["button:0"];
				for (nl::node b : worldsrc)
				{
					std::string bn = b.name();
					if (bn.rfind("button:", 0) == 0 && b["id"].get_integer() == world.id)
					{
						worldbtn = b;
						break;
					}
				}
			}
			else
			{
				worldbtn = worldsrc[world_str];
				if (!worldbtn || !worldbtn["normal"]["0"])
					worldbtn = worldsrc["0"];
				if (!worldbtn || !worldbtn["normal"]["0"])
					worldbtn = worldsrc["e"];
			}

			nl::node normal = worldbtn["normal"]["0"] ? worldbtn["normal"]["0"] : worldbtn["normal"];
			nl::node over = worldbtn["mouseOver"]["0"] ? worldbtn["mouseOver"]["0"] : normal;

			world_map[static_cast<uint16_t>(i)] = static_cast<uint16_t>(world.id);
			world_textures.emplace_back(worldnamesrc[world_str] ? worldnamesrc[world_str] : worldnamesrc["0"]);

			// 木牌按槽位挂横杆：首牌为世界名（如「1 蓝蜗牛」），其后空 e。
			buttons[Buttons::BtWorld0 + i] = std::make_unique<TwoSpriteButton>(
				normal,
				over,
				worldsrc_pos + Point<int16_t>(static_cast<int16_t>(WS_SLOT_STEP_X * static_cast<int>(i)), 0)
			);
			buttons[Buttons::BtWorld0 + i]->set_active(true);
		}

		const uint8_t filled = static_cast<uint8_t>(
			std::min<size_t>(worlds.size(), WS_MAX_WORLDS)
		);

		// 正确截图：世界牌右侧填满空木牌 e。
		nl::node fill_empty = LoginSkinAssets::use_192() ? worldsrc["button:0"] : worldsrc["e"];
		for (uint8_t i = filled; i < WS_MAX_WORLDS; i++)
		{
			buttons[Buttons::BtWorld0 + i] = std::make_unique<TwoSpriteButton>(
				ws_frame(fill_empty["normal"]["0"]),
				ws_frame(fill_empty["mouseOver"]["0"]),
				worldsrc_pos + Point<int16_t>(static_cast<int16_t>(WS_SLOT_STEP_X * i), 0)
			);
			buttons[Buttons::BtWorld0 + i]->set_active(true);
		}

		world_list_finalized = true;

		LOG(LOG_INFO, "[WorldSelect] draw_world: worlds=" << worlds.size()
			<< " filled=" << static_cast<int>(filled)
			<< " pos=(" << worldsrc_pos.x() << "," << worldsrc_pos.y() << ")");

		// LAST_CONNECTED_WORLD 可能早于列表到达；列表定稿后补一次聚焦。
		if (pending_focus_world_id >= 0)
		{
			const int32_t id = pending_focus_world_id;
			pending_focus_world_id = -1;
			set_focus_world(id);
		}
	}

	void UIWorldSelect::apply_world_key_focus(uint8_t slot)
	{
		const uint16_t nav = navigable_world_count();

		for (uint16_t i = 0; i < nav; ++i)
		{
			if (Button* bt = get_world_button(i))
				bt->set_state(Button::State::NORMAL);
		}

		if (slot >= nav)
			return;

		worldid = slot;

		if (Button* bt = get_world_button(slot))
			bt->set_state(Button::State::PRESSED);

		LOG(LOG_DEBUG, "[WorldSelect] key_focus slot=" << static_cast<int>(slot)
			<< " world_id=" << get_worldbyid(slot));
	}

	void UIWorldSelect::set_focus_world(int32_t server_world_id)
	{
		// Angel OnLatestConnectedWorld：Decode4==253 不写缓存；254/255 不 SetFocusWorld。
		if (server_world_id == 253)
			return;

		if (server_world_id == 254 || server_world_id == 255)
		{
			pending_focus_world_id = -1;
			return;
		}

		if (worlds.empty())
		{
			pending_focus_world_id = server_world_id;
			LOG(LOG_DEBUG, "[WorldSelect] set_focus_world pending id=" << server_world_id);
			return;
		}

		for (size_t i = 0; i < worlds.size() && i < WS_MAX_WORLDS; ++i)
		{
			if (static_cast<int32_t>(worlds[i].id) == server_world_id)
			{
				pending_focus_world_id = -1;
				apply_world_key_focus(static_cast<uint8_t>(i));
				return;
			}
		}

		pending_focus_world_id = -1;
		LOG(LOG_INFO, "[WorldSelect] set_focus_world: world id=" << server_world_id
			<< " not in current SERVERLIST (" << worlds.size() << " worlds)");
	}

	void UIWorldSelect::add_world(World world)
	{
		// 上一轮列表已 draw_world 定稿后，又收到新世界 → 新一轮 SERVERLIST，先清空。
		if (world_list_finalized)
		{
			clear_worlds();
			world_list_finalized = false;
		}

		// 超出按钮容量时不再静默丢弃：记录限频告警，便于发现「服务端世界列表
		// 与客户端按钮容量不匹配」。同时不再把该世界放进 worlds，
		// 以保证 worldcount == worlds.size() 这一不变量，键盘导航因此不会越过实际槽位。
		if (worldcount >= WS_MAX_WORLDS)
		{
			warn_button_index_out_of_range(WS_BOUNDS_WARNED_WORLD, WS_MAX_WORLDS, "world", WS_MAX_WORLDS);

			return;
		}

		worlds.emplace_back(std::move(world));
		worldcount++;
	}

	void UIWorldSelect::clear_worlds()
	{
		worlds.clear();
		worldcount = 0;
		world_list_finalized = false;
	}

	void UIWorldSelect::change_world(World selectedWorld)
	{
		if (Button* world_btn = get_world_button(worldid))
			world_btn->set_state(Button::State::PRESSED);

		// 频道相关数据全部来自服务端，且三者长度未必一致：
		//   - channel_count：包里的频道数（uint8_t）；
		//   - channel_capacities：变长 vector，越界读属未定义行为；
		//   - 可视槽 CHANNEL_PAGE_SIZE=20（WZ channel/0..19 与目标帧 4×5）；逻辑容量 CHANNEL_CAPACITY=60。
		// 故按容量上限收敛，多余频道忽略并限频告警；>20 走翻页。
		uint16_t limit = static_cast<uint16_t>(selectedWorld.channel_count);

		if (limit > CHANNEL_CAPACITY)
		{
			warn_channel_count_out_of_range(limit);
			limit = CHANNEL_CAPACITY;
		}

		if (static_cast<size_t>(limit) > selectedWorld.channel_capacities.size())
			limit = static_cast<uint16_t>(selectedWorld.channel_capacities.size());

		channel_loads.assign(selectedWorld.channel_capacities.begin(),
			selectedWorld.channel_capacities.begin() + limit);
		pending_channel_limit = limit;
		channel_page = 0;

		// 频道按钮 / BtGoWorld 的激活推迟到卷轴展开完成（update 中 panel_expand>=1
		// 时由 activate_panel_controls → refresh_channel_page）。
		world_notice.change_text(selectedWorld.event_message);
		notice_slide = 0.0f;
	}

	void UIWorldSelect::remove_selected()
	{
		deactivate();

		Sound(Sound::Name::SCROLLUP).play();

		world_selected = false;
		channel_slide = 1.0f;
		notice_slide = 1.0f;
		panel_expand = 1.0f;
		scroll_playing = false;

		clear_selected_world();
	}

	void UIWorldSelect::set_region(uint8_t regionid)
	{
		// BeiDou 版式下没有 index/[region] 分层，大区列表直接由服务端下发的
		// 世界 id 决定；仍持久化 login.region 供下次默认选区。
		Setting<DefaultRegion>::get().save(regionid);
	}

	uint16_t UIWorldSelect::get_worldbyid(uint16_t worldid)
	{
		auto it = world_map.find(worldid);

		// 槽位 -> 真实世界 id；查不到时退回槽位本身（避免解引用 end()）。
		return (it != world_map.end()) ? it->second : worldid;
	}

	Button* UIWorldSelect::get_world_button(uint16_t index) const
	{
		if (index >= WS_MAX_WORLDS)
		{
			warn_button_index_out_of_range(WS_BOUNDS_WARNED_WORLD, index, "world", WS_MAX_WORLDS);

			return nullptr;
		}

		auto it = buttons.find(static_cast<uint16_t>(Buttons::BtWorld0 + index));

		// 未创建（例如该槽世界因 channel_count==0 被跳过）时同样返回空，由调用方跳过。
		return (it != buttons.end()) ? it->second.get() : nullptr;
	}

	Button* UIWorldSelect::get_channel_button(uint16_t index) const
	{
		if (index >= CHANNEL_BUTTON_COUNT)
		{
			warn_button_index_out_of_range(WS_BOUNDS_WARNED_CHANNEL, index, "channel", CHANNEL_BUTTON_COUNT);

			return nullptr;
		}

		auto it = buttons.find(static_cast<uint16_t>(Buttons::BtChannel0 + index));

		return (it != buttons.end()) ? it->second.get() : nullptr;
	}

	uint16_t UIWorldSelect::navigable_world_count() const
	{
		// 键盘导航不得越过实际容量：worldcount 只反映服务端下发的世界数，
		// 可能大于客户端按钮容量（WS_MAX_WORLDS），越过就会命中通道按钮段。
		const uint16_t by_server = static_cast<uint16_t>(worldcount);

		return (by_server < WS_MAX_WORLDS) ? by_server : WS_MAX_WORLDS;
	}

	Button::State UIWorldSelect::button_pressed(uint16_t id)
	{
		// 参考端 CUIWorldSelect::IsRequestValid：step 1 且 CLogin+368 门闩为空。
		// 当前端以「活动中的 UILoginWait」作为“请求进行中”的等价标记；
		// 取消后的 Wait 只 deactivate（不能在按钮回调里 remove(this)），
		// 若按“存在”判定会把世界选择永久锁死。
		if (auto loginwait = UI::get().get_element<UILoginWait>())
		{
			if (loginwait->is_active())
				return Button::State::NORMAL;
		}

		if (id == Buttons::BtGoWorld)
		{
			enter_world();

			return Button::State::NORMAL;
		}
		else if (id == Buttons::BtExit)
		{
			UI::get().emplace<UIQuitConfirm>();

			return Button::State::NORMAL;
		}
		else if (id == Buttons::BtStart)
		{
			// 回到首页：重置会话后再进登录，否则服仍停在选世界态，
			// 再点连接会一直卡在 Loading（收不到 LoginResult）。
			Sound(Sound::Name::SCROLLUP).play();
			Session::get().reconnect();
			LoginBackground::get().set_step(0);
			UI::get().remove(UIElement::Type::WORLDSELECT);
			UI::get().remove(UIElement::Type::LOGINWAIT);
			UI::get().remove(UIElement::Type::LOGINNOTICE);
			UI::get().emplace<UILogin>();

			return Button::State::NORMAL;
		}
		else if (id == Buttons::BtViewAll)
		{
			ViewAllCharPacket().dispatch();
			return Button::State::NORMAL;
		}
		else if (id == Buttons::BtViewChoice)
		{
			// 原生 BtViewChoice → CUIRecommendWorld（查看推荐世界弹窗），替换旧
			// 的 SoftKey→UIRegion 假窗路由。按 083 OnCreate 立即数用 alert/backgrd 真背景
			// 与 BtArrowL/BtArrowR/BtChoice 三颗真位图按钮（.nx 实测子树完整，旧注释误判裁剪）。
			UI::get().emplace<UIRecommendWorld>(this);
			return Button::State::NORMAL;
		}
		else if (id == Buttons::BtRegion)
		{
			UI::get().emplace<UIRegion>();

			deactivate();

			return Button::State::NORMAL;
		}
		else if (id >= Buttons::BtWorld0 && id < Buttons::BtChannel0)
		{
			const uint16_t next_world = static_cast<uint16_t>(id - Buttons::BtWorld0);

			// 槽位须对应已创建的世界按钮；draw_world 仅跳过 channel_count==0。
			if (next_world >= worlds.size() || !get_world_button(static_cast<uint8_t>(next_world)))
			{
				warn_button_index_out_of_range(
					WS_BOUNDS_WARNED_WORLD, next_world, "world", static_cast<uint16_t>(worlds.size()));

				return Button::State::NORMAL;
			}

			if (Button* previous = get_world_button(worldid))
				previous->set_state(Button::State::NORMAL);

			worldid = static_cast<uint8_t>(next_world);

			ServerStatusRequestPacket(get_worldbyid(worldid)).dispatch();

			world_selected = true;
			// 卷轴展开动画接管面板入场（不再用整板下滑，避免与展开双重运动）。
			channel_slide = 1.0f;
			notice_slide = 0.0f;
			panel_expand = 0.0f;
			pending_channel_limit = 0;
			// Angel 0x629348：Login.img/WorldSelect/scroll/0 四帧展开，锚在频道窗
			// 局部 (-38,-141)；播完由 update() 置 scroll_playing=false 转交
			// scroll/0/3 打开态常驻（m08208 ③④，不再切回 chBackgrn 平板）。
			if (nl::node open = LoginSkinAssets::ui_node("Login.img")["WorldSelect"]["scroll"]["0"])
			{
				scroll_open = Animation(open);
				scroll_open.reset();
				scroll_has_anim = true;
				scroll_playing = true;
			}
			else
			{
				scroll_has_anim = false;
				scroll_playing = false;
			}
			layout_channel_controls(channel_panel_visual_center());
			clear_selected_world();
			change_world(worlds[worldid]);

			return Button::State::PRESSED;
		}
		else if (id == Buttons::BtChPagePrev)
		{
			if (channel_page > 0)
				set_channel_page(static_cast<uint8_t>(channel_page - 1));
			return Button::State::NORMAL;
		}
		else if (id == Buttons::BtChPageNext)
		{
			const uint16_t pages = pending_channel_limit == 0
				? 1U
				: static_cast<uint16_t>((pending_channel_limit + CHANNEL_PAGE_SIZE - 1) / CHANNEL_PAGE_SIZE);
			if (channel_page + 1 < pages)
				set_channel_page(static_cast<uint8_t>(channel_page + 1));
			return Button::State::NORMAL;
		}
		else if (id >= Buttons::BtChannel0 && id < Buttons::BtGoWorld)
		{
			const uint8_t slot = static_cast<uint8_t>(id - Buttons::BtChannel0);
			const uint16_t logical = static_cast<uint16_t>(channel_page_base() + slot);

			if (slot >= channel_page_visible() || logical >= pending_channel_limit)
				return Button::State::NORMAL;

			// channelid 存**逻辑频道**；尚未选中或点了其它频道 → 仅选中。
			// 再次点击同一逻辑频道 → 进入世界。
			if (channelid == 0xFF || logical != channelid)
			{
				if (channelid != 0xFF
					&& channelid >= channel_page_base()
					&& channelid < channel_page_base() + channel_page_visible())
				{
					const uint8_t prev_slot = static_cast<uint8_t>(channelid - channel_page_base());
					if (Button* previous = get_channel_button(prev_slot))
						previous->set_state(Button::State::NORMAL);
				}

				channelid = static_cast<uint8_t>(logical);

				if (Button* current = get_channel_button(slot))
					current->set_state(Button::State::PRESSED);

				if (!ch_select_frames.empty())
				{
					ch_select_frame = 0;
					ch_select_elapsed = 0;
					ch_select_playing = true;
				}

				Sound(Sound::Name::WORLDSELECT).play();
			}
			else
			{
				enter_world();
			}

			return Button::State::PRESSED;
		}
		else
		{
			return Button::State::NORMAL;
		}
	}

	void UIWorldSelect::set_server_status(int16_t status)
	{
		world_status = status;

		// 0 正常：清掉提示记录，允许下次拥挤再提示一次。
		if (status == 0)
		{
			status_notified_world = -1;
			return;
		}

		// 1 拥挤 / 2 满员：同一世界只提示一次，避免反复点世界刷屏。
		if (status_notified_world == static_cast<int16_t>(worldid))
			return;

		status_notified_world = static_cast<int16_t>(worldid);

		UI::get().emplace<UILoginNotice>(UILoginNotice::Message::POPULATION_TOO_HIGH);
	}

	void UIWorldSelect::reset_request_state()
	{
		// 请求中止（Wait 取消/会话重连）后复位：清掉满员拦截与提示记录，
		// 允许玩家重新点世界触发新的 SERVERSTATUS_REQUEST。
		world_status = 0;
		status_notified_world = -1;
	}

	void UIWorldSelect::enter_world()
	{
		if (auto loginwait = UI::get().get_element<UILoginWait>())
		{
			if (loginwait->is_active())
				return;
		}

		if (channelid == 0xFF)
			return;

		// 满员世界：SERVERSTATUS=2 时拒绝进入（参考端 CUIWorldSelect 行为），
		// 玩家可重新点世界触发一次新的 SERVERSTATUS_REQUEST 再试。
		if (world_status == 2)
		{
			UI::get().emplace<UILoginNotice>(UILoginNotice::Message::POPULATION_TOO_HIGH);
			return;
		}

		Configuration::get().set_worldid(worldid);
		Configuration::get().set_channelid(channelid);

		UI::get().emplace<UILoginWait>();
		auto loginwait = UI::get().get_element<UILoginWait>();

		if (loginwait && loginwait->is_active())
			CharlistRequestPacket(get_worldbyid(worldid), channelid).dispatch();
	}

	void UIWorldSelect::clear_selected_world()
	{
		// 不预选 CH.0：否则首点 CH.1（index 0）会命中 selectedch==channelid 直接 enter_world，
		// 频道滑入动画与「再点确认」流程被跳过。
		channelid = 0xFF;
		ch_select_playing = false;
		channel_page = 0;
		channel_loads.clear();
		pending_channel_limit = 0;

		// 频道按钮已在构造函数中按 CHANNEL_BUTTON_COUNT 全部创建；
		// 这里仍统一走带范围校验的访问器，避免日后调整容量时漏改本处。
		for (uint16_t i = 0; i < CHANNEL_BUTTON_COUNT; i++)
		{
			if (Button* channel_btn = get_channel_button(i))
			{
				channel_btn->set_state(Button::State::NORMAL);
				channel_btn->set_active(false);
			}

			channel_gauge[i].update(0);
		}

		if (auto it = buttons.find(Buttons::BtChPagePrev); it != buttons.end() && it->second)
			it->second->set_active(false);
		if (auto it = buttons.find(Buttons::BtChPageNext); it != buttons.end() && it->second)
			it->second->set_active(false);

		buttons[Buttons::BtGoWorld]->set_active(false);

		world_notice.change_text("");
	}

	uint16_t UIWorldSelect::get_next_world(uint16_t id, bool upward)
	{
		// 与键盘导航同源：范围取「服务端下发世界数 ∩ 客户端按钮容量」，
		// 保证返回值始终指向实际存在的槽位。
		const uint16_t navcount = navigable_world_count();

		if (navcount == 0)
			return 0;

		if (upward)
			return (id == 0) ? navcount - 1 : id - 1;

		return (id + 1 >= navcount) ? 0 : id + 1;
	}
}

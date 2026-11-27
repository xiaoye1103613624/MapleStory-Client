//////////////////////////////////////////////////////////////////////////////////
//	This file is part of the continued Journey MMORPG client					//
//	Copyright (C) 2015-2019  Daniel Allendorf, Ryan Payton						//
//////////////////////////////////////////////////////////////////////////////////
#include "UIRaceSelect.h"

#include "UIAranCreation.h"
#include "UICharSelect.h"
#include "UICygnusCreation.h"
#include "UIDualBladeCreation.h"
#include "UIEvanCreation.h"
#include "UIExplorerCreation.h"
#include "UIMiscShells.h"
#include "UILoginNotice.h"
#include "UISoftKey.h"
#include "UIWorldSelect.h"

#include "../UI.h"
#include "../LoginBackground.h"

#include "../Components/AreaButton.h"
#include "../Components/MapleButton.h"
#include "../../Graphics/LocalPngTexture.h"
#include "../../Graphics/Text.h"
#include "../Components/LocalTwoSpriteButton.h"
#include "../../Net/Packets/SelectCharPackets.h"

#include "../../Configuration.h"
#include "../../Constants.h"
#include "../../Audio/Audio.h"
#include "../../Util/LoginUiAssets.h"
#include "../../Util/LoginSkinAssets.h"
#include "../../Util/Locale.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		// IDA CUINewCharRaceSelect CreateWnd(-372,-2128,700x460); map → screen via LoginBackground step 3.
		constexpr int16_t kClassicWndW = 700;
		constexpr int16_t kClassicWndH = 460;
		constexpr Point<int16_t> kClassicMapOrigin(-372, -2128);

		// D13: 版本号文案走 locale version.prefix（如 "Ver. {}"），缺键回退 "Ver. {}"。
		std::string version_label(const std::string& version_text)
		{
			if (Locale::alive() && Locale::get().has("version.prefix"))
				return Locale::format("version.prefix", version_text);
			return std::string("Ver. ") + version_text;
		}
	}

	UIRaceSelect::UIRaceSelect() : UIElement(Point<int16_t>(0, 0), Point<int16_t>(800, 600)),
		classic_mode(false), selected_class(Classes::EXPLORERS), index_shift(0), selected_index(0),
		class_count(0), buttonIntervalX(0)
	{
		for (uint16_t i = 0; i < CLASSIC_CLASS_COUNT; i++)
			classic_local_ok[i] = false;

		for (uint16_t i = 0; i < INDEX_COUNT; i++)
		{
			class_index[i] = 0;
			mouseover[i] = false;
		}

		// IDA OnCreate: BtKnight@104 / BtNormal@293 / BtAran@511；本端向后追加龙神/双刀。
		classic_classes[0] = Classes::CYGNUSKNIGHTS;
		classic_classes[1] = Classes::EXPLORERS;
		classic_classes[2] = Classes::ARAN;
		classic_classes[3] = Classes::EVAN;
		classic_classes[4] = Classes::DUALBLADE;

		if (LoginUiAssets::use_classic_race_select())
		{
			classic_mode = true;
			init_classic();
			LoginUiAssets::log_info("[RaceSelect] mode=classic");
		}
		else
		{
			classic_mode = false;
			init_modern();
			LoginUiAssets::log_info("[RaceSelect] mode=modern");
		}

		Sound(Sound::Name::RACESELECT).play();
	}

	void UIRaceSelect::init_classic()
	{
		std::string version_text = Configuration::get().get_version();
		version = Text(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::BLACK, version_label(version_text));
		version_pos = Point<int16_t>(1061, 9);

		nl::node Login = LoginSkinAssets::ui_node("Login.img");
		nl::node Common = Login["Common"];
		nl::node RaceSelect = Login["RaceSelect"];

		if (!RaceSelect)
		{
			LoginUiAssets::log_error("[RaceSelect] classic RaceSelect node missing");
			dimension = Point<int16_t>(kClassicWndW, kClassicWndH);
			position = Point<int16_t>(
				static_cast<int16_t>((Constants::Constants::get().get_viewwidth() - kClassicWndW) / 2),
				static_cast<int16_t>((Constants::Constants::get().get_viewheight() - kClassicWndH) / 2));
			return;
		}

		if (LoginBackground::get().available())
		{
			LoginBackground::get().set_step(3);
			position = LoginBackground::get().get_target_viewpos() + kClassicMapOrigin;
		}
		else
		{
			position = Point<int16_t>(
				static_cast<int16_t>((Constants::Constants::get().get_viewwidth() - kClassicWndW) / 2),
				static_cast<int16_t>((Constants::Constants::get().get_viewheight() - kClassicWndH) / 2));
		}

		dimension = Point<int16_t>(kClassicWndW, kClassicWndH);

		// 前三职业走原生 RaceSelect/{knight,normal,aran}；龙神/双刀优先 RaceSelect/{evan,dual}
		//（自 192 RaceSelect_new/button/4|/8 转钥入库，见 create-char-192-ui-fusion）；缺则回落 aran/normal。
		nl::node nodes[CLASSIC_CLASS_COUNT] = {
			RaceSelect["knight"],
			RaceSelect["normal"],
			RaceSelect["aran"],
			RaceSelect["evan"] ? RaceSelect["evan"] : (RaceSelect["Evan"] ? RaceSelect["Evan"] : RaceSelect["aran"]),
			RaceSelect["dual"] ? RaceSelect["dual"] : (RaceSelect["dualBlade"] ? RaceSelect["dualBlade"] : RaceSelect["normal"])
		};
		// BtEvan / BtDual：与入库节点名对齐；旧包无专属按钮时仍回落扫描 BtAran/BtNormal。
		const char* btn_names[CLASSIC_CLASS_COUNT] = { "BtKnight", "BtNormal", "BtAran", "BtEvan", "BtDual" };

		// 五卡横排压缩进 700 窗宽（原三卡 104/293/511）。
		classic_card_pos[0] = Point<int16_t>(40, 90);
		classic_card_pos[1] = Point<int16_t>(170, 90);
		classic_card_pos[2] = Point<int16_t>(300, 90);
		classic_card_pos[3] = Point<int16_t>(430, 90);
		classic_card_pos[4] = Point<int16_t>(560, 90);
		classic_text_pos = Point<int16_t>(118, 311);
		classic_select_pos = Point<int16_t>(530, 422);

		// 龙神/双刀：优先 Login.img RaceSelect/{evan,dual}；LocalPng 仅作无节点时的离线兜底。
		static const char* kLocalStem[CLASSIC_CLASS_COUNT] = {
			nullptr, nullptr, nullptr, "evan", "dual"
		};

		for (uint16_t i = 0; i < CLASSIC_CLASS_COUNT; i++)
		{
			nl::node card = nodes[i];
			nl::node btn = card[btn_names[i]];
			if (!btn)
			{
				// 回落卡可能无同名按钮：优先专属名，再扫 classic 三键
				btn = card["BtEvan"] ? card["BtEvan"]
					: (card["BtDual"] ? card["BtDual"]
					: (card["BtKnight"] ? card["BtKnight"]
					: (card["BtNormal"] ? card["BtNormal"] : card["BtAran"])));
			}

			classic_card[i] = btn["normal"]["0"];
			classic_card_over[i] = btn["mouseOver"]["0"] ? Texture(btn["mouseOver"]["0"]) : classic_card[i];
			classic_on_ani[i] = Sprite(card["OnAnimation"]);
			classic_text[i] = card["text"]["0"] ? Texture(card["text"]["0"]) : Texture();

			Point<int16_t> card_size = classic_card[i].get_dimensions();
			Point<int16_t> card_origin = classic_card[i].get_origin();
			if (card_size.x() <= 0)
			{
				card_size = Point<int16_t>(120, 160);
				card_origin = Point<int16_t>(0, 0);
			}

			classic_local_ok[i] = false;
			const bool wz_dedicated =
				(i == 3 && (RaceSelect["evan"] || RaceSelect["Evan"])) ||
				(i == 4 && (RaceSelect["dual"] || RaceSelect["dualBlade"]));
			const bool wz_card_ok = wz_dedicated && card_size.x() > 0;
			if (kLocalStem[i] != nullptr && !wz_card_ok)
			{
				const std::string stem = kLocalStem[i];
				const std::string prefix = "UI/Creation/RaceSelect/" + stem;
				const std::string docs = "docs/features/create-char-192-ui-fusion-2026-11/resources/cards/" + stem;
				constexpr size_t kBase = 0x52534556ull; // 'RSEV'
				const size_t id = kBase + static_cast<size_t>(i) * 8;
				const bool n_ok = classic_local_normal[i].load(id + 0, {
					prefix + "_normal.png", docs + "_normal.png" });
				const bool o_ok = classic_local_over[i].load(id + 1, {
					prefix + "_over.png", docs + "_over.png" });
				const bool on_ok = classic_local_on[i].load(id + 2, {
					prefix + "_on.png", docs + "_on.png" });
				const bool t_ok = classic_local_text[i].load(id + 3, {
					prefix + "_text.png", docs + "_text.png" });
				classic_local_ok[i] = n_ok && o_ok && on_ok;
				if (classic_local_ok[i])
				{
					card_size = Point<int16_t>(
						classic_local_normal[i].width(),
						classic_local_normal[i].height());
					card_origin = Point<int16_t>(0, 0);
					LoginUiAssets::log_info(
						std::string("[RaceSelect] local card fallback stem=") + stem
						+ " size=" + std::to_string(card_size.x()) + "x"
						+ std::to_string(card_size.y())
						+ " text=" + (t_ok ? "1" : "0"));
				}
				else
				{
					LoginUiAssets::log_error(
						std::string("[RaceSelect] local card missing stem=") + stem
						+ " n=" + std::to_string(n_ok) + " o=" + std::to_string(o_ok)
						+ " on=" + std::to_string(on_ok));
				}
			}
			else if (wz_card_ok && kLocalStem[i] != nullptr)
			{
				LoginUiAssets::log_info(
					std::string("[RaceSelect] wz card OK stem=") + kLocalStem[i]
					+ " size=" + std::to_string(card_size.x()) + "x"
					+ std::to_string(card_size.y()));
			}

			buttons[Buttons::CLASS0 + i] = std::make_unique<AreaButton>(
				classic_card_pos[i] - card_origin, card_size);
			mouseover[i] = false;
		}

		classic_text_gl = RaceSelect["textGL"]["0"];

		// 左侧栏四块（职业团页）：标题牌/世界框/查看所有角色/回到首页，
		// 屏幕绝对 (0,33)/(0,96)/(0,377)/(0,427)；本页 position=(240,40)，
		// 装饰以绝对坐标单独绘制，按钮局部坐标 = 绝对 − position。
		rs_step = Sprite(Common["step"]["3"], Point<int16_t>(0, 33));
		rs_world_box = Sprite(Common["selectWorld"], Point<int16_t>(0, 96));
		
		std::string rs_wname;
		uint8_t rs_wch = 0xFF;
		if (auto ws = UI::get().get_element<UIWorldSelect>())
		{
			if (const World* w = ws->get_selected_world())
				rs_wname = w->name;
			rs_wch = ws->get_channelid();
		}
		if (rs_wch == 0xFF)
			rs_wch = Configuration::get().get_channelid();
		for (char& c : rs_wname)
			if (c >= 'a' && c <= 'z')
				c = static_cast<char>(c - 'a' + 'A');
		rs_world_name = Text(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, rs_wname);
		rs_channel = Text(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE,
			"CH." + std::to_string(rs_wch + 1));
		
		const Point<int16_t> rs_sidebar = Point<int16_t>(0, 0) - position;
		
		LocalPngTexture rs_btva_normal;
		LocalPngTexture rs_btva_pressed;
		constexpr size_t RS_ATLAS_BTVA = 0x52534254ull;  // 'RSBT'
		bool rs_btva_ok = rs_btva_normal.load(RS_ATLAS_BTVA, {
			"UI/Creation/BtViewAll_normal.png",
			"docs/features/login-flow-ui-ida-align/resources/creation/BtViewAll_normal.png" })
			&& rs_btva_pressed.load(RS_ATLAS_BTVA + 1, {
			"UI/Creation/BtViewAll_pressed.png",
			"docs/features/login-flow-ui-ida-align/resources/creation/BtViewAll_pressed.png" });
		
		if (rs_btva_ok)
			buttons[Buttons::BtPreview] = std::make_unique<LocalTwoSpriteButton>(
				std::move(rs_btva_normal), std::move(rs_btva_pressed), rs_sidebar + Point<int16_t>(0, 377));
		else
			buttons[Buttons::BtPreview] = std::make_unique<MapleButton>(
				Login["WorldSelect"]["BtViewAll"], rs_sidebar + Point<int16_t>(0, 377));
		
		buttons[Buttons::BtStart] = std::make_unique<MapleButton>(Common["BtStart"], rs_sidebar + Point<int16_t>(0, 427));

		// IDA sub_6157C9: CCtrlButton::Create(1003, 530, 422) 是「选择」按钮的**位图左上**，
		// 与说明板自带白槽（板内 (412,111)、(118,311)+ = (530,422)）完全重合。
		// 运行时 Login.img/RaceSelect/BtSelect/normal/0 的 origin 为 (36,14)；
		// MapleButton::draw 以 (position - origin) 作位图左上，直接手工构造
		// 会把按钮画到 (494,408)，白槽裸露 → 实机截图里那块浅蓝/白色矩形。
		// try_maple_btn 会补回 origin，使按钮恰好盖住白槽（R1：以运行时 img 为准）。
		if (!try_maple_btn(buttons, Buttons::BtMake, RaceSelect["BtSelect"],
			classic_select_pos, "RaceSelect/classic/BtSelect"))
		{
			// D22: 旧回退用空节点造 MapleButton → origin 补偿丢失、白槽裸露且点击无效。
			// 资产缺失时改用透明 AreaButton 作点击热区（约 80x36，白槽区域），
			// 保证「选择」仍可点击，同时不再绘制错位按钮。
			LoginUiAssets::log_error("[RaceSelect] BtSelect asset missing; using transparent AreaButton fallback");
			buttons[Buttons::BtMake] = std::make_unique<AreaButton>(
				classic_select_pos - Point<int16_t>(36, 14), Point<int16_t>(80, 36));
		}

		// Default highlight: explorer (middle), matching ctor field init pattern.
		selected_index = 1;
		selected_class = classic_classes[selected_index];
		mouseover[selected_index] = true;
		class_count = CLASSIC_CLASS_COUNT;
		class_isdisabled = std::vector<bool>(class_count, false);

		// D12: 卡面文字走 locale（createchar.classic_label.0..4），缺键回退中文。
		// 后两者卡图回落 aran/normal，靠标签区分。
		static const char* kClassicLabelKeys[CLASSIC_CLASS_COUNT] = {
			"createchar.classic_label.0", "createchar.classic_label.1",
			"createchar.classic_label.2", "createchar.classic_label.3",
			"createchar.classic_label.4"
		};
		static const char* kClassicLabelsFallback[CLASSIC_CLASS_COUNT] = {
			"骑士团", "冒险家", "战神", "龙神", "双刀"
		};
		for (uint16_t i = 0; i < CLASSIC_CLASS_COUNT; i++)
		{
			classic_card_label[i] = Text(Text::Font::A12B, Text::Alignment::CENTER, Color::Name::WHITE);
			classic_card_label[i].change_text(Locale::text_or(kClassicLabelKeys[i], kClassicLabelsFallback[i]));
		}
	}

	void UIRaceSelect::init_modern()
	{
		std::string version_text = Configuration::get().get_version();
		version = Text(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::BLACK, version_label(version_text));
		version_pos = LoginSkinAssets::ui_node("Login.img")["Common"]["version"]["pos"];
		if (!version_pos.x() && !version_pos.y())
			version_pos = Point<int16_t>(1061, 9);

		nl::node Login = LoginSkinAssets::ui_node("Login.img");
		nl::node Common = Login["Common"];
		nl::node RaceSelect = Login["RaceSelect_new"];

		Point<int16_t> make_pos = RaceSelect["make"]["pos"];
		Point<int16_t> make_posZero = RaceSelect["make"]["posZero"];

		pos = Point<int16_t>(std::abs(make_pos.x()), std::abs(make_pos.y()));
		posZero = Point<int16_t>(std::abs(make_posZero.x()), std::abs(make_posZero.y()));

		// 192 模式用原生 order/192（完整 30 职业），083 用 35。
		const uint16_t order_list = LoginSkinAssets::use_192() ? 192 : SELECTED_LIST;
		nl::node tempOrder = RaceSelect["order"][std::to_string(order_list)];

		for (size_t i = 0; i < tempOrder.size(); i++)
		{
			int32_t code = tempOrder[i].get_integer();
			// [192 整链] 192 模式保留全部 30 职业（含品克缤 PINKBEAN=17，服务端
			// JobType 表已映射）；083 沿用旧的过滤 PINKBEAN 行为，零回归。
			if (LoginSkinAssets::use_192() || code != Classes::PINKBEAN)
				order.push_back(tempOrder[i]);
		}

		if (order.size() < INDEX_COUNT)
		{
			LoginUiAssets::log_error("[RaceSelect] modern order too small size=" + std::to_string(order.size()));
			while (order.size() < INDEX_COUNT)
				order.push_back(Classes::EXPLORERS);
		}

		hotlist = RaceSelect["hotList"][SELECTED_LIST];
		newlist = RaceSelect["newList"][SELECTED_LIST];
		bgm = RaceSelect["bgm"];

		hotlabel = RaceSelect["hotLabel"];
		hotlabelZero = RaceSelect["hotLabel2"];
		newlabel = RaceSelect["newLabel"];
		newlabelPos = RaceSelect["newLabel"]["pos"];
		hotbtn = RaceSelect["hot"];
		hotbtnPos = RaceSelect["hot"]["offset"];
		newbtn = RaceSelect["new"];
		newbtnPos = RaceSelect["new"]["offset"];

		class_index[0] = order[0];
		class_index[1] = order[1];
		class_index[2] = order[2];
		class_index[3] = order[3];
		class_index[4] = order[4];
		class_index[5] = order[5];

		mouseover[0] = true;
		mouseover[1] = false;
		mouseover[2] = false;
		mouseover[3] = false;
		mouseover[4] = false;
		mouseover[5] = false;

		nl::node button = RaceSelect["button"];
		nl::node buttonDisabled = RaceSelect["buttonDisabled"];
		buttonIntervalX = button["intervalX"];
		buttonPos = button["pos"];

		class_count = order.size();
		class_isdisabled = std::vector<bool>(class_count, true);
		class_disabled = std::vector<BoolPair<Texture>>(class_count);
		class_normal = std::vector<BoolPair<Texture>>(class_count);
		class_background = std::vector<Texture>(class_count);
		class_details = std::vector<Texture>(class_count);
		class_title = std::vector<Texture>(class_count);
		class_map = std::vector<uint16_t>(class_count);

		// class_isdisabled 按「槽位索引」访问（:575 用 get_corrected_class_index 结果、
		// :882 用 corrected_index），不是按 class id。旧版 enable_if_slot(Classes::*)
		// 直接拿 class id 当槽位，导致「龙神(EVAN=4)弹双刀(DUALBLADE=8)确认框」错位。
		// 改为：按 class_map 找每个可玩职业的真实槽位并放行，其余全灰（192 的 30 职业
		// 全部显示但只有 5 个可选，25 个用 buttonDisabled 置灰占位）。
		std::fill(class_isdisabled.begin(), class_isdisabled.end(), true);
		if (LoginSkinAssets::use_192())
		{
			// [192 整链] 192 模式：30 职业全部可选（type code = Classes 枚举值，
			// 服务端 JobType 表已逐一映射 Creator）。
			std::fill(class_isdisabled.begin(), class_isdisabled.end(), false);
		}
		else
		{
			const uint16_t playable[] = {
				Classes::EXPLORERS, Classes::CYGNUSKNIGHTS, Classes::ARAN,
				Classes::EVAN, Classes::DUALBLADE
			};
			for (uint16_t cls : playable)
			{
				for (uint16_t slot = 0; slot < class_count; slot++)
					if (class_map[slot] == cls)
						class_isdisabled[slot] = false;
			}
		}

		back = RaceSelect["Back"]["1"]["0"];
		backZero = RaceSelect["Back"]["2"]["0"];
		back_ani = RaceSelect["BackAni"];
		class_details_background = RaceSelect["Back1"]["0"]["0"];
		class_details_backgroundZero = RaceSelect["Back1"]["1"]["0"];

		Back2 = RaceSelect["Back2"];
		dot = Back2["dot"]["dot"];

		uint16_t node_index = 0;

		for (nl::node node : button)
		{
			std::string name = node.name();

			if (name == "intervalX" || name == "pos" || name == std::to_string(Classes::PINKBEAN) || name == std::to_string(Classes::YETI))
				continue;

			if (node_index >= class_count)
				break;

			class_map[node_index++] = std::stoi(name);
		}

		std::sort(class_map.begin(), class_map.begin() + class_count);

		for (uint16_t i = 0; i < class_count; i++)
		{
			uint16_t corrected_index = class_map[i];

			class_normal[i][false] = button[corrected_index]["normal"]["0"];
			class_normal[i][true] = button[corrected_index]["mouseOver"]["0"];

			class_disabled[i][false] = buttonDisabled[corrected_index]["normal"]["0"];
			class_disabled[i][true] = buttonDisabled[corrected_index]["mouseOver"]["0"];

			if (i == 9)
				class_background[i] = RaceSelect["Back0"][corrected_index]["99"];
			else
				class_background[i] = RaceSelect["Back0"][corrected_index]["0"];

			class_details[i] = Back2[corrected_index]["0"];
			class_title[i] = RaceSelect["Back3"][corrected_index]["0"];
		}

		buttons[Buttons::BtStart] = std::make_unique<MapleButton>(Common["BtStart"], Point<int16_t>(0, 1));
		buttons[Buttons::BtPreview] = std::make_unique<MapleButton>(Common["BtPreview"]);
		buttons[Buttons::BtMake] = std::make_unique<MapleButton>(RaceSelect["make"]);
		buttons[Buttons::BtLeftArrow] = std::make_unique<MapleButton>(RaceSelect["leftArrow"]);
		buttons[Buttons::BtRightArrow] = std::make_unique<MapleButton>(RaceSelect["rightArrow"]);

		for (size_t i = 0; i <= Buttons::CLASS0; i++)
			buttons[Buttons::CLASS0 + i] = std::make_unique<AreaButton>(get_class_pos(i), class_normal[0][true].get_dimensions());

		index_shift = 0;
		selected_index = 0;
		selected_class = class_index[selected_index];

		buttons[Buttons::BtLeftArrow]->set_state(Button::State::DISABLED);
	}

	void UIRaceSelect::draw(float inter) const
	{
		if (classic_mode)
		{
			for (uint16_t i = 0; i < CLASSIC_CLASS_COUNT; i++)
			{
				Point<int16_t> card_pos = position + classic_card_pos[i];
				bool selected = (i == selected_index);
				const bool use_local = classic_local_ok[i];

				if (use_local)
				{
					if (selected)
						classic_local_on[i].draw(card_pos);
					else if (mouseover[i])
						classic_local_over[i].draw(card_pos);
					else
						classic_local_normal[i].draw(card_pos);
				}
				else if (selected)
					classic_on_ani[i].draw(card_pos, inter);
				else if (mouseover[i])
					classic_card_over[i].draw(card_pos);
				else
					classic_card[i].draw(card_pos);

				const int16_t cw = use_local ? classic_local_normal[i].width() : classic_card[i].width();
				const int16_t ch = use_local ? classic_local_normal[i].height() : classic_card[i].height();
				// 标签画在卡面下方居中，便于区分回落贴图的龙神/双刀
				Point<int16_t> label_pos = card_pos + Point<int16_t>(
					static_cast<int16_t>(cw / 2),
					static_cast<int16_t>(ch + 4));
				if (cw <= 0)
					label_pos = card_pos + Point<int16_t>(60, 164);
				classic_card_label[i].draw(label_pos);
			}

			if (classic_local_ok[selected_index] && classic_local_text[selected_index].is_valid())
				classic_local_text[selected_index].draw(position + classic_text_pos);
			else
				classic_text[selected_index].draw(position + classic_text_pos);

			// IDA OnCreate canvas blit textGL @ (315, 52).
			if (classic_text_gl.is_valid())
				classic_text_gl.draw(position + Point<int16_t>(315, 52));

			// 左侧栏四块：屏幕绝对坐标，draw 传 (0,0) 不叠加相机 position。
			// 与上面的 if 同级，无条件绘制（避免被误读成 if 的单语句体）。
			rs_step.draw(Point<int16_t>(0, 0), inter);
			rs_world_box.draw(Point<int16_t>(0, 0), inter);
			rs_world_name.draw(Point<int16_t>(99, 111));
			rs_channel.draw(Point<int16_t>(99, 127));
			version.draw(version_pos - Point<int16_t>(0, 5));

			UIElement::draw_buttons(inter);
			return;
		}

		uint16_t corrected_index = get_corrected_class_index(selected_class);

		if (selected_class == Classes::ZERO)
			backZero.draw(position);
		else
			back.draw(position);

		UIElement::draw_sprites(inter);

		version.draw(version_pos - Point<int16_t>(0, 5));

		class_background[corrected_index].draw(position);

		if (selected_class == Classes::ZERO)
			class_details_backgroundZero.draw(position);
		else
			class_details_background.draw(position);

		class_details[corrected_index].draw(position);
		class_title[corrected_index].draw(position);

		for (nl::node node : hotlist)
		{
			if (node.get_integer() == selected_class)
			{
				if (selected_class == Classes::ZERO)
					hotlabelZero.draw(position, inter);
				else
					hotlabel.draw(position, inter);

				break;
			}
		}

		for (nl::node node : newlist)
		{
			if (node.get_integer() == selected_class)
			{
				newlabel.draw(position - Point<int16_t>(1, 0), inter);
				break;
			}
		}

		for (uint16_t i = 0; i < INDEX_COUNT; i++)
		{
			uint16_t cur_index = class_index[i];
			uint16_t cur_class = get_corrected_class_index(cur_index);

			bool selected = mouseover[i];
			bool disabled = class_isdisabled[cur_class];
			auto& found_class = disabled ? class_disabled : class_normal;
			Point<int16_t> button_pos = get_class_pos(i);
			Point<int16_t> pos_adj = (disabled && !selected) ? Point<int16_t>(0, 2) : Point<int16_t>(0, 0);
			found_class[cur_class][selected].draw(position + button_pos + pos_adj);

			for (nl::node node : hotlist)
			{
				if (node.get_integer() == cur_index)
				{
					hotbtn.draw(position + button_pos + hotbtnPos, inter);
					break;
				}
			}

			for (nl::node node : newlist)
			{
				if (node.get_integer() == cur_index)
				{
					newbtn.draw(position + button_pos + newbtnPos, inter);
					break;
				}
			}
		}

		nl::node dot_pos = Back2[corrected_index]["dot"];

		if (dot_pos)
		{
			dot.draw(DrawArgument(Point<int16_t>(dot_pos["pos_ctrl"][dot_pos["ctrl"]])));
			dot.draw(DrawArgument(Point<int16_t>(dot_pos["pos_def"][dot_pos["def"]])));
			dot.draw(DrawArgument(Point<int16_t>(dot_pos["pos_pow"][dot_pos["pow"]])));
			dot.draw(DrawArgument(Point<int16_t>(dot_pos["pos_spd"][dot_pos["spd"]])));
		}

		UIElement::draw_buttons(inter);

		back_ani.draw(position, inter);
	}

	void UIRaceSelect::update()
	{
		UIElement::update();

		if (classic_mode)
		{
			for (uint16_t i = 0; i < CLASSIC_CLASS_COUNT; i++)
				classic_on_ani[i].update();
			return;
		}

		hotlabel.update();
		hotlabelZero.update();
		newlabel.update();
		hotbtn.update();
		newbtn.update();

		if (selected_class == Classes::ZERO)
			buttons[Buttons::BtMake]->set_position(position + posZero);
		else
			buttons[Buttons::BtMake]->set_position(position + pos);

		back_ani.update();
	}

	Cursor::State UIRaceSelect::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		for (auto& btit : buttons)
		{
			if (btit.second->is_active() && btit.second->bounds(position).contains(cursorpos))
			{
				if (btit.second->get_state() == Button::State::NORMAL)
				{
					Sound(Sound::Name::BUTTONOVER).play();

					if (btit.first >= Buttons::CLASS0)
						mouseover[btit.first - Buttons::CLASS0] = true;

					btit.second->set_state(Button::State::MOUSEOVER);
				}
				else if (btit.second->get_state() == Button::State::MOUSEOVER)
				{
					if (clicked)
					{
						Sound(Sound::Name::BUTTONCLICK).play();

						btit.second->set_state(button_pressed(btit.first));
					}
					else
					{
						if (btit.first >= Buttons::CLASS0)
							mouseover[btit.first - Buttons::CLASS0] = true;
					}
				}
			}
			else if (btit.second->get_state() == Button::State::MOUSEOVER)
			{
				if (btit.first >= Buttons::CLASS0)
					mouseover[btit.first - Buttons::CLASS0] = false;

				btit.second->set_state(Button::State::NORMAL);
			}
		}

		return Cursor::State::LEAF;
	}

	void UIRaceSelect::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (!pressed)
			return;

		if (escape)
		{
			show_charselect();
			return;
		}

		if (classic_mode)
		{
			if (keycode == KeyAction::Id::LEFT || keycode == KeyAction::Id::UP)
			{
				uint16_t next = (selected_index + CLASSIC_CLASS_COUNT - 1) % CLASSIC_CLASS_COUNT;
				select_classic_class(next);
			}
			else if (keycode == KeyAction::Id::RIGHT || keycode == KeyAction::Id::DOWN)
			{
				uint16_t next = (selected_index + 1) % CLASSIC_CLASS_COUNT;
				select_classic_class(next);
			}
			else if (keycode == KeyAction::Id::RETURN)
			{
				button_pressed(Buttons::BtMake);
			}
			return;
		}

		if (keycode == KeyAction::Id::LEFT || keycode == KeyAction::Id::DOWN)
		{
			if (buttons[Buttons::BtLeftArrow]->get_state() == Button::State::NORMAL)
				button_pressed(Buttons::BtLeftArrow);
		}
		else if (keycode == KeyAction::Id::RIGHT || keycode == KeyAction::Id::UP)
		{
			if (buttons[Buttons::BtRightArrow]->get_state() == Button::State::NORMAL)
				button_pressed(Buttons::BtRightArrow);
		}
		else if (keycode == KeyAction::Id::RETURN)
		{
			button_pressed(Buttons::BtMake);
		}
		else if (keycode == 'S' || keycode == 's' || keycode == 'T' || keycode == 't')
		{
			
		}
		else if (keycode == 'M' || keycode == 'm')
		{
			button_pressed(Buttons::BtMake);
		}
		// D23: 删除 C 键运行时翻转 classic_mode 的调试后门——它与 ui.create_char
		// 配置开关冲突，仅翻标志不重建控件会让页1/页2 状态分裂。模式只由配置决定。
	}

	UIElement::Type UIRaceSelect::get_type() const
	{
		return TYPE;
	}

	bool UIRaceSelect::check_name(std::string name) const
	{
		nl::node ForbiddenName = nl::nx::Etc["ForbiddenName.img"];

		for (std::string forbiddenName : ForbiddenName)
		{
			std::string lName = to_lower(name);
			std::string fName = to_lower(forbiddenName);

			if (lName.find(fName) != std::string::npos)
				return false;
		}

		return true;
	}

	void UIRaceSelect::send_naming_result(bool nameused)
	{
		// [192 整链] 192 模式：命名回包直接转给通用创角窗（TYPE=CLASSCREATION）。
		if (LoginSkinAssets::use_192())
		{
			if (auto creation = UI::get().get_element<UICommonCreation>())
				creation->send_naming_result(nameused);
			return;
		}
		if (selected_class == Classes::EXPLORERS)
		{
			if (auto explorercreation = UI::get().get_element<UIExplorerCreation>())
				explorercreation->send_naming_result(nameused);
		}
		else if (selected_class == Classes::CYGNUSKNIGHTS)
		{
			if (auto cygnuscreation = UI::get().get_element<UICygnusCreation>())
				cygnuscreation->send_naming_result(nameused);
		}
		else if (selected_class == Classes::ARAN)
		{
			if (auto arancreation = UI::get().get_element<UIAranCreation>())
				arancreation->send_naming_result(nameused);
		}
		else if (selected_class == Classes::EVAN)
		{
			if (auto evancreation = UI::get().get_element<UIEvanCreation>())
				evancreation->send_naming_result(nameused);
		}
		else if (selected_class == Classes::DUALBLADE)
		{
			if (auto dualcreation = UI::get().get_element<UIDualBladeCreation>())
				dualcreation->send_naming_result(nameused);
		}
	}

	void UIRaceSelect::enter_creation()
	{
		Sound(Sound::Name::SCROLLUP).play();
		deactivate();

		LoginUiAssets::log_info(std::string("[RaceSelect] enter creation class=") + std::to_string(selected_class));

		// [192 整链] 192 模式：任意职业走通用创角，job = 100000 + type code（type code 即
		// Classes 枚举数值，与 197 JobType.type / 192 order 一致）。外观节点缺失由
		// UICommonCreation 回落 adventurer 模板。083 模式仍走原 5 个派生类，零回归。
		if (LoginSkinAssets::use_192())
		{
			// [192 整链] 外观模板先用冒险家（classType="000"）作占位，真正的职业由
			// packetJob=100000+type code 传给服务端 JobType 表；192 各职业专属外观
			// 待后续按 MakeCharInfo192.img 的 job-id 键逐一映射（当前非阻塞）。
			// 用 "000" 而非 type code 作键，保证 className=adventurer、vCanvasCount=6、
			// 外观池非空，避免空模板崩页。
			std::string classType = "000";
			int32_t packetJob = 100000 + static_cast<int32_t>(selected_class);
			UI::get().emplace<UICommonCreation>(classType, packetJob);
			return;
		}

		if (selected_class == Classes::EXPLORERS)
			UI::get().emplace<UIExplorerCreation>();
		else if (selected_class == Classes::CYGNUSKNIGHTS)
			UI::get().emplace<UICygnusCreation>();
		else if (selected_class == Classes::ARAN)
			UI::get().emplace<UIAranCreation>();
		else if (selected_class == Classes::EVAN)
			UI::get().emplace<UIEvanCreation>();
		else if (selected_class == Classes::DUALBLADE)
			UI::get().emplace<UIDualBladeCreation>();
	}

	void UIRaceSelect::select_classic_class(uint16_t index)
	{
		if (index >= CLASSIC_CLASS_COUNT)
			return;

		if (index != selected_index)
			Sound(Sound::Name::RACESELECT).play();

		for (uint16_t i = 0; i < CLASSIC_CLASS_COUNT; i++)
			mouseover[i] = (i == index);

		selected_index = index;
		selected_class = classic_classes[index];
		LoginUiAssets::log_info(
			std::string("[RaceSelect] classic select index=") + std::to_string(index)
			+ " class=" + std::to_string(selected_class));
	}

	Button::State UIRaceSelect::button_pressed(uint16_t buttonid)
	{
		if (classic_mode && buttonid == Buttons::BtPreview)
		{
			// 左侧栏「查看所有角色」：VIEW_ALL_CHAR(13)，与 UIWorldSelect 一致。
			ViewAllCharPacket().dispatch();
			return Button::State::NORMAL;
		}
		
		if (buttonid == Buttons::BtStart)
		{
			show_worldselect();
			return Button::State::NORMAL;
		}

		if (classic_mode)
		{
			if (buttonid == Buttons::BtMake)
			{
				LoginUiAssets::log_info("[RaceSelect] classic BtSelect pressed");
				enter_creation();
				return Button::State::NORMAL;
			}

			if (buttonid >= Buttons::CLASS0 && buttonid < Buttons::CLASS0 + CLASSIC_CLASS_COUNT)
			{
				uint16_t index = buttonid - Buttons::CLASS0;

				if (index == selected_index)
				{
					LoginUiAssets::log_info(
						std::string("[RaceSelect] classic re-click index=") + std::to_string(index));
					enter_creation();
				}
				else
				{
					select_classic_class(index);
				}

				return Button::State::IDENTITY;
			}

			return Button::State::DISABLED;
		}

		if (buttonid == Buttons::BtPreview)
		{
			show_charselect();
			return Button::State::NORMAL;
		}

		if (buttonid == Buttons::BtMake)
		{
			uint16_t corrected_index = get_corrected_class_index(selected_class);

			std::function<void()> okhandler = [&, corrected_index]()
			{
				if (!class_isdisabled[corrected_index])
					enter_creation();
			};

			UI::get().emplace<UIClassConfirm>(selected_class, class_isdisabled[corrected_index], okhandler);
			return Button::State::NORMAL;
		}

		if (buttonid == Buttons::BtLeftArrow)
		{
			uint16_t new_index = selected_index - 1;

			if (selected_index - index_shift == 0)
			{
				index_shift--;

				class_index[0] = order[new_index + 5 - Buttons::CLASS0];
				class_index[1] = order[new_index + 6 - Buttons::CLASS0];
				class_index[2] = order[new_index + 7 - Buttons::CLASS0];
				class_index[3] = order[new_index + 8 - Buttons::CLASS0];
				class_index[4] = order[new_index + 9 - Buttons::CLASS0];
				class_index[5] = order[new_index + 10 - Buttons::CLASS0];
			}

			select_class(new_index);
			return Button::State::IDENTITY;
		}

		if (buttonid == Buttons::BtRightArrow)
		{
			uint16_t new_index = selected_index + 1;
			uint16_t selected = class_index[selected_index - index_shift];

			if (selected == class_index[5])
			{
				index_shift++;

				class_index[0] = order[new_index + 0 - Buttons::CLASS0];
				class_index[1] = order[new_index + 1 - Buttons::CLASS0];
				class_index[2] = order[new_index + 2 - Buttons::CLASS0];
				class_index[3] = order[new_index + 3 - Buttons::CLASS0];
				class_index[4] = order[new_index + 4 - Buttons::CLASS0];
				class_index[5] = order[new_index + 5 - Buttons::CLASS0];
			}

			select_class(new_index);
			return Button::State::IDENTITY;
		}

		if (buttonid >= Buttons::CLASS0)
		{
			uint16_t index = buttonid - Buttons::CLASS0 + index_shift;
			select_class(index);
			return Button::State::IDENTITY;
		}

		return Button::State::DISABLED;
	}

	void UIRaceSelect::select_class(uint16_t index)
	{
		uint16_t previous_index = selected_index;
		selected_index = index;

		if (previous_index != selected_index)
		{
			Sound(Sound::Name::RACESELECT).play();

			uint16_t previous = previous_index - index_shift;

			mouseover[previous] = false;
			buttons[previous + Buttons::CLASS0]->set_state(Button::State::NORMAL);

			uint16_t selected = selected_index - index_shift;

			selected_class = class_index[selected];
			mouseover[selected] = true;

			if (selected_class == Classes::KINESIS)
			{
				nl::node node = bgm[selected_class];
				std::string found_bgm = node["bgm"];
				std::size_t found_img = found_bgm.find(".img");

				if (found_img == std::string::npos)
				{
					std::size_t found_slash = found_bgm.find('/');

					if (found_slash != std::string::npos)
					{
						found_bgm.insert(found_slash, ".img");
						Music(found_bgm).play();
					}
				}
			}
			else if (class_index[previous] == Classes::KINESIS)
			{
				std::string login_bgm = Configuration::get().get_login_music_newtro();

#ifdef USE_NX
				if (nl::nx::Sound002.resolve(login_bgm).data_type() != nl::node::type::audio
					&& nl::nx::Sound.resolve(login_bgm).data_type() != nl::node::type::audio)
				{
					login_bgm = Configuration::get().get_login_music();
				}
#endif

				Music(login_bgm).play();
			}
		}
		else
		{
			button_pressed(Buttons::BtMake);
		}

		if (selected_index > 0)
			buttons[Buttons::BtLeftArrow]->set_state(Button::State::NORMAL);
		else
			buttons[Buttons::BtLeftArrow]->set_state(Button::State::DISABLED);

		if (selected_index < order.size() - 1)
			buttons[Buttons::BtRightArrow]->set_state(Button::State::NORMAL);
		else
			buttons[Buttons::BtRightArrow]->set_state(Button::State::DISABLED);
	}

	void UIRaceSelect::show_charselect()
	{
		Sound(Sound::Name::SCROLLUP).play();

		if (LoginBackground::get().available())
			LoginBackground::get().set_step(2);

		UI::get().remove(UIElement::Type::RACESELECT);

		UI::get().activate_after_transition(UIElement::Type::CHARSELECT);
	}

	void UIRaceSelect::show_worldselect()
	{
		Sound(Sound::Name::SCROLLUP).play();

		if (LoginBackground::get().available())
			LoginBackground::get().set_step(1);

		// 复位世界选择残留态（频道展开/卷轴动画），否则从职业团页返回时
		// 直接落在「频道选择页」而非世界列表态（与建角页 BtStart 同口径）。
		if (auto worldselect = UI::get().get_element<UIWorldSelect>())
			worldselect->remove_selected();

		UI::get().remove(UIElement::Type::RACESELECT);
		UI::get().remove(UIElement::Type::CHARSELECT);

		UI::get().activate_after_transition(UIElement::Type::WORLDSELECT);
	}

	Point<int16_t> UIRaceSelect::get_class_pos(size_t index) const
	{
		uint16_t x_adj = index * buttonIntervalX;
		return buttonPos + Point<int16_t>(x_adj, 0);
	}

	std::string UIRaceSelect::to_lower(std::string value) const
	{
		std::transform(value.begin(), value.end(), value.begin(), ::tolower);
		return value;
	}

	uint16_t UIRaceSelect::get_corrected_class_index(uint16_t index) const
	{
		for (uint16_t i = 0; i < class_count; i++)
			if (index == class_map[i])
				return i;

		// D18: 旧实现未命中时返回原始 class id（如 1000/2001），调用方按它索引
		// class_background/class_details/Back2/class_isdisabled（大小 INDEX_COUNT=6）
		// 会越界读脏内存甚至崩溃。未命中一律回退到合法槽位 0。
		LOG(LOG_DEBUG, "Failed to find corrected class index, fallback to 0 (was " << index << ")");
		return 0;
	}
}

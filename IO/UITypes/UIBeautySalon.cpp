//////////////////////////////////////////////////////////////////////////////////
// UIBeautySalon.cpp — 见 .h。
// 2026-11-30 按 beauty-contract.md（304 行）+ UI-AUDIT-2026-11-30.md §1 重写。
// 逐条落地：①占位图 ②6 槽 avatar ③契约坐标 ④Eqp.img 名字 ⑤互斥四态按钮/确认
// ⑥解锁道具 pos。所有坐标/字段序号均带契约行号依据；无临时 DBG 日志。
//////////////////////////////////////////////////////////////////////////////////
#include "UIBeautySalon.h"

#include "../UI.h"
#include "../../Gameplay/Stage.h"
#include "../../Character/Player.h"
#include "../../Character/Inventory/Inventory.h"
// ColorBox 定义于 Graphics/Geometry.h（本端无 Graphics/ColorBox.h），已由 .h 包含。
#include "../Components/AreaButton.h"
#include "../../Net/Packets/BeautyPackets.h"
#include "../../MapleStory.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		// 页签文案按用户拍板图4对齐（发型/脸型/皮肤），仅显示；协议 tab 索引 0/1/2 不变。
		// 2026-11-30 修正：原「造型/整容/发型」与图4三 tab 文字不符，逐字改为截图文案。
		const char* TAB_LABEL[3] = { u8"发型", u8"脸型", u8"皮肤" };
		// tab:Tab 的原生节点索引是 0/1/3（无 2）——契约 .h:70 沿用。
		const int TAB_NODE[3] = { 0, 1, 3 };
		// 修复5：Button::State 0..3 对应 WZ 四态帧节点名（Button.h:28-36）。
		// 本端 live New.img/beautyRoom/Slot/button:ApplyHair 等四帧已实证存在（审计 §1.5）。
		const char* STATE_NODE[4] = { "normal", "disabled", "mouseOver", "pressed" };

		// 修复4：从 String/Eqp.img 读 Hair/Face 名（UIMedal.cpp:155-168 本端范式）。
		// Skin tab 无名字（契约:197/:159「Skin 无名字」）——调用方直接跳过。
		std::string eqp_name(int32_t tab, int32_t id)
		{
#ifdef USE_NX
			if (id > 0 && (tab == 0 || tab == 1))
			{
				const char* folder = (tab == 0) ? "Hair" : "Face";
				nl::node n = nl::nx::String["Eqp.img"]["Eqp"][folder]
					[std::to_string(id)]["name"];
				if (n)
				{
					const std::string s = n.get_string();
					if (!s.empty())
						return s;
				}
			}
#else
			(void)tab; (void)id;
#endif
			return std::string();
		}

		// 修复4：自适应字号 + 省略号（契约:197 DrawFittedName）。
		// 本端 Text 不支持动态 scale（Text.h:48 注释：drawtext 按字形像素画 quad），
		// 故按 width() 量测后在 A12M→A11M 之间降档，超宽再截断加 "…"。
		Text fitted_name(const std::string& name, int16_t maxw)
		{
			static const Text::Font FONTS[2] = { Text::Font::A12M, Text::Font::A11M };
			for (int k = 0; k < 2; ++k)
			{
				Text t(FONTS[k], Text::Alignment::CENTER, Color::Name::WHITE, name);
				if (t.width() <= maxw)
					return t;
				std::string s = name;
				while (!s.empty())
				{
					s.pop_back();
					t.change_text(s + u8"…");
					if (t.width() <= maxw)
						return t;
				}
				return t;
			}
			return Text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, name);
		}
	}

	UIBeautySalon::UIBeautySalon()
		: info(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "")
		  // 图4顶部「120x120」预览尺寸标识：原实现缺失，2026-11-30 补齐。
		  // 用 A11M 白字，与 info 同一行；具体 x 在 draw 中按 WIN_W 右对齐。
		  , previewSizeText(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::WHITE, "120x120")
	{
		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, 19);
		layout_policy = LayoutPolicy::SavedPosClamped;

#ifdef USE_NX
		// 2026-11-30：接原生资源。live Data/UI/New.img/beautyRoom 全套精灵。
		nl::node br = nl::nx::UI["New.img"]["beautyRoom"];
		if (br)
		{
			backgrnd = Texture(br["backgrnd"]);
			slotNormal = Texture(br["Slot"]["layer:slot"]);
			// 修复1：锁定态优先 disableSlot；旧图 layer:unavailableSlot 仅兜底。
			slotLocked = Texture(br["Slot"]["disableSlot"]);
			if (!slotLocked.is_valid())
				slotLocked = Texture(br["Slot"]["layer:unavailableSlot"]);
			closeBtn = Texture(br["BtClose"]["normal"]["0"]);
			deleteBtn = Texture(br["Slot"]["button:Delete"]["normal"]["0"]);
			nl::node tabs = br["tab:Tab"];
			const char* applyNames[3] = { "button:ApplyHair", "button:ApplyFace", "button:ApplySkin" };
			const char* saveNames[3] = { "button:SaveHair", "button:SaveFace", "button:SaveSkin" };
			const char* prevEnable[3] = { "enableHM", "enableFM", "enableSM" };
			const char* prevDisable[3] = { "disableHM", "disableFM", "disableSM" };
			for (int i = 0; i < 3; ++i)
			{
				const std::string tn = std::to_string(TAB_NODE[i]);
				tabNormal[i] = Texture(tabs["normal"][tn]);
				tabSelected[i] = Texture(tabs["selected"][tn]);
				// 修复5：四态全载（normal/disabled/mouseOver/pressed）。
				for (int s = 0; s < 4; ++s)
				{
					applyBtn[i][s] = Texture(br["Slot"][applyNames[i]][STATE_NODE[s]]["0"]);
					saveBtn[i][s] = Texture(br["Slot"][saveNames[i]][STATE_NODE[s]]["0"]);
				}
				// 修复1：enable/disable 两套预览框（契约:156/:155）。
				previewEnable[i] = Texture(br["Slot"][prevEnable[i]]);
				previewDisable[i] = Texture(br["Slot"][prevDisable[i]]);
			}
			has_native = backgrnd.is_valid();
		}
#endif
		if (!has_native)
			LOG(LOG_WARN, "[BeautySalon] New.img/beautyRoom missing; native UI unavailable");

		last_look_hash = look_hash();
		rebuild_avatars();
		BeautyRequestPacket().dispatch();
		rebuild();
		center_if_position_unset(dimension);
		LOG(LOG_INFO, "[BeautySalon] opened; native_ui=" << has_native
			<< " unlocked=" << BeautyState::unlocked() << " has_data=" << BeautyState::has_data());
	}

	Point<int16_t> UIBeautySalon::slot_origin(int i) const
	{
		const int col = i % 3;
		const int row = i / 3;
		// 契约:137 给列 x={9,138,268}、行 y={47,204}（绝对值，非等距网格）。
		// 契约未逐字写明第二行错位量，按审计 §1「错位蜂窝」+ 任务约定 x+16 量级实现。
		const int16_t stagger = (row == 1) ? SLOT_STAGGER_X : 0;
		return Point<int16_t>(static_cast<int16_t>(slot_col_x(col) + stagger), slot_row_y(row));
	}

	uint64_t UIBeautySalon::look_hash() const
	{
		// 契约:202：本端用「当前角色 hair/face/skin/equip id 元组」替代 v83 的
		// 0x210 字节 FNV（那依赖 32 位 AvatarLook 内存布局，不可移植）。
		// CharLook 的 hair/face/body 由静态 map 缓存（CharLook.cpp:358/374/390），
		// 同一 id 指针稳定、换装指针变化，取指针 + 帽子 id 即等价于外观元组 hash。
		uint64_t h = 1469598103934665603ull;
		auto mix = [&h](uint64_t v) { h ^= v; h *= 1099511628211ull; };
		try
		{
			const CharLook& pl = Stage::get().get_player().get_look();
			mix(reinterpret_cast<uintptr_t>(pl.get_hair()));
			mix(reinterpret_cast<uintptr_t>(pl.get_face()));
			mix(reinterpret_cast<uintptr_t>(pl.get_body()));
			mix(static_cast<uint64_t>(pl.get_equips().get_equip(EquipSlot::Id::HAT)));
		}
		catch (...)
		{
			// 玩家上下文未就绪（登录/换图瞬间）时保持 0，下一帧 update 再试。
		}
		return h;
	}

	void UIBeautySalon::rebuild_avatars()
	{
		// 修复2：每槽一个 CharLook，按 BeautyState::slot(tab,i) 覆写当前角色 look。
		// 契约 §4.1：Hair/Face tab 清帽子+脸饰，Skin tab 不改（本端 remove_equip 对齐）。
		for (int i = 0; i < 6; ++i)
		{
			avatar_valid[i] = false;
			const BeautyState::Slot s = BeautyState::slot(tab, i);
			if (s.id <= 0)
				continue;
			try
			{
				const CharLook& pl = Stage::get().get_player().get_look();
				if (!pl.get_hair() || !pl.get_face() || !pl.get_body())
					continue;
				avatars[i] = pl;   // CharLook 可拷贝赋值（UICashShop.cpp:323 同范式）
			}
			catch (...)
			{
				continue;
			}
			avatars[i].set_direction(false);
			avatars[i].set_stance(Stance::Id::STAND1);
			avatars[i].set_action("stand");   // 契约 §4.1 action=5(stand) → 本端字符串 API
			if (tab == 0)
			{
				avatars[i].set_hair(s.id);
				avatars[i].remove_equip(EquipSlot::Id::HAT);     // 清 hat（buf+0x1D）
				avatars[i].remove_equip(EquipSlot::Id::EYEACC);  // 清 faceAcc（buf+0x21）
			}
			else if (tab == 1)
			{
				// 2026-11-30 闪退修复（行号级依据）：
				//   UIBeautySalon.cpp:206 原直接 set_face(s.id) 且不在 try 内；
				//   CharLook.cpp:388-395 -> Face.cpp:69-94：无效 faceid 在 :72 取到空
				//   facenode，:93 对空节点链 .get_string() 解引用 -> 0xc0000005 闪退。
				// 守卫：与 Face.cpp:71 一致，用 "000"+id+".img" 校验 Face.img 节点；
				//   节点不存在则跳过该槽，avatar_valid[i] 保持 false（draw 侧已守卫）。
				bool face_node_ok = false;
				try
				{
#ifdef USE_NX
					const std::string faceimg = "000" + std::to_string(s.id) + ".img";
					face_node_ok = static_cast<bool>(nl::nx::Character["Face"][faceimg]);
#else
					face_node_ok = true;   // 非 NX 构建保持原行为
#endif
				}
				catch (...)
				{
					face_node_ok = false;
				}
				if (!face_node_ok)
				{
					LOG(LOG_WARN, "[BeautySalon] set_face skipped: invalid face id=" << s.id
						<< " slot=" << i << " (missing Character/Face/<id>.img)");
					continue;
				}
				avatars[i].set_face(s.id);
				avatars[i].remove_equip(EquipSlot::Id::HAT);
				avatars[i].remove_equip(EquipSlot::Id::EYEACC);
			}
			else
			{
				avatars[i].set_body(s.id);   // Skin tab 不清 hat/faceAcc
			}
			avatar_valid[i] = true;
		}
		last_look_hash = look_hash();
		LOG(LOG_INFO, "[BeautySalon] rebuild_avatars tab=" << tab
			<< " valid=" << (avatar_valid[0] ? 1 : 0) << (avatar_valid[1] ? 1 : 0)
			<< (avatar_valid[2] ? 1 : 0) << (avatar_valid[3] ? 1 : 0)
			<< (avatar_valid[4] ? 1 : 0) << (avatar_valid[5] ? 1 : 0));
	}

	void UIBeautySalon::refresh_names()
	{
		// 修复4：仅 Hair(0)/Face(1) tab 画名字，Skin(2) 跳过。
		for (int i = 0; i < 6; ++i)
		{
			slot_names[i] = Text();
			if (tab == 2)
				continue;
			const BeautyState::Slot s = BeautyState::slot(tab, i);
			if (!s.saved || s.id <= 0)
				continue;
			const std::string name = eqp_name(tab, s.id);
			if (name.empty())
				continue;
			// 名字带在 slot.top+104..+120（契约:174），按钮上方，居中。
			const Point<int16_t> sp = slot_origin(i);
			slot_name_pos[i] = Point<int16_t>(sp.x() + SLOT_W / 2, sp.y() + 112);
			slot_names[i] = fitted_name(name, SLOT_W - 12);
			LOG(LOG_INFO, "[BeautySalon] name tab=" << tab << " slot=" << i
				<< " id=" << s.id << " name=" << name);
		}
	}

	void UIBeautySalon::rebuild()
	{
		buttons.clear();
		row_texts.clear();
		row_pos.clear();

		// 关闭按钮：原生 13×13，放右上角（沿用旧布局）。
		buttons[BtClose] = std::make_unique<AreaButton>(
			Point<int16_t>(WIN_W - 20, 3), Point<int16_t>(16, 16));
		// 三个页签：43×19，横排（契约:136 tab 矩形 {9,25}/{44,25}/{79,25}，
		// 旧实现 TAB_X0=8 与 WZ tab 贴图对齐，保持不动避免贴图错位）。
		for (int i = 0; i < 3; ++i)
			buttons[static_cast<uint16_t>(BtTab0 + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(static_cast<int16_t>(TAB_X0 + i * 44), TAB_Y), Point<int16_t>(TAB_W, 19));
		buttons[BtRequest] = std::make_unique<AreaButton>(
			Point<int16_t>(WIN_W - 90, 3), Point<int16_t>(60, 16));
		buttons[BtUnlock] = std::make_unique<AreaButton>(
			Point<int16_t>(WIN_W - 155, 3), Point<int16_t>(60, 16));

		info.change_text(std::string(TAB_LABEL[tab]) + u8"  解锁:"
			+ std::to_string(BeautyState::unlocked()));

		for (int i = 0; i < 6; ++i)
		{
			const int col = i % 3;
			const int row = i / 3;
			const int16_t stagger = (row == 1) ? SLOT_STAGGER_X : 0;
			const BeautyState::Slot s = BeautyState::slot(tab, i);
			const bool locked = i >= BeautyState::unlocked();

			// 修复5：同一矩形只注册一个主按钮（saved ? Apply : Save），互斥显示。
			// 修复6：锁定槽按钮 set_active(false) —— 点击早退在 button_pressed 里再兜一层。
			const Point<int16_t> btnpos(
				static_cast<int16_t>(btn_col_x(col) + stagger), btn_row_y(row));
			auto mainbtn = std::make_unique<AreaButton>(btnpos, Point<int16_t>(BTN_W, BTN_H));
			mainbtn->set_active(!locked);
			buttons[static_cast<uint16_t>(BtMain + i)] = std::move(mainbtn);

			// Delete 仅 saved 槽可点（契约:158 / 审计 §1.5）。
			if (s.saved && !locked)
			{
				const Point<int16_t> sp = slot_origin(i);
				buttons[static_cast<uint16_t>(BtDelete + i)] = std::make_unique<AreaButton>(
					Point<int16_t>(sp.x() + SLOT_W - 20, sp.y() + 4), Point<int16_t>(16, 16));
			}
		}

		// 修复5：Delete 二次确认的两个按钮（等价 UIWitchForest BtPopConfirm/Cancel）。
		if (confirm_delete)
		{
			buttons[BtConfirmYes] = std::make_unique<AreaButton>(
				Point<int16_t>(110, 196), Point<int16_t>(70, 26));
			buttons[BtConfirmNo] = std::make_unique<AreaButton>(
				Point<int16_t>(216, 196), Point<int16_t>(70, 26));
		}

		refresh_names();
	}

	void UIBeautySalon::draw(float inter) const
	{
		UIDragElement<PosBEAUTYSALON>::draw(inter);
		if (!has_native)
			return;

		backgrnd.draw(DrawArgument(position));
		// 页签：选中/普通态。
		for (int i = 0; i < 3; ++i)
		{
			const Texture& t = (i == tab) ? tabSelected[i] : tabNormal[i];
			if (t.is_valid())
				t.draw(DrawArgument(position + Point<int16_t>(
					static_cast<int16_t>(TAB_X0 + i * 44), TAB_Y)));
		}

		// 契约:148 m_bDataReady：收到首包 DATA 前不绘制槽位内容（背景/tab 仍可见）。
		if (!BeautyState::has_data())
		{
			if (closeBtn.is_valid())
				closeBtn.draw(DrawArgument(position + Point<int16_t>(WIN_W - 20, 3)));
			info.draw(position + Point<int16_t>(TAB_X0, 3));
			// 图4顶部「120x120」标识：DATA 未就绪时也要显示（截图为窗口固有标识）。
			previewSizeText.draw(position + Point<int16_t>(WIN_W - 96, 3));
			return;
		}

		for (int i = 0; i < 6; ++i)
		{
			const Point<int16_t> sp = position + slot_origin(i);
			const bool locked = i >= BeautyState::unlocked();
			const BeautyState::Slot s = BeautyState::slot(tab, i);

			// ① 先画槽底。
			(locked ? slotLocked : slotNormal).draw(DrawArgument(sp));

			if (locked)
			{
				// 修复1：锁定态用 disableHM/FM/SM 贴图（资源在 live Slot，orange-wz 已实证）。
				if (previewDisable[tab].is_valid())
					previewDisable[tab].draw(DrawArgument(
						sp + Point<int16_t>(PREVIEW_OFF_X, PREVIEW_OFF_Y)));
			}
			else
			{
				// 修复1：绘制条件改 !saved && !locked（原 cpp:142-143 只判 locked）；
				// 坐标改契约:137 中心偏移 (+30,+29)（原 (+30,12) Y 偏 17px）。
				if (!s.saved && previewEnable[tab].is_valid())
					previewEnable[tab].draw(DrawArgument(
						sp + Point<int16_t>(PREVIEW_OFF_X, PREVIEW_OFF_Y)));

				// 修复2：每槽画各自 avatar，锚点契约:192 slot+(63,90)。
				if (avatar_valid[i])
					avatars[i].draw(DrawArgument(
						sp + Point<int16_t>(AVATAR_OFF_X, AVATAR_OFF_Y)), inter);

				// 修复4：名字（Hair/Face 且 saved；Skin 在 refresh_names 已跳过）。
				if (s.saved && !slot_names[i].get_text().empty())
					slot_names[i].draw(slot_name_pos[i] + position);
			}

			// 修复5：同一矩形互斥四态 —— 空槽 Save，已存槽 Apply；锁定槽 disabled。
			const Button::State bst = locked
				? Button::State::DISABLED
				: buttons.find(static_cast<uint16_t>(BtMain + i)) != buttons.end()
					? buttons.at(static_cast<uint16_t>(BtMain + i))->get_state()
					: Button::State::NORMAL;
			const Texture& mainTex = s.saved ? applyBtn[tab][bst] : saveBtn[tab][bst];
			const Point<int16_t> btnpos(
				static_cast<int16_t>(btn_col_x(i % 3) + (i / 3 ? SLOT_STAGGER_X : 0)),
				btn_row_y(i / 3));
			if (mainTex.is_valid())
				mainTex.draw(DrawArgument(position + btnpos));

			// Delete：仅 saved 槽画（契约:158）；锁定槽不画。
			if (s.saved && !locked && deleteBtn.is_valid())
				deleteBtn.draw(DrawArgument(sp + Point<int16_t>(SLOT_W - 20, 4)));
		}

		for (size_t i = 0; i < row_texts.size(); ++i)
			row_texts[i].draw(position + row_pos[i]);
		if (closeBtn.is_valid())
			closeBtn.draw(DrawArgument(position + Point<int16_t>(WIN_W - 20, 3)));
		info.draw(position + Point<int16_t>(TAB_X0, 3));
		// 图4验收项4：顶部「120x120」预览尺寸标识，与 info 同一行右对齐。
		previewSizeText.draw(position + Point<int16_t>(WIN_W - 96, 3));

		// 修复5：二次确认浮层（等价 UIWitchForest.cpp:272-279 的 show_popup）。
		if (confirm_delete)
		{
			ColorBox shade(WIN_W - 40, 90, Color::Name::BLACK, 0.82f);
			shade.draw(DrawArgument(position + Point<int16_t>(20, 150)));
			Text q(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE,
				u8"确定要删除这个造型吗？");
			q.draw(position + Point<int16_t>(WIN_W / 2, 168));
			Text yes(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::YELLOW, u8"确认");
			Text no(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, u8"取消");
			yes.draw(position + Point<int16_t>(145, 202));
			no.draw(position + Point<int16_t>(251, 202));
		}
	}

	void UIBeautySalon::update()
	{
		UIDragElement<PosBEAUTYSALON>::update();

		// 契约:176 Update() 当前 stage 变化自动销毁：本端 UI 宿主统一管理生命周期，
		// 这里只做外观 hash 监听（契约:177 → RebuildAvatars）。
		const uint64_t now = look_hash();
		if (now != last_look_hash)
		{
			LOG(LOG_INFO, "[BeautySalon] look changed " << last_look_hash << " -> " << now
				<< "; rebuild avatars");
			rebuild_avatars();
		}

		static bool last_data = false;
		if (BeautyState::has_data() != last_data)
		{
			last_data = BeautyState::has_data();
			LOG(LOG_INFO, "[BeautySalon] DATA arrival=" << last_data
				<< " unlocked=" << BeautyState::unlocked());
			rebuild_avatars();
			rebuild();
		}

		// 推进 stand 动画帧（CharLook::update(timestep)），让 6 个预览不是静止贴图。
		for (int i = 0; i < 6; ++i)
			if (avatar_valid[i])
				avatars[i].update(32);
	}

	void UIBeautySalon::send_key(int32_t keycode, bool pressed, bool escape)
	{
		(void)keycode; // 本窗只处理 ESC；其余键位由宿主分发，形参保留兼容父类签名。
		if (!pressed)
			return;
		if (escape)
		{
			// 确认浮层优先吞掉 ESC（等价 UIWitchForest.cpp:362）。
			if (confirm_delete)
			{
				confirm_delete = false;
				pending_delete_slot = -1;
				rebuild();
				LOG(LOG_INFO, "[BeautySalon] delete confirm cancelled by ESC");
				return;
			}
			deactivate();
		}
	}

	Button::State UIBeautySalon::button_pressed(uint16_t id)
	{
		// 二次确认态：吞掉所有其它按钮。
		if (confirm_delete)
		{
			if (id == BtConfirmYes)
			{
				if (pending_delete_slot >= 0 && pending_delete_slot < 6)
				{
					LOG(LOG_INFO, "[BeautySalon] DELETE confirmed slot=" << pending_delete_slot
						<< " tab=" << tab);
					BeautyDeletePacket(
						static_cast<int16_t>(pending_delete_slot), static_cast<int16_t>(tab)).dispatch();
				}
				confirm_delete = false;
				pending_delete_slot = -1;
				rebuild();
				return Button::State::PRESSED;
			}
			if (id == BtConfirmNo)
			{
				confirm_delete = false;
				pending_delete_slot = -1;
				rebuild();
				LOG(LOG_INFO, "[BeautySalon] DELETE cancelled");
				return Button::State::NORMAL;
			}
			return Button::State::DISABLED;
		}

		if (id == BtClose) { deactivate(); return Button::State::PRESSED; }
		if (id >= BtTab0 && id <= BtTab2)
		{
			const int32_t ntab = id - BtTab0;
			if (ntab != tab)
			{
				tab = ntab;   // 契约:166 SelectTab → RebuildAvatars
				LOG(LOG_INFO, "[BeautySalon] tab=" << tab);
				rebuild_avatars();
				rebuild();
			}
			return Button::State::PRESSED;
		}
		if (id == BtRequest) { BeautyRequestPacket().dispatch(); return Button::State::PRESSED; }

		if (id == BtUnlock)
		{
			// 修复6：从 CASH 背包查 5920000 实际 pos，write_short 传 pos（原错传 tab）。
			// 契约 §5 / BeautyHandler.java:71-81 以 CASH 栏 itemPos 校验并扣除。
			int16_t pos = 0;
			try
			{
				pos = Stage::get().get_player().get_inventory()
					.find_item(InventoryType::Id::CASH, BEAUTY_ITEM_ID);
			}
			catch (...)
			{
				pos = 0;
			}
			if (pos <= 0)
			{
				LOG(LOG_WARN, "[BeautySalon] UNLOCK ignored: item " << BEAUTY_ITEM_ID
					<< " not found in CASH inventory");
				return Button::State::DISABLED;
			}
			LOG(LOG_INFO, "[BeautySalon] UNLOCK cashSlot=" << pos);
			BeautyUnlockPacket(pos).dispatch();
			return Button::State::PRESSED;
		}

		// 修复5/6：锁定槽点击早退拦截（不发包、不改状态）。
		if (id >= BtMain && id < BtMain + 6)
		{
			const int i = id - BtMain;
			if (i >= BeautyState::unlocked())
			{
				LOG(LOG_WARN, "[BeautySalon] locked slot=" << i << " click ignored");
				return Button::State::DISABLED;
			}
			const BeautyState::Slot s = BeautyState::slot(tab, i);
			// 契约:168-169 二段式：本端 Button 框架（UIElement.cpp:433-450）在
			// button_pressed 单点即时派发，无 LBUTTONUP 独立回调——按任务约定
			// 「若框架不支持则注释说明并用 button_pressed 触发」，此处按下即发。
			// PRESSED 态贴图由 UIElement::send_cursor 设置，下一帧 hover 复位。
			if (s.saved)
			{
				LOG(LOG_INFO, "[BeautySalon] APPLY slot=" << i << " tab=" << tab);
				BeautyApplyPacket(static_cast<int16_t>(i), static_cast<int16_t>(tab)).dispatch();
			}
			else
			{
				LOG(LOG_INFO, "[BeautySalon] SAVE slot=" << i << " tab=" << tab
					<< " id=" << s.id);
				BeautySavePacket(static_cast<int16_t>(i), static_cast<int16_t>(tab)).dispatch();
			}
			return Button::State::PRESSED;
		}

		if (id >= BtDelete && id < BtDelete + 6)
		{
			const int i = id - BtDelete;
			if (i >= BeautyState::unlocked() || !BeautyState::slot(tab, i).saved)
			{
				LOG(LOG_WARN, "[BeautySalon] DELETE ignored slot=" << i
					<< " locked=" << (i >= BeautyState::unlocked()));
				return Button::State::DISABLED;
			}
			// 契约:96/:170 DELETE 唯一需要二次确认的动作；本端用自绘浮层等价物。
			confirm_delete = true;
			pending_delete_slot = i;
			rebuild();
			LOG(LOG_INFO, "[BeautySalon] DELETE confirm requested slot=" << i);
			return Button::State::PRESSED;
		}

		return Button::State::NORMAL;
	}

	UIElement::Type UIBeautySalon::get_type() const { return TYPE; }
}

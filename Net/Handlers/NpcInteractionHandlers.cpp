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
#include "NpcInteractionHandlers.h"

#include "../../IO/UI.h"
#include "../../Gameplay/Stage.h"

#include "../../IO/UITypes/UINpcTalk.h"
#include "../../IO/UITypes/UIShop.h"
#include "../../IO/UITypes/UIChatBar.h"
#include "../../IO/UITypes/UIStatusMessenger.h"
#include "../../IO/UITypes/UIMiscShells.h"
#include "../../Graphics/Color.h"

#include "../../Net/Packets/NpcInteractionPackets.h"
#include "../../Util/UiAssetResolve.h"

#include "../../MapleStory.h"

#include <string>
#include <vector>
#include <cstdint>

namespace ms
{
	void NpcDialogueHandler::handle(InPacket& recv) const
	{
		// 对齐 BeiDou IDA sub_74660A OnScriptMessage：先公共头，再按 msgtype 逐 case 解析。
		// 禁止先盲读 string（Say speaker&4 / Quiz / Avatar 等头字段不同）。
		recv.skip(1); // speakerType

		int32_t npcid = recv.read_int();
		const int8_t msgtype = recv.read_byte();
		const int8_t speaker = recv.read_byte();

		int16_t style = 0;
		std::string text;
		UINpcTalk::TalkInputParams input;
		bool show_ui = false;
		bool end_unhandled = false;

		auto drain_rest = [&recv]()
		{
			while (recv.available())
				recv.skip_byte();
		};

		// End-of-talk packets must match the s9 NPCMoreTalkHandler read contract:
		//  - lastMsg 2/13 (GetText/AskBoxText): action!=0 forces readString(), so (x,-1)
		//    is a short packet; action=0 reaches getCM().dispose() cleanly (same as the
		//    CLOSE path in UINpcTalk.cpp).
		//  - lastMsg 5/6 (Quiz/SpeedQuiz): readString() is unconditional; send the existing
		//    empty-string packet (5|6,"") so the script can give up via getText().
		//  - everything else: mode/action=-1 disposes in NPCScriptManager.nextLevel or
		//    the script's action(-1,..) branch.
		auto end_talk = [](int8_t lastmsg)
		{
			switch (lastmsg)
			{
			case 2:
			case 13:
				NpcTalkMorePacket(lastmsg, static_cast<int8_t>(0)).dispatch();
				break;
			case 5:
				NpcTalkMorePacket(NpcTalkMorePacket::AskQuiz{}, std::string()).dispatch();
				break;
			case 6:
				NpcTalkMorePacket(NpcTalkMorePacket::AskSpeedQuiz{}, std::string()).dispatch();
				break;
			default:
				NpcTalkMorePacket(lastmsg, static_cast<int8_t>(-1)).dispatch();
				break;
			}
		};

		switch (msgtype)
		{
		case 0: // Say — 7467AB：(speaker&4)? override npc；string；prev+next
			if ((speaker & 4) != 0 && recv.length() >= 4)
				npcid = recv.read_int();
			if (recv.length() >= 2)
				text = recv.read_string();
			if (recv.length() >= 2)
				style = recv.read_short();
			show_ui = true;
			break;

		case 1: // YesNo — 74692C(..., a7=0)
		case 12: // AcceptDecline — 74692C(..., a7=1)
			if (recv.length() >= 2)
				text = recv.read_string();
			show_ui = true;
			break;

		case 2: // GetText — 746A8B：talk + def + short minLen + short editParam
			if (recv.length() >= 2)
				text = recv.read_string();
			if (recv.length() >= 2)
				input.def_text = recv.read_string();
			if (recv.length() >= 2)
			{
				const int16_t min_len = recv.read_short();
				if (min_len > 0)
					input.text_min_len = min_len;
			}
			if (recv.length() >= 2)
			{
				const int16_t edit_param = recv.read_short();
				if (edit_param > 0)
					input.edit_maxlen = edit_param;
			}
			show_ui = true;
			break;

		case 3: // GetNumber — 746DFF：talk + def/min/max；9AC732 a5=0,a6=10
			if (recv.length() >= 2)
				text = recv.read_string();
			if (recv.length() >= 12)
			{
				input.def_number = recv.read_int();
				input.min_number = recv.read_int();
				input.max_number = recv.read_int();
				input.has_number_bounds = true;
			}
			input.number_min_digits = 0; // 线路径恒 0；tip 820 路径已接但默认不触发
			input.edit_maxlen = 10;
			// 2026-12-05：删原第4个read_int——原生OnAskNumber@0x746dff只读def/min/max三个int。
			// s9多发的尾pad(4B)残留随单条消息销毁，不读安全（InPacket单消息视图）。
			show_ui = true;
			break;

		case 4: // Simple — 746FAD
			if (recv.length() >= 2)
				text = recv.read_string();
			show_ui = true;
			break;

		case 5: // Quiz — A26B09：byte res；res==0 → 3×string + 3×int → UIInitialQuiz
		{
			const int8_t res = recv.available() ? recv.read_byte() : static_cast<int8_t>(0);
			std::string quiz_title, quiz_problem, quiz_hint;
			int32_t quiz_min = 0, quiz_max = 0, quiz_remain = 0;
			if (res == 0)
			{
				if (recv.length() >= 2) quiz_title = recv.read_string();
				if (recv.length() >= 2) quiz_problem = recv.read_string();
				if (recv.length() >= 2) quiz_hint = recv.read_string();
				if (recv.length() >= 4) quiz_min = recv.read_int();
				if (recv.length() >= 4) quiz_max = recv.read_int();
				if (recv.length() >= 4) quiz_remain = recv.read_int();
			}
			drain_rest();
			if (res != 0)
			{
				// res!=0：关窗/失败路径，无需开 UI
				LOG(LOG_INFO, "[NPC] AskQuiz res=" << static_cast<int>(res) << "; skip UI");
				return;
			}
			if (!UiAssetResolve::usable(UiAssetResolve::window("InitialQuiz")))
			{
				LOG(LOG_WARN, "[NPC] InitialQuiz missing; end_talk");
				end_talk(msgtype);
				return;
			}
			auto ui = UI::get().get_element<UIInitialQuiz>();
			if (!ui)
				ui = UI::get().emplace<UIInitialQuiz>();
			else if (!ui->is_active())
				ui->makeactive();
			UI::get().enable();
			if (ui)
				ui->open(quiz_title, quiz_problem, quiz_hint, quiz_min, quiz_max, quiz_remain);
			else
			{
				LOG(LOG_WARN, "[NPC] UIInitialQuiz emplace failed; end_talk");
				end_talk(msgtype);
			}
			return;
		}

		case 6: // SpeedQuiz — A26C66：byte res；res==0 → 5×int → UISpeedQuiz
		{
			const int8_t res = recv.available() ? recv.read_byte() : static_cast<int8_t>(0);
			int32_t sq_type = 0, sq_answer = 0, sq_correct = 0, sq_remain = 0, sq_remain_sec = 0;
			if (res == 0)
			{
				if (recv.length() >= 4) sq_type = recv.read_int();
				if (recv.length() >= 4) sq_answer = recv.read_int();
				if (recv.length() >= 4) sq_correct = recv.read_int();
				if (recv.length() >= 4) sq_remain = recv.read_int();
				if (recv.length() >= 4) sq_remain_sec = recv.read_int();
			}
			drain_rest();
			if (res != 0)
			{
				// res!=0：关窗路径（IDA A26C66 res==1 销毁单例）
				LOG(LOG_INFO, "[NPC] AskSpeedQuiz res=" << static_cast<int>(res) << "; skip UI");
				if (auto ui = UI::get().get_element<UISpeedQuiz>())
					ui->deactivate();
				return;
			}
			if (!UiAssetResolve::usable(UiAssetResolve::window("SpeedQuiz")))
			{
				LOG(LOG_WARN, "[NPC] SpeedQuiz missing; end_talk");
				end_talk(msgtype);
				return;
			}
			auto ui = UI::get().get_element<UISpeedQuiz>();
			if (!ui)
				ui = UI::get().emplace<UISpeedQuiz>();
			else if (!ui->is_active())
				ui->makeactive();
			UI::get().enable();
			if (ui)
				ui->open(sq_type, sq_answer, sq_correct, sq_remain, sq_remain_sec);
			else
			{
				LOG(LOG_WARN, "[NPC] UISpeedQuiz emplace failed; end_talk");
				end_talk(msgtype);
			}
			return;
		}

		case 7: // AskAvatar — 74713D → UI dlgType=5（sub_9AC552 / sub_9A92C9）
		case 8: // MembershopAvatar — 74730B（同 UI；出站 lastMsg=8）
		{
			if (recv.length() >= 2)
				text = recv.read_string();
			const int n = recv.available() ? static_cast<unsigned char>(recv.read_byte()) : 0;
			input.style_ids.clear();
			input.style_ids.reserve(static_cast<size_t>(n));
			for (int i = 0; i < n && recv.length() >= 4; ++i)
				input.style_ids.push_back(recv.read_int());
			if (!input.style_ids.empty())
				show_ui = true;
			else
			{
				// 空样式：对齐服务端 sendStyle 空数组走 Ok+dispose；本端直接 -1 收口
				end_unhandled = true;
			}
			break;
		}

		case 9: // AskPet — 7474A2：string + byte n + n×(long uniqueId + byte pad)
		case 10: // AskPetAll — 74775C：string + byte n + byte flag + n×(long + byte)
		{
			std::string pet_tip;
			if (recv.length() >= 2)
				pet_tip = recv.read_string();
			const int n = recv.available() ? static_cast<unsigned char>(recv.read_byte()) : 0;
			uint8_t pet_flag = 0;
			if (msgtype == 10 && recv.available())
				pet_flag = static_cast<uint8_t>(recv.read_byte());

			std::vector<int64_t> pet_uids;
			pet_uids.reserve(static_cast<size_t>(n > 0 ? n : 0));
			for (int i = 0; i < n; ++i)
			{
				if (recv.length() < 8)
					break;
				pet_uids.push_back(recv.read_long());
				if (recv.available())
					recv.read_byte(); // IDA 读后丢弃的 pad/索引
			}

			// IDA：AskPet n<=0 → action=2；AskPetAll n<=(flag==0?1:0) → action=2
			const int early_threshold = (msgtype == 9) ? 0 : (pet_flag == 0 ? 1 : 0);
			if (n <= early_threshold)
			{
				LOG(LOG_INFO, "[NPC] AskPet early action=2 lastMsg="
					<< static_cast<int>(msgtype) << " n=" << n << " flag=" << static_cast<int>(pet_flag));
				NpcTalkMorePacket(NpcTalkMorePacket::AskPet{}, msgtype, 2).dispatch();
				return;
			}
			// 空正文：action=1 + 8×0（IDA 7476ef）
			if (pet_tip.empty())
			{
				LOG(LOG_INFO, "[NPC] AskPet empty tip → action=1 uid=0");
				NpcTalkMorePacket(NpcTalkMorePacket::AskPet{}, msgtype, 1, 0).dispatch();
				return;
			}
			if (!UiAssetResolve::usable(UiAssetResolve::window("UtilDlgEx"))
				&& !UiAssetResolve::usable(UiAssetResolve::window("UtilDlgEx_Pet")))
			{
				LOG(LOG_WARN, "[NPC] AskPet missing UtilDlgEx; end_talk");
				end_talk(msgtype);
				return;
			}
			auto ui = UI::get().get_element<UIAskPet>();
			if (!ui)
				ui = UI::get().emplace<UIAskPet>();
			else if (!ui->is_active())
				ui->makeactive();
			UI::get().enable();
			if (ui)
				ui->open(msgtype, pet_tip, pet_uids, pet_flag);
			else
			{
				LOG(LOG_WARN, "[NPC] UIAskPet emplace failed; end_talk");
				end_talk(msgtype);
			}
			return;
		}

		case 13: // AskBoxText — 746C46：talk+def+short cols+short rows → dlgType=8
			if (recv.length() >= 2)
				text = recv.read_string();
			if (recv.length() >= 2)
				input.def_text = recv.read_string();
			if (recv.length() >= 2)
				input.box_cols = recv.read_short();
			if (recv.length() >= 2)
				input.box_rows = recv.read_short();
			show_ui = true;
			break;

		case 14: // Mirror — 76B5C8：int + string → UIDimensionalMirror（SlideMenu）
		{
			int32_t mirror_param = 0;
			std::string mirror_talk;
			if (recv.length() >= 4)
				mirror_param = recv.read_int();
			if (recv.length() >= 2)
				mirror_talk = recv.read_string();
			if (!UiAssetResolve::usable(UiAssetResolve::window("SlideMenu")))
			{
				LOG(LOG_WARN, "[NPC] SlideMenu missing; end_talk");
				end_talk(msgtype);
				return;
			}
			auto ui = UI::get().get_element<UIDimensionalMirror>();
			if (!ui)
				ui = UI::get().emplace<UIDimensionalMirror>();
			else if (!ui->is_active())
				ui->makeactive();
			UI::get().enable();
			if (ui)
				ui->open(mirror_param, mirror_talk);
			else
			{
				LOG(LOG_WARN, "[NPC] UIDimensionalMirror emplace failed; end_talk");
				end_talk(msgtype);
			}
			return;
		}

		default:
			end_unhandled = true;
			break;
		}

		drain_rest();

		if (end_unhandled)
		{
			// 未接 Quiz/Pet/Mirror 等 UI：读完包后安全收口，避免脚本挂死。
			LOG(LOG_WARN, "[NPC] ScriptMessage msgtype=" << static_cast<int>(msgtype)
				<< " reserved/no-UI; end_talk");
			end_talk(msgtype);
			return;
		}

		if (!show_ui)
			return;

		const bool need_avatar = (msgtype == 7 || msgtype == 8);
		const bool has_shell = need_avatar
			? UiAssetResolve::usable(UiAssetResolve::window("UtilDlgEx_Avatar"))
			: UiAssetResolve::usable(UiAssetResolve::window("UtilDlgEx"));
		// 缺窗体资源时不要 emplace 隐形窗口，否则脚本会一直等客户端回复。
		if (!has_shell)
		{
			LOG(LOG_WARN, "[NPC] "
				<< (need_avatar ? "UtilDlgEx_Avatar" : "UtilDlgEx")
				<< " missing; end talk msgtype=" << static_cast<int>(msgtype));
			end_talk(msgtype);
			return;
		}

		// 复用已有 NpcTalk 槽：反复 emplace + 旧 remove(release) 会泄漏幽灵窗，
		// 正确截图里的多层对话叠层即此路径。先取再造，只更新 change_text。
		auto npctalk = UI::get().get_element<UINpcTalk>();
		if (!npctalk)
			npctalk = UI::get().emplace<UINpcTalk>();
		else if (!npctalk->is_active())
			npctalk->makeactive();
		else
			UI::get().bring_to_front(UIElement::Type::NPCTALK);

		UI::get().enable();

		if (npctalk)
			npctalk->change_text(npcid, msgtype, style, speaker, text, input);
	}

	void OpenNpcShopHandler::handle(InPacket& recv) const
	{
		int32_t npcid = recv.read_int();
		auto oshop = UI::get().get_element<UIShop>();

		if (!oshop)
		{
			Player& player = Stage::get().get_player();
			oshop = UI::get().emplace<UIShop>(player.get_look(), player.get_inventory());
		}
		if (!oshop)
		{
			while (recv.available())
				recv.skip_byte();
			return;
		}
		else if (!oshop->is_active())
			oshop->makeactive();

		UIShop& shop = *oshop;

		shop.reset(npcid);

		int16_t size = recv.read_short();

		for (int16_t i = 0; i < size; i++)
		{
			int32_t itemid = recv.read_int();
			int32_t price = recv.read_int();
			int32_t pitch = recv.read_int();
			int32_t time = recv.read_int();

			recv.skip(4);

			bool norecharge = recv.read_short() == 1;

			if (norecharge)
			{
				int16_t buyable = recv.read_short();

				shop.add_item(itemid, price, pitch, time, buyable);
			}
			else
			{
				recv.skip(4);

				int16_t rechargeprice = recv.read_short();
				int16_t slotmax = recv.read_short();

				shop.add_rechargable(itemid, price, pitch, time, rechargeprice, slotmax);
			}
		}
		// 2026-12-01 原生回购(repurchase)移植 —— wire 规范（与服务端 subagent 对齐，197/282 原生口径）：
		//   OPEN_NPC_SHOP(0x131) 原 items 循环之后，包尾追加独立段：
		//     [short repurchaseCount] + ×{ int itemId, short qty, int price, int position }
		//   2026-12-09 wire 对齐：s9 PacketCreator.java:2875 实测 position 用 writeInt(4B)，
		//   本端旧代码误按 2B short 读（每条 12B），count>1 时后续条目错位。改为 read_int(4B)
		//   （每条 14B），与服务端权威一致；count=0/1 老包零回归。
		//   position = items.size() + index；BUY 时作为 slot 回传，服务端据此路由回购分支。
		//   count 是独立 short，不改上面的 items count（size），保证老包零回归。
		// 零回归：老服务端不发此段 → available()==0 → 直接走旧 skip 循环，UIShop 回购列表为空。
		// 防臆造/防崩：每段读取前逐字段校验 available()，任何不足即停止解析（不越界读、不抛 PacketError）。
		constexpr size_t REPURCHASE_ENTRY_BYTES = 4 + 2 + 4 + 4; // 2026-12-09：itemId(i32)+qty(i16)+price(i32)+position(i32)，服务端 writeInt
		if (recv.available() >= 2)
		{
			int16_t repurchaseCount = recv.read_short();
			if (repurchaseCount < 0)
				repurchaseCount = 0;

			for (int16_t i = 0; i < repurchaseCount; i++)
			{
				if (recv.available() < REPURCHASE_ENTRY_BYTES)
				{
					LOG(LOG_WARN, "[SHOP] repurchase tail truncated at entry " << i
						<< "/" << repurchaseCount << " avail=" << recv.available());
					break;
				}

				int32_t itemId = recv.read_int();
				int16_t qty = recv.read_short();
				int32_t price = recv.read_int();
				// 2026-12-09：服务端 position 为 4B int（PacketCreator.java:2875 writeInt），
				// 旧 read_short 只读低 2B，count>1 时下一条 itemId 从剩余 2B 起读 → 列表错乱。
				int16_t position = static_cast<int16_t>(recv.read_int());

				shop.add_repurchase(itemId, qty, price, position);
			}

			LOG(LOG_INFO, "[SHOP] repurchase tail parsed count=" << repurchaseCount
				<< " items=" << size << " remaining=" << recv.available());
		}
		else
		{
			LOG(LOG_INFO, "[SHOP] no repurchase tail (legacy shop packet), avail=" << recv.available());
		}

		while (recv.available())
			recv.skip_byte();
		// Shop UI 已刷，不 tip
		(void)size;
	}

	void ConfirmShopTransactionHandler::handle(InPacket& recv) const
	{
		// v83 / BeiDou: first byte is the result mode (0 = ok for common paths).
		if (recv.available() <= 0)
			return;

		const int8_t mode = recv.read_byte();
		if (mode != 0)
			LOG(LOG_INFO, "[SHOP] transaction result mode=" << static_cast<int>(mode));
		while (recv.available())
			recv.skip_byte();

		// Shop ensure：结果自显，不 tip
		auto shop = UI::get().get_element<UIShop>();
		if (!shop)
		{
			auto& player = Stage::get().get_player();
			shop = UI::get().emplace<UIShop>(player.get_look(), player.get_inventory());
		}
		else if (!shop->is_active())
			shop->makeactive();
		if (shop)
			return;
		std::string tip = mode == 0 ? "Shop ok" : ("Shop err " + std::to_string(mode));
		auto mt = mode == 0 ? UIChatBar::MessageType::YELLOW : UIChatBar::MessageType::RED;
		if (auto chatbar = UI::get().get_element<UIChatBar>())
			chatbar->show_message(tip.c_str(), mt);
	}
}
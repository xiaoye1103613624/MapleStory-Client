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
#include "MessagingHandlers.h"

#include "../../Data/ItemData.h"
#include "../../Data/QuestData.h"
#include "../../Character/MapleStat.h"
#include "../../Gameplay/Stage.h"
#include "../../IO/UI.h"

#include "../../IO/UITypes/UIChatBar.h"
#include "../../IO/UITypes/UICharInfo.h"
#include "../../IO/UITypes/UIFamily.h"
#include "../../IO/UITypes/UIAlliance.h"
#include "../../IO/UITypes/UIGuild.h"
#include "../../IO/UITypes/UIEquipInventory.h"
#include "../../IO/UITypes/UIItemInventory.h"
#include "../../IO/UITypes/UIMonsterBook.h"
#include "../../IO/UITypes/UIQuestLog.h"
#include "../../IO/UITypes/UISkillBook.h"
#include "../../IO/UITypes/UIStatusMessenger.h"
#include "../../IO/UITypes/UIStatusBar.h"
#include "../../IO/UITypes/UIUserList.h"
#include "../../IO/UITypes/UIOptionMenu.h"
#include "../../IO/UITypes/UIStatsInfo.h"
#include "../../IO/UITypes/UIWedding.h"
#include "../../IO/UITypes/UIMiscShells.h"
#include "../../Net/Packets/PlayerInteractionPackets.h"
#include "../../Graphics/Color.h"
#include "../../Util/Misc.h"
#include "../../Util/Locale.h"

namespace ms
{
	// 背包分页标签本地化：物品名来自 String.img（数据已本地化），这里只把
	// 英文分类名（Eqp/Use/Setup/Etc/Cash）换成 zh-CN.ini 里的对应文案。
	static std::string inv_tab_label(InventoryType::Id type)
	{
		switch (type)
		{
			case InventoryType::Id::EQUIP:  return Locale::text("status.tab.Eqp");
			case InventoryType::Id::USE:    return Locale::text("status.tab.Use");
			case InventoryType::Id::SETUP:  return Locale::text("status.tab.Setup");
			case InventoryType::Id::ETC:    return Locale::text("status.tab.Etc");
			case InventoryType::Id::CASH:   return Locale::text("status.tab.Cash");
			default:                        return Locale::text("status.tab.Unknown");
		}
	}

	// Modes:
	// 0 - Item(0) or Meso(1)
	// 1 - Quest progress (short questId, byte status, …)
	// 3 - Exp gain
	// 4 - Fame
	// 5 - Mesos
	// 6 - Guild points
	void ShowStatusInfoHandler::handle(InPacket& recv) const
	{
		int8_t mode = recv.read_byte();

		if (mode == 0)
		{
			int8_t mode2 = recv.read_byte();
			bool inv_open = false;
			if (auto inv = UI::get().get_element<UIItemInventory>())
				inv_open = inv->is_active();
			if (!inv_open)
				if (auto eq = UI::get().get_element<UIEquipInventory>())
					inv_open = eq->is_active();

			if (mode2 == -1)
			{
				while (recv.available())
					recv.skip_byte();
				// 背包已开：格子满自显，不叠 SM
				if (inv_open)
					return;
				show_status(Color::Name::WHITE, Locale::text("status.inv_full"));
			}
			else if (mode2 == 0)
			{
				int32_t itemid = recv.read_int();
				int32_t qty = recv.read_int();

				const ItemData& idata = ItemData::get(itemid);

				while (recv.available())
					recv.skip_byte();
				if (!idata.is_valid())
					return;

				std::string name = idata.get_name();

				if (name.length() > 21)
					name = name.substr(0, 21) + "..";

				InventoryType::Id type = InventoryType::by_item_id(itemid);

				// 背包已开：格子自显，不叠 SM
				if (inv_open)
					return;

				std::string tab_label = inv_tab_label(type);
				if (qty < 0)
				{
					int32_t lost = -qty;
					std::string tip = lost == 1
						? Locale::format_all("status.item.lost_one", { tab_label, name })
						: Locale::format_all("status.item.lost_many", { tab_label, name, std::to_string(lost) });
					show_status(Color::Name::RED, tip, itemid);
				}
				else if (qty == 1)
					show_status(Color::Name::WHITE, Locale::format_all("status.item.gained_one", { tab_label, name }), itemid);
				else
					show_status(Color::Name::WHITE, Locale::format_all("status.item.gained_many", { tab_label, name, std::to_string(qty) }), itemid);
			}
			else if (mode2 == 1)
			{
				recv.skip(1);

				int32_t gain = recv.read_int();
				while (recv.available())
					recv.skip_byte();
				if (inv_open)
					return;
				if (auto bar = UI::get().get_element<UIStatusBar>())
				{
					if (bar->is_active())
						return;
				}
				if (auto st = UI::get().get_element<UIStatsInfo>())
				{
					if (st->is_active())
						return;
				}
				std::string tip = gain < 0
					? Locale::format("status.meso.lost", std::to_string(gain))
					: Locale::format("status.meso.gained", std::to_string(gain));
				show_status(gain < 0 ? Color::Name::RED : Color::Name::WHITE, tip);
			}
			else
			{
				LOG(LOG_DEBUG, "ShowStatusInfo mode0/2=" << static_cast<int>(mode2)
					<< " rem=" << recv.available());
				while (recv.available())
					recv.skip_byte();
			}
		}
		else if (mode == 1)
		{
			// Quest progress: short questId, byte status
			// status 0 = forfeit, 1 = started/update, 2 = complete
			int16_t qid = recv.read_short();
			int8_t status = recv.read_byte();
			QuestLog& quests = Stage::get().get_player().get_quests();
			const QuestData& qdata = QuestData::get(qid);

			bool ql_open = false;
			if (auto questlog = UI::get().get_element<UIQuestLog>())
			{
				if (questlog->is_active())
					ql_open = true;
			}

			auto quest_tip = [&](Color::Name, const std::string& tip) {
				auto alarm = UI::get().get_element<UIQuestAlarm>();
				if (!alarm) alarm = UI::get().emplace<UIQuestAlarm>();
				else if (!alarm->is_active()) alarm->makeactive();
				if (alarm)
				{
					// P2：进度类走 NoticeQuestProgress 槽（3s×5）；一般提示仍 set_tip。
					alarm->set_tip(tip);
					return;
				}
				if (auto chatbar = UI::get().get_element<UIChatBar>())
					chatbar->show_message(tip.c_str(), UIChatBar::MessageType::YELLOW);
			};
			auto quest_progress = [&](const std::string& tip) {
				auto alarm = UI::get().get_element<UIQuestAlarm>();
				if (!alarm) alarm = UI::get().emplace<UIQuestAlarm>();
				else if (!alarm->is_active()) alarm->makeactive();
				if (alarm)
				{
					alarm->push_progress(tip);
					return;
				}
				quest_tip(Color::Name::WHITE, tip);
			};
			// 服务端 s9 PacketCreator.java:2947-2962 对所有 status 写同一段：
			// short questId / byte status / string progress / skip(5)。
			// 旧实现把「完成时间」当成 status==2 的额外 read_long，但服务端从不序列化
			// 该字段——完成包尾只有 strlen(2)+pad(5)=7 字节，read_long 走到第 8 字节
			// 抛 Stack underflow，整个 handler 中断：已完成列表不写、UIQuestLog 不刷新、
			// 提示也不出。战神的 1→2→3→4 转全部由 quest 交付，正是被这一步卡住。
			std::string progress = recv.read_string();

			if (recv.available() >= 5)
				recv.skip(5);

			if (status == 0)
			{
				quests.remove_started(qid);
				if (!ql_open)
					quest_tip(Color::Name::WHITE, Locale::format("quest.forfeited", qdata.get_name()));
			}
			else if (status == 2)
			{
				// 完成时间服务端不下发；UIQuestLog 只用 get_completed() 的 key 列表，
				// 时间戳在客户端无消费者，故记 0。
				quests.set_completed(qid, 0);
				if (!ql_open)
					quest_tip(Color::Name::YELLOW, Locale::format("quest.completed", qdata.get_name()));
			}
			else
			{
				quests.set_started(qid, progress);
				if (!ql_open)
				{
					// P2：进度串 → NoticeQuestProgress 槽；无串则普通 tip。
					if (!progress.empty())
						quest_progress(Locale::format_all("quest.progress_tip",
							{ qdata.get_name(), progress }));
					else
						quest_tip(Color::Name::WHITE, Locale::format("quest.updated", qdata.get_name()));
				}

				// T4 降级：菜单「任务」钮 blink（非 UtilDlgEx KEY_ANI 四主窗指引链）。
				if (auto sb = UI::get().get_element<UIStatusBar>())
					sb->blink_menu_quest();
			}

			while (recv.available())
				recv.skip_byte();
			if (auto questlog = UI::get().get_element<UIQuestLog>())
				questlog->refresh();
		}
		else if (mode == 3)
		{
			bool white = recv.read_bool();
			int32_t gain = recv.read_int();
			bool inchat = recv.read_bool();
			int32_t bonus1 = recv.read_int();

			recv.read_short();
			recv.read_int();	// bonus 2
			recv.read_bool();	// 'event or party'
			recv.read_int();	// bonus 3
			recv.read_int();	// bonus 4
			recv.read_int();	// bonus 5

			while (recv.available())
				recv.skip_byte();

			std::string message = Locale::format("status.exp.gained", std::to_string(gain));
			Color::Name col = white ? Color::Name::WHITE : Color::Name::YELLOW;

			// 原生 v83 行为：EXP 获取一律在右下角状态栏播报；inchat=true（任务/GM 等）
			// 时改走聊天栏。HUD 上的 EXP 百分比条不算「已显示本次获得」，不可据此静默。
			if (inchat)
			{
				if (auto chatbar = UI::get().get_element<UIChatBar>())
					chatbar->show_message(message.c_str(),
						white ? UIChatBar::MessageType::WHITE : UIChatBar::MessageType::YELLOW);
				else
					show_status(col, message);
			}
			else
			{
				show_status(col, message);
			}

			if (bonus1 > 0)
			{
				std::string bonus = Locale::format("status.exp.bonus", std::to_string(bonus1));
				if (inchat)
				{
					if (auto chatbar = UI::get().get_element<UIChatBar>())
						chatbar->show_message(bonus.c_str(), UIChatBar::MessageType::YELLOW);
					else
						show_status(Color::Name::YELLOW, bonus);
				}
				else
					show_status(Color::Name::YELLOW, bonus);
			}
		}
		else if (mode == 4)
		{
			int32_t gain = recv.read_int();
			std::string tip = gain < 0
				? Locale::format("status.fame.lost", std::to_string(gain))
				: Locale::format("status.fame.gained", std::to_string(gain));
			while (recv.available())
				recv.skip_byte();
			// CharInfo ensure：人气自显，刷新并跳过 tip
			int32_t self = Stage::get().get_player().get_oid();
			auto ci = UI::get().get_element<UICharInfo>();
			if (!ci) ci = UI::get().emplace<UICharInfo>(self);
			else if (!ci->is_active()) ci->makeactive();
			if (ci)
			{
				CharInfoRequestPacket(self).dispatch();
				return;
			}
			if (auto chatbar = UI::get().get_element<UIChatBar>())
				chatbar->show_message(tip.c_str(),
					gain < 0 ? UIChatBar::MessageType::RED : UIChatBar::MessageType::WHITE);
		}
		else if (mode == 5)
		{
			// mode 5 = 聊天窗金币提示，不是 SP。三方证据：
			//   s9 PacketCreator.java:1763-1773 getShowMesoGain(gain, inChat=true)
			//     → writeByte(5) + writeInt(gain) + writeShort(0)（同文件 :1713 注释 5 = mesos）；
			//   Angel 083 CWvsContext::OnMessage case 5 → OnIncMoneyMessage@0xa221f3：
			//     Decode4(gain)，gain<=0 取 SP_292_YOU_HAVE_LOST_MESOS_D，否则 SP_290_YOU_HAVE_GAINED_MESOS_D，
			//     随后 CHATLOG_ADD(nType: 7)；
			//   SP 在两端都不走 SHOW_STATUS_INFO：s9 updateSingleStat(Stat.SP)、客户端
			//     ChangeStatsHandler::need_skillbook_update（PlayerHandlers.cpp:189-199）已处理 SP。
			// 原实现按 SP 读 short，只会吃掉 gain 的低 2 字节，再把每次金币奖励显示成
			// 「You have gained SP (+N)」并弹 UISkillUp 窗（任务金币奖励 / 商店售出 / 传送扣费均触发）。
			int32_t gain = recv.read_int();
			while (recv.available())
				recv.skip_byte();
			std::string tip = gain <= 0
				? Locale::format("status.meso.lost", std::to_string(gain))
				: Locale::format("status.meso.gained", std::to_string(gain));
			// inChat 语义即聊天窗提示（Angel CHATLOG_ADD），不做 StatusBar/Stats 抑制
			if (auto chatbar = UI::get().get_element<UIChatBar>())
				chatbar->show_message(tip.c_str(),
					gain <= 0 ? UIChatBar::MessageType::RED : UIChatBar::MessageType::WHITE);
		}
		else if (mode == 6)
		{
			int32_t gp = recv.available() >= 4 ? recv.read_int() : 0;
			std::string tip = gp < 0
				? Locale::format("status.gp.lost", std::to_string(gp))
				: Locale::format("status.gp.gained", std::to_string(gp));
			while (recv.available())
				recv.skip_byte();
			auto guild = UI::get().get_element<UIGuild>();
			if (guild && guild->is_active())
			{
				guild->set_notice(tip);
				return;
			}
			if (auto chatbar = UI::get().get_element<UIChatBar>())
				chatbar->show_message(tip.c_str(),
					gp < 0 ? UIChatBar::MessageType::RED : UIChatBar::MessageType::YELLOW);
		}
		else
		{
			LOG(LOG_DEBUG, "ShowStatusInfo mode=" << static_cast<int>(mode)
				<< " rem=" << recv.available());
			while (recv.available())
				recv.skip_byte();
		}
	}

	void ShowStatusInfoHandler::show_status(Color::Name color, const std::string& message, int32_t itemid) const
	{
		auto messenger = UI::get().get_element<UIStatusMessenger>();
		if (!messenger)
			messenger = UI::get().emplace<UIStatusMessenger>();
		if (messenger)
			messenger->show_status(color, message, itemid);
	}

	void ServerMessageHandler::handle(InPacket& recv) const
	{
		int8_t type = recv.read_byte();

		auto push_mega_line = [](const std::string& line) {
			if (auto chatbar = UI::get().get_element<UIChatBar>())
				chatbar->show_message(line.c_str(), UIChatBar::ChatChannel::MEGAPHONE);
			else if (auto sm = UI::get().get_element<UIStatusMessenger>())
				sm->show_status(Color::Name::YELLOW, line);
			else if (auto sm = UI::get().emplace<UIStatusMessenger>())
				sm->show_status(Color::Name::YELLOW, line);

			auto fn = UI::get().get_element<UIFloatNotice>();
			if (!fn)
				fn = UI::get().emplace<UIFloatNotice>();
			else if (!fn->is_active())
				fn->makeactive();
			if (fn)
				fn->set_tip(line);
		};

		// s9 PacketCreator.itemMegaphone：type=8 + string + channel + whisper + (0 | slot+addItemInfo)
		// 无 servermessage 标志字节；旧实现落入 else 会误 inspect 并把 item blob drain 丢光。
		if (type == 8)
		{
			std::string message = recv.available() ? recv.read_string() : std::string();
			int8_t channel = recv.available() ? recv.read_byte() : static_cast<int8_t>(0);
			bool whisper = recv.available() ? recv.read_bool() : false;
			(void)whisper;
			// 道具附加：有则 slot≠0 后跟 addItemInfo；本端先吃完包体，图标展示另立。
			if (recv.available())
			{
				uint8_t slot_or_zero = static_cast<uint8_t>(recv.read_byte());
				(void)slot_or_zero;
			}
			while (recv.available())
				recv.skip_byte();

			std::string line = message;
			if (channel >= 0)
				line = "[Ch." + std::to_string(static_cast<int>(channel) + 1) + "] " + message;
			push_mega_line(line);
			LOG(LOG_DEBUG, "ServerMessage: itemMegaphone type8 ch=" << static_cast<int>(channel));
			return;
		}

		// s9 getMultiMegaphone：type=0x0A + string0 + byte n + string[1..n) + 10×channel + ear + 1
		if (type == 0x0A)
		{
			std::string joined;
			if (recv.available())
				joined = recv.read_string();
			const int n = recv.available() ? static_cast<unsigned char>(recv.read_byte()) : 0;
			for (int i = 1; i < n && recv.available(); ++i)
			{
				std::string part = recv.read_string();
				if (part.empty())
					continue;
				if (!joined.empty())
					joined.push_back(' ');
				joined += part;
			}
			int8_t channel = 0;
			for (int i = 0; i < 10 && recv.available(); ++i)
			{
				const int8_t ch = recv.read_byte();
				if (i == 0)
					channel = ch;
			}
			if (recv.available())
				recv.skip_bool(); // ear
			if (recv.available())
				recv.skip_byte(); // trailing 1
			while (recv.available())
				recv.skip_byte();

			std::string line = joined;
			if (channel >= 0)
				line = "[Ch." + std::to_string(static_cast<int>(channel) + 1) + "] " + joined;
			push_mega_line(line);
			LOG(LOG_DEBUG, "ServerMessage: multiMegaphone type0x0A lines~" << n);
			return;
		}

		bool servermessage = recv.inspect_bool();

		if (servermessage)
			recv.skip_byte();

		const std::string& message = recv.read_string();

		auto push_chat = [&](UIChatBar::MessageType mt) {
			if (auto chatbar = UI::get().get_element<UIChatBar>())
				chatbar->show_message(message.c_str(), mt);
		};
		auto push_sm = [&](Color::Name color = Color::Name::YELLOW) {
			auto sm = UI::get().get_element<UIStatusMessenger>();
			if (!sm)
				sm = UI::get().emplace<UIStatusMessenger>();
			if (sm)
				sm->show_status(color, message);
		};
		// 仅喇叭类强制 FloatNotice；其余走 Chat/SM/Scroll
		auto push_fn = [&]() {
			auto fn = UI::get().get_element<UIFloatNotice>();
			if (!fn)
				fn = UI::get().emplace<UIFloatNotice>();
			else if (!fn->is_active())
				fn->makeactive();
			if (fn)
				fn->set_tip(message);
		};

		if (type == 3)
		{
			// Super megaphone：channel + ear
			int8_t channel = recv.read_byte();
			bool megaEar = recv.read_bool();
			std::string line = message;
			if (channel >= 0)
				line = "[Ch." + std::to_string(channel + 1) + "] " + message;
			push_mega_line(line);
			(void)megaEar;
		}
		else if (type == 4)
		{
			UI::get().set_scrollnotice(message);
			// 已有滚动条，不强制 FloatNotice
		}
		else if (type == 5)
		{
			// s9 dropMessage type5 = 聊天窗红色消息
			push_chat(UIChatBar::MessageType::RED);
		}
		else if (type == 6)
		{
			// s9 dropMessage type6 = 聊天窗黄色消息
			recv.skip_int();
			if (auto chatbar = UI::get().get_element<UIChatBar>())
				chatbar->show_message(message.c_str(), UIChatBar::MessageType::YELLOW);
			else
				push_sm();
		}
		else if (type == 7)
		{
			int32_t npc = recv.read_int();
			std::string line = "[NPC " + std::to_string(npc) + "] " + message;
			if (auto chatbar = UI::get().get_element<UIChatBar>())
				chatbar->show_message(line.c_str(), UIChatBar::MessageType::YELLOW);
		}
		else
		{
			// 0 notice / 1 popup(红) / 2 megaphone(喇叭) 等
			bool has_chat = false;
			if (auto chatbar = UI::get().get_element<UIChatBar>())
			{
				// 2026-12-01：type2 普通喇叭走 MEGAPHONE 频道（SUPERNOVA 色），不再混进 SYSTEM 白字。
				// 与 type3/8/0x0A 的高级喇叭展示口径统一；type0 服务器通知仍 SYSTEM，type1 弹窗红字。
				if (type == 1)
					chatbar->show_message(message.c_str(), UIChatBar::MessageType::RED);
				else if (type == 2)
					chatbar->show_message(message.c_str(), UIChatBar::ChatChannel::MEGAPHONE);
				else
					chatbar->show_message(message.c_str(), UIChatBar::ChatChannel::SYSTEM);
				has_chat = true;
			}
			if (type == 2)
				push_fn(); // 普通喇叭仍走 FloatNotice
			else if (!has_chat)
				push_sm(type == 1 ? Color::Name::RED : Color::Name::YELLOW);
		}
		while (recv.available())
			recv.skip_byte();
	}

	void WeekEventMessageHandler::handle(InPacket& recv) const
	{
		if (recv.available())
			recv.read_byte(); // 常为 0xFF

		std::string message = recv.read_string();

		static const char* MAPLETIP = "[MapleTip]";
		if (message.compare(0, 10, MAPLETIP) != 0)
			message = "[Notice] " + message;

		while (recv.available())
			recv.skip_byte();  // s9 在正文尾补了一个 short（PacketCreator.java:5441）

		// s9 用这个 opcode 发 yellow tip（PacketCreator.java:5437-5443 sendYellowTip，
		// Character.java:6952 的 yellowMessage 及 7 处 GM 广播都走它），不是周活动列表；
		// UIEvent 侧没有任何从本包取数据的通路（构造函数塞的是 16 条硬编码占位），
		// 此前强行开窗既让 GM 命令的反馈文字看不见，又会在资源缺失的半成品元素上
		// 越界崩（UIEvent.cpp:123，见 docs/features/s9-protocol-align/notes/crash-chatbar.md §8）。
		if (auto chatbar = UI::get().get_element<UIChatBar>())
			chatbar->show_message(message.c_str(), UIChatBar::MessageType::YELLOW);
	}

	void ChatReceivedHandler::handle(InPacket& recv) const
	{
		int32_t charid = recv.read_int();

		bool gm = recv.read_bool(); // 'gm'

		std::string message = recv.read_string();
		recv.read_byte(); // whiteChat：服务端仅下发白/黄背景标记，无频道语义，着色见下方 ch

		std::string speaker;
		if (auto character = Stage::get().get_character(charid))
		{
			speaker = character->get_name();
			character->speak(message);
		}

		// Q1: 普通聊天走 ALL 频道（白字）；GM 账号发言仍走 GM 频道，但按 MinMS
		// 参考（GM 标志只控白气泡、聊天行 WHITE）收敛为白字，非紫字。
		// 'type' 字节服务端仅下发 whiteChat(0/1)，无频道语义，故不按 type 着色；
		// 旧逻辑 static_cast<MessageType>(type) 在 type==0 时误用 UNK0→RED，反而错色。
		UIChatBar::ChatChannel ch = gm ? UIChatBar::ChatChannel::GM : UIChatBar::ChatChannel::ALL;

		while (recv.available())
			recv.skip_byte();
		if (auto chatbar = UI::get().get_element<UIChatBar>())
		{
			// Q2: 有发言者名字才做成可点击；服务端没给到角色（极少数）则按旧样直接显示。
			if (speaker.empty())
				chatbar->show_message(message.c_str(), ch);
			else
				chatbar->show_message("", speaker, message, ch);
		}
	}

	void ScrollResultHandler::handle(InPacket& recv) const
	{
		int32_t cid = recv.read_int();
		bool success = recv.read_bool();
		bool destroyed = recv.read_bool();

		recv.read_short(); // Legendary spirit if 1

		CharEffect::Id effect;
		Messages::Type message;

		if (success)
		{
			effect = CharEffect::Id::SCROLL_SUCCESS;
			message = Messages::Type::SCROLL_SUCCESS;
		}
		else
		{
			effect = CharEffect::Id::SCROLL_FAILURE;

			if (destroyed)
				message = Messages::Type::SCROLL_DESTROYED;
			else
				message = Messages::Type::SCROLL_FAILURE;
		}

		Stage::get().show_character_effect(cid, effect);

		if (Stage::get().is_player(cid))
		{
			// 匠人之魂窗：RefreshToolTip 语义（文案/音效/毁物关窗/克隆刷新）
			bool enchant_open = false;
			if (auto ench = UI::get().get_element<UIEnchantSkill>())
			{
				enchant_open = ench->is_active();
				ench->on_scroll_result(success, destroyed);
			}

			// 装备栏或匠人窗已处理 tip 时不叠默认英文 Messages
			bool equip_open = false;
			if (auto eq = UI::get().get_element<UIEquipInventory>())
				equip_open = eq->is_active();
			if (!equip_open && !enchant_open)
			{
				const char* tip = Messages::messages[message];
				if (auto chatbar = UI::get().get_element<UIChatBar>())
					chatbar->show_message(tip, UIChatBar::MessageType::RED);
			}

			UI::get().enable();
		}
		while (recv.available())
			recv.skip_byte();
	}

	void ShowItemGainInChatHandler::handle(InPacket& recv) const
	{
		int8_t mode1 = recv.read_byte();

		if (mode1 == 3)
		{
			int8_t mode2 = recv.read_byte();

			if (mode2 == 1) // This is actually 'item gain in chat'
			{
				int32_t itemid = recv.read_int();
				int32_t qty = recv.read_int();

				const ItemData& idata = ItemData::get(itemid);

				if (!idata.is_valid())
				{
					while (recv.available())
						recv.skip_byte();
					return;
				}

				std::string name = idata.get_name();
				std::string message = qty < 0
					? Locale::format_all("status.item_inchat.lost", { name, std::to_string(qty) })
					: Locale::format_all("status.item_inchat.gained", { name, std::to_string(qty) });

				// 背包已开：格子自显，不叠 chat/SM；否则 chat→SM
				bool inv_open = false;
				if (auto inv = UI::get().get_element<UIItemInventory>())
					inv_open = inv->is_active();
				if (inv_open)
				{
					while (recv.available())
						recv.skip_byte();
					return;
				}
				if (auto chatbar = UI::get().get_element<UIChatBar>())
					chatbar->show_message(message.c_str(),
						qty < 0 ? UIChatBar::MessageType::RED : UIChatBar::MessageType::BLUE);
			}
		}
		else if (mode1 == 13) // card effect
		{
			Stage::get().get_player().show_effect_id(CharEffect::Id::MONSTER_CARD);
			// MonsterBook 已开：reload，不 tip
			if (auto book = UI::get().get_element<UIMonsterBook>())
			{
				if (book->is_active())
				{
					book->reload();
					while (recv.available())
						recv.skip_byte();
					return;
				}
			}
		}
		else if (mode1 == 18) // intro effect
		{
			std::string path = recv.available() ? recv.read_string() : "";
			if (!path.empty())
				Stage::get().add_effect(path);
			LOG(LOG_DEBUG, "ShowItemGain intro path=" << path);
			// 特效已播，不 tip
		}
		else if (mode1 == 23) // info
		{
			std::string path = recv.available() ? recv.read_string() : "";
			int32_t extra = recv.available() >= 4 ? recv.read_int() : 0;
			if (!path.empty())
				Stage::get().add_effect(path);
			LOG(LOG_DEBUG, "ShowItemGain info path=" << path << " extra=" << extra);
			// 特效已播，不 tip
		}
		else // Buff effect
		{
			int32_t skillid = recv.read_int();

			// More bytes, but we don't need them.
			Stage::get().get_combat().show_player_buff(skillid);
		}
		while (recv.available())
			recv.skip_byte();
	}

	void MultiChatHandler::handle(InPacket& recv) const
	{
		int8_t mode = recv.available() ? recv.read_byte() : 0;
		std::string name = recv.available() ? recv.read_string() : "";
		std::string text = recv.available() ? recv.read_string() : "";
		const char* tag = "Multi";
		switch (mode)
		{
			case 0: tag = "Buddy"; break;
			case 1: tag = "Party"; break;
			case 2: tag = "Guild"; break;
			case 3: tag = "Alliance"; break;
			default: break;
		}
		std::string line = std::string("[") + tag + "] " + name + " : " + text;
		LOG(LOG_DEBUG, "MultiChat mode=" << (int)mode << " from=" << name);
		while (recv.available())
			recv.skip_byte();
		// 游戏设置频道拒绝：好友聊天 / 联盟聊天（家族聊天无独立 MultiChat mode）
		if (mode == 0 && !UIGameOpt::accepts(UIGameOpt::BUDDY_CHAT))
		{
			LOG(LOG_DEBUG, "MultiChat: GameOpt refuse BUDDY_CHAT from=" << name);
			return;
		}
		if (mode == 3 && !UIGameOpt::accepts(UIGameOpt::UNION_CHAT))
		{
			LOG(LOG_DEBUG, "MultiChat: GameOpt refuse UNION_CHAT from=" << name);
			return;
		}
		// Guild/Alliance：ensure 再 notice，不叠 ChatBar
		if (mode == 2)
		{
			auto ui = UI::get().get_element<UIGuild>();
			if (ui && ui->is_active())
			{
				ui->set_notice(line);
				return;
			}
		}
		else if (mode == 3)
		{
			auto ui = UI::get().get_element<UIAlliance>();
			if (ui && ui->is_active())
			{
				ui->set_notice(line);
				return;
			}
		}
		UIChatBar::ChatChannel ch = UIChatBar::ChatChannel::ALL;
		switch (mode)
		{
			case 0: ch = UIChatBar::ChatChannel::BUDDY; break;
			case 1: ch = UIChatBar::ChatChannel::PARTY; break;
			case 2: ch = UIChatBar::ChatChannel::GUILD; break;
			case 3: ch = UIChatBar::ChatChannel::ALLIANCE; break;
			default: ch = UIChatBar::ChatChannel::ALL; break;
		}
		if (auto chatbar = UI::get().get_element<UIChatBar>())
			chatbar->show_message(std::string("[") + tag + "] ", name, text, ch);
	}

	void WhisperResultHandler::handle(InPacket& recv) const
	{
		// PacketCreator::WhisperFlag
		constexpr int8_t F_LOCATION = 0x01;
		constexpr int8_t F_WHISPER = 0x02;
		constexpr int8_t F_RESULT = 0x08;
		constexpr int8_t F_RECEIVE = 0x10;
		constexpr int8_t F_LOCATION_FRIEND = 0x40;

		int8_t flag = recv.available() ? recv.read_byte() : 0;
		if ((flag & F_WHISPER) && (flag & F_RECEIVE))
		{
			std::string sender = recv.read_string();
			int8_t channel = recv.available() ? recv.read_byte() : 0;
			bool from_admin = recv.available() ? recv.read_bool() : false;
			std::string message = recv.available() ? recv.read_string() : "";
			(void)from_admin;
			// 2026-12-01：speaker 用纯 sender（可点击查角色/交易用），频道标记放 prefix，
			// 避免整串 "name (chN)" 当名字去 find_character_id 失败。
			std::string speaker = sender;
			std::string prefix = "(ch" + std::to_string(channel + 1) + ") ";
			LOG(LOG_DEBUG, "Whisper recv from=" << sender);
			while (recv.available())
				recv.skip_byte();
			// 游戏设置「悄悄话」拒绝 → 静默丢弃入站显示
			if (!UIGameOpt::accepts(UIGameOpt::WHISPER))
			{
				LOG(LOG_DEBUG, "Whisper: GameOpt refuse WHISPER from=" << sender);
				return;
			}
			if (auto chatbar = UI::get().get_element<UIChatBar>())
				chatbar->show_message(prefix, speaker, message, UIChatBar::ChatChannel::WHISPER);
			return;
		}
		if ((flag & F_WHISPER) && (flag & F_RESULT))
		{
			std::string target = recv.read_string();
			bool ok = recv.available() ? recv.read_bool() : false;
			while (recv.available())
				recv.skip_byte();
			// Q5: 成功时由 UIChatBar 把暂存的自说正文回显成 "(To X) 我 : 正文"
			// （对齐原生）；旧的 "Whisper sent to X" 白字行不再单独出现。
			// 失败仍出红字 —— s9 对不存在的目标只发这一条结果包。
			if (auto chatbar = UI::get().get_element<UIChatBar>())
			{
				chatbar->on_whisper_result(target, ok);
				if (!ok)
					chatbar->show_message(("Unable to whisper " + target).c_str(), UIChatBar::MessageType::RED);
			}
			return;
		}
		if (((flag & F_LOCATION) || (flag & F_LOCATION_FRIEND)) && (flag & F_RESULT))
		{
			std::string target = recv.read_string();
			int8_t type = recv.available() ? recv.read_byte() : 0;
			int32_t field_or_ch = recv.available() >= 4 ? recv.read_int() : 0;
			if (type == 1 && recv.available() >= 8)
			{
				recv.read_int();
				recv.read_int();
			}
			std::string line = "Find " + target + " type=" + std::to_string(type)
				+ " @" + std::to_string(field_or_ch);
			while (recv.available())
				recv.skip_byte();
			// r3：Find 结果激活五页签共用窗好友页（UIBuddyList 退役）；结果走 ChatBar。
			if (auto buddy = UI::get().get_element<UIUserList>())
			{
				if (!buddy->is_active())
					buddy->makeactive();
			}
			if (auto chatbar = UI::get().get_element<UIChatBar>())
				chatbar->show_message(line.c_str(), UIChatBar::MessageType::WHITE);
			return;
		}
		LOG(LOG_DEBUG, "Whisper unhandled flag=0x" << std::hex << (int)(uint8_t)flag << std::dec);
		while (recv.available())
			recv.skip_byte();
	}

	void SpouseChatHandler::handle(InPacket& recv) const
	{
		int8_t kind = recv.available() ? recv.read_byte() : 0;
		std::string name;
		if (kind == 5)
			name = recv.available() ? recv.read_string() : "";
		if (recv.available())
			recv.read_byte();
		std::string text = recv.available() ? recv.read_string() : "";
		std::string line = name.empty() ? text : (name + " : " + text);
		LOG(LOG_DEBUG, "SpouseChat kind=" << (int)kind);
		while (recv.available())
			recv.skip_byte();
		if (line.empty())
			return;
		auto ui = UI::get().get_element<UIWedding>();
		if (ui && ui->is_active())
		{
			ui->set_invitation(false, line);
			return;
		}
		if (auto chatbar = UI::get().get_element<UIChatBar>())
		{
			// Q2: 有名字才做成可点击。
			if (name.empty())
				chatbar->show_message(text.c_str(), UIChatBar::ChatChannel::SPOUSE);
			else
				chatbar->show_message("", name, text, UIChatBar::ChatChannel::SPOUSE);
		}
	}

	void ScriptProgressMessageHandler::handle(InPacket& recv) const
	{
		std::string msg = recv.available() ? recv.read_string() : "";
		LOG(LOG_DEBUG, "ScriptProgress len=" << msg.size());
		while (recv.available())
			recv.skip_byte();
		if (msg.empty())
			return;
		auto alarm = UI::get().get_element<UIQuestAlarm>();
		if (!alarm) alarm = UI::get().emplace<UIQuestAlarm>();
		else if (!alarm->is_active()) alarm->makeactive();
		if (alarm)
		{
			alarm->set_tip(msg);
			return;
		}
		if (auto ql = UI::get().get_element<UIQuestLog>())
		{
			if (ql->is_active())
			{
				ql->refresh();
				return;
			}
		}
		if (auto chatbar = UI::get().get_element<UIChatBar>())
			chatbar->show_message(msg.c_str(), UIChatBar::MessageType::YELLOW);
	}

	void FameResponseHandler::handle(InPacket& recv) const
	{
		int8_t status = recv.available() ? recv.read_byte() : 0;
		std::string line;
		if (status == 0)
		{
			std::string name = recv.available() ? recv.read_string() : "";
			int8_t mode = recv.available() ? recv.read_byte() : 0;
			int16_t newfame = recv.available() >= 2 ? recv.read_short() : 0;
			line = std::string(mode ? "Raised" : "Dropped") + " fame of " + name
				+ " (now " + std::to_string(newfame) + ")";
		}
		else if (status == 5)
		{
			std::string from = recv.available() ? recv.read_string() : "";
			int8_t mode = recv.available() ? recv.read_byte() : 0;
			line = from + (mode ? " raised" : " dropped") + " your fame";
		}
		else
		{
			static const char* errs[] = {
				"ok", "Invalid name", "Level too low", "Daily fame limit",
				"Monthly fame limit", "received", "Unexpected fame error"
			};
			line = (status >= 0 && status <= 6) ? errs[status] : "Fame error";
		}
		LOG(LOG_DEBUG, "FameResponse status=" << (int)status);
		while (recv.available())
			recv.skip_byte();
		// CharInfo ensure：刷新人气，不 tip
		if (status == 0 || status == 5)
		{
			int32_t self = Stage::get().get_player().get_oid();
			auto ci = UI::get().get_element<UICharInfo>();
			if (!ci) ci = UI::get().emplace<UICharInfo>(self);
			else if (!ci->is_active()) ci->makeactive();
			if (ci)
			{
				CharInfoRequestPacket(self).dispatch();
				return;
			}
		}
		if (auto chatbar = UI::get().get_element<UIChatBar>())
			chatbar->show_message(line.c_str(), UIChatBar::MessageType::YELLOW);
	}

	void NotifyLevelUpHandler::handle(InPacket& recv) const
	{
		int8_t type = recv.available() ? recv.read_byte() : 0;
		int32_t level = recv.available() >= 4 ? recv.read_int() : 0;
		std::string name = recv.available() ? recv.read_string() : "";
		const char* tag = (type == 1) ? "Family" : (type == 2) ? "Guild" : "Notify";
		std::string line = std::string("<") + tag + "> " + name + " reached Lv." + std::to_string(level);
		LOG(LOG_DEBUG, "NotifyLevelUp type=" << (int)type << " lv=" << level);
		while (recv.available())
			recv.skip_byte();
		if (type == 2)
		{
			auto ui = UI::get().get_element<UIGuild>();
			if (ui && ui->is_active())
			{
				ui->set_notice(line);
				return;
			}
		}
		// type==1（学院成员升级）：R28-B2 —— 不为通知开学院窗；聊天栏一行即可。
		if (auto chatbar = UI::get().get_element<UIChatBar>())
			chatbar->show_message(line.c_str(), UIChatBar::MessageType::YELLOW);
	}

	void NotifyMarriageHandler::handle(InPacket& recv) const
	{
		int8_t type = recv.available() ? recv.read_byte() : 0;
		std::string name = recv.available() ? recv.read_string() : "";
		const char* tag = type ? "Family" : "Guild";
		std::string line = std::string("<") + tag + "> " + name + " is now married";
		LOG(LOG_DEBUG, "NotifyMarriage type=" << (int)type);
		while (recv.available())
			recv.skip_byte();
		auto wed = UI::get().get_element<UIWedding>();
		if (wed && wed->is_active())
		{
			wed->set_invitation(false, line);
			return;
		}
		if (type == 0)
		{
			auto ui = UI::get().get_element<UIGuild>();
			if (ui && ui->is_active())
			{
				ui->set_notice(line);
				return;
			}
		}
		// type==1（学院成员结婚）：R28-B2 不再开学院窗塞 tip；聊天栏一行。
		if (auto chatbar = UI::get().get_element<UIChatBar>())
			chatbar->show_message(line.c_str(), UIChatBar::MessageType::YELLOW);
	}

	void NotifyJobChangeHandler::handle(InPacket& recv) const
	{
		int8_t type = recv.available() ? recv.read_byte() : 0;
		int32_t job = recv.available() >= 4 ? recv.read_int() : 0;
		std::string name = recv.available() ? recv.read_string() : "";
		const char* tag = type ? "Family" : "Guild";
		std::string line = std::string("<") + tag + "> " + name
			+ " advanced (job " + std::to_string(job) + ")";
		LOG(LOG_DEBUG, "NotifyJobChange type=" << (int)type << " job=" << job);
		while (recv.available())
			recv.skip_byte();
		if (type == 0)
		{
			auto ui = UI::get().get_element<UIGuild>();
			if (ui && ui->is_active())
			{
				ui->set_notice(line);
				return;
			}
		}
		// type==1（学院成员转职）：R28-B2 不再开学院窗；聊天栏一行。
		if (auto chatbar = UI::get().get_element<UIChatBar>())
			chatbar->show_message(line.c_str(), UIChatBar::MessageType::YELLOW);
	}
}
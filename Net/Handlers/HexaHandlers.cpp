////////////////////////////////////////////////////////////////////////////////
//  HEXA 矩阵 S→C handler 实现 — 见 .h
//  字段读取顺序严格按与服务端约定的布局（见 IO/UITypes/HexaState.h）。
////////////////////////////////////////////////////////////////////////////////
#include "HexaHandlers.h"

#include "../../IO/UITypes/HexaState.h"

namespace ms
{
	void HexaMatrixInfoHandler::handle(InPacket& recv) const
	{
		if (recv.available() < 4)
			return;
		const int32_t skill_count = recv.read_int();
		if (skill_count < 0 || skill_count > 1000)
			return;

		std::vector<HexaSkillEntry> skills;
		skills.reserve(static_cast<size_t>(skill_count));
		for (int32_t i = 0; i < skill_count; ++i)
		{
			if (recv.available() < 10)
				return;
			HexaSkillEntry e;
			e.skill_id = recv.read_int();
			e.level = recv.read_int();
			e.enabled = static_cast<uint8_t>(recv.read_byte());
			e.disabled = static_cast<uint8_t>(recv.read_byte());
			skills.push_back(e);
		}

		if (recv.available() < 4)
			return;
		const int32_t stat_count = recv.read_int();
		if (stat_count < 0 || stat_count > 1000)
			return;

		std::vector<HexaStatEntry> stats;
		stats.reserve(static_cast<size_t>(stat_count));
		for (int32_t i = 0; i < stat_count; ++i)
		{
			if (recv.available() < 20)
				return;
			HexaStatEntry e;
			e.preset = recv.read_int();
			e.core_id = recv.read_int();
			e.s1 = recv.read_int();
			e.s2 = recv.read_int();
			e.s3 = recv.read_int();
			stats.push_back(e);
		}

		int32_t fragments = 0;
		if (recv.available() >= 4)
			fragments = recv.read_int();

		HexaState::get().set_info(std::move(skills), std::move(stats), fragments);
	}

	void HexaSkillUpdateHandler::handle(InPacket& recv) const
	{
		if (recv.available() < 10)
			return;
		const int32_t skill_id = recv.read_int();
		const int32_t level = recv.read_int();
		const uint8_t enabled = static_cast<uint8_t>(recv.read_byte());
		const uint8_t disabled = static_cast<uint8_t>(recv.read_byte());
		HexaState::get().update_skill(skill_id, level, enabled, disabled);
	}

	void HexaStatUpdateHandler::handle(InPacket& recv) const
	{
		if (recv.available() < 20)
			return;
		const int32_t preset = recv.read_int();
		const int32_t core_id = recv.read_int();
		const int32_t s1 = recv.read_int();
		const int32_t s2 = recv.read_int();
		const int32_t s3 = recv.read_int();
		HexaState::get().update_stat(preset, core_id, s1, s2, s3);
	}

	void HexaMessageHandler::handle(InPacket& recv) const
	{
		if (recv.available() < 12)
			return;
		const int32_t type = recv.read_int();
		const int32_t msg_type = recv.read_int();
		const int32_t core_id = recv.read_int();
		HexaState::get().set_message(type, msg_type, core_id);
	}

	void HexaActivateResultHandler::handle(InPacket& recv) const
	{
		if (recv.available() < 1)
			return;
		const int32_t result = static_cast<int32_t>(recv.read_byte());
		HexaState::get().set_result(result);
	}
}

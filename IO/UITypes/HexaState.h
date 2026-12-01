////////////////////////////////////////////////////////////////////////////////
//  HexaState — HEXA 矩阵 S→C 数据的单例落地（供 handler 写入、UIHexaMatrix 读取）
//
//  字段与服务端约定布局（2026-11-30，两端一致）：
//   · 0x0274 HEXA_MATRIX_INFORMATION：int skillCount + ×{int skillId,int level,byte enabled,byte disabled}
//        + int statCount + ×{int preset,int coreId,int s1,int s2,int s3} + int fragments
//   · 0x0272 HEXA_SKILL_UPDATE：int skillId,int level,byte enabled,byte disabled
//   · 0x0273 HEXA_STAT_UPDATE：int preset,int coreId,int s1,int s2,int s3
//   · 0x0271 HEXA_MESSAGE：int type,int msgType,int coreId
//   · 0x0275 ACTIVATE_RESULT：byte result
//
//  收包线程只写 POD/vector，UI 主线程读；仿 VCoreState 口径（核心数据非高速流，
//  最坏读到上一帧快照，故不加锁）。set_* 一次性整体覆盖，避免半截列表被 UI 看见。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include <cstdint>
#include <vector>

namespace ms
{
	struct HexaSkillEntry
	{
		int32_t skill_id = 0;   // connectSkill（1141500 等）
		int32_t level = 0;
		uint8_t enabled = 0;
		uint8_t disabled = 0;
	};

	struct HexaStatEntry
	{
		int32_t preset = 0;
		int32_t core_id = 0;
		int32_t s1 = 0;
		int32_t s2 = 0;
		int32_t s3 = 0;
	};

	class HexaState
	{
	public:
		static HexaState& get()
		{
			static HexaState instance;
			return instance;
		}

		std::vector<HexaSkillEntry> skills;
		std::vector<HexaStatEntry> stats;
		int32_t fragments = 0;
		uint32_t info_seq = 0;    // information 整体覆盖后 +1

		int32_t last_type = 0;
		int32_t last_msg_type = 0;
		int32_t last_core_id = 0;
		uint32_t msg_seq = 0;

		int32_t last_result = 0;
		uint32_t result_seq = 0;

		void set_info(std::vector<HexaSkillEntry>&& sk, std::vector<HexaStatEntry>&& st, int32_t frag)
		{
			skills = std::move(sk);
			stats = std::move(st);
			fragments = frag;
			++info_seq;
		}

		void update_skill(int32_t skill_id, int32_t level, uint8_t enabled, uint8_t disabled)
		{
			for (auto& e : skills)
				if (e.skill_id == skill_id) { e.level = level; e.enabled = enabled; e.disabled = disabled; ++info_seq; return; }
			skills.push_back({ skill_id, level, enabled, disabled });
			++info_seq;
		}

		void update_stat(int32_t preset, int32_t core_id, int32_t s1, int32_t s2, int32_t s3)
		{
			for (auto& e : stats)
				if (e.preset == preset && e.core_id == core_id) { e.s1 = s1; e.s2 = s2; e.s3 = s3; ++info_seq; return; }
			stats.push_back({ preset, core_id, s1, s2, s3 });
			++info_seq;
		}

		void set_message(int32_t type, int32_t msg_type, int32_t core_id)
		{
			last_type = type;
			last_msg_type = msg_type;
			last_core_id = core_id;
			++msg_seq;
		}

		void set_result(int32_t result)
		{
			last_result = result;
			++result_seq;
		}
	};
}

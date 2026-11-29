////////////////////////////////////////////////////////////////////////////////
//	Family 出站：OPEN_FAMILY(146) / OPEN_FAMILY_PEDIGREE(145)
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../OutPacket.h"
#include "../../Gameplay/Stage.h"

namespace ms
{
	class OpenFamilyPacket : public OutPacket
	{
	public:
		OpenFamilyPacket() : OutPacket(OutPacket::Opcode::OPEN_FAMILY) {}
	};

	class OpenFamilyPedigreePacket : public OutPacket
	{
	public:
		// s9 OpenFamilyPedigreeHandler:38 要 readString() 取目标角色名再 showPedigree。
		// 旧实现发空包 → 服务端读不到 target → 不回 FAMILY_CHART_RESULT → 家谱白框永远 0。
		// 对齐 s9 @0x91 契约：带角色名。默认空串=查自己（服务端 findByName("") 失败时兜底逻辑见 handler）。
		// 默认查自己的家谱：s9 OpenFamilyPedigreeHandler findByName(readString())。
		OpenFamilyPedigreePacket()
			: OutPacket(OutPacket::Opcode::OPEN_FAMILY_PEDIGREE)
		{
			write_string(Stage::get().get_player().get_name());
		}
		// 查指定角色（CharInfo 预名 / 家谱导航）。
		explicit OpenFamilyPedigreePacket(const std::string& name)
			: OutPacket(OutPacket::Opcode::OPEN_FAMILY_PEDIGREE)
		{
			write_string(name);
		}
	};

	class FamilyAddPacket : public OutPacket
	{
	public:
		FamilyAddPacket(const std::string& name) : OutPacket(OutPacket::Opcode::ADD_FAMILY)
		{
			write_string(name);
		}
	};

	class FamilyAcceptPacket : public OutPacket
	{
	public:
		FamilyAcceptPacket(int32_t inviter_id, const std::string& inviter_name, bool accept)
			: OutPacket(OutPacket::Opcode::ACCEPT_FAMILY)
		{
			write_int(inviter_id);
			write_string(inviter_name);
			write_byte(accept ? 1 : 0);
		}
	};

	class FamilyPreceptPacket : public OutPacket
	{
	public:
		FamilyPreceptPacket(const std::string& message)
			: OutPacket(OutPacket::Opcode::CHANGE_FAMILY_MESSAGE)
		{
			write_string(message);
		}
	};

	/// s9 FamilySummonResponseHandler：string familyName + byte accept
	class FamilySummonResponsePacket : public OutPacket
	{
	public:
		FamilySummonResponsePacket(const std::string& family_name, bool accept)
			: OutPacket(OutPacket::Opcode::FAMILY_SUMMON_RESPONSE)
		{
			write_string(family_name);
			write_byte(accept ? 1 : 0);
		}
	};

	/// s9 FamilyUseHandler：int entitlementOrdinal + optional string targetName
	/// 0=FAMILY_REUINION, 1=SUMMON_FAMILY（需 name）
	class FamilyUsePacket : public OutPacket
	{
	public:
		FamilyUsePacket(int32_t entitlement, const std::string& target_name = {})
			: OutPacket(OutPacket::Opcode::USE_FAMILY)
		{
			write_int(entitlement);
			if (!target_name.empty())
				write_string(target_name);
		}
	};

	/// s9 SEPARATE_FAMILY_BY_SENIOR(0x94)：int juniorCid
	class FamilySeparateSeniorPacket : public OutPacket
	{
	public:
		explicit FamilySeparateSeniorPacket(int32_t junior_cid)
			: OutPacket(OutPacket::Opcode::SEPARATE_FAMILY_BY_SENIOR)
		{
			write_int(junior_cid);
		}
	};

	/// s9 SEPARATE_FAMILY_BY_JUNIOR(0x95)：empty
	class FamilySeparateJuniorPacket : public OutPacket
	{
	public:
		FamilySeparateJuniorPacket()
			: OutPacket(OutPacket::Opcode::SEPARATE_FAMILY_BY_JUNIOR)
		{
		}
	};
}

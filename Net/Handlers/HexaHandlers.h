////////////////////////////////////////////////////////////////////////////////
//  HEXA 矩阵 5 个 S→C handler（TMS282 原生号 0x0271/0272/0273/0274/0275）
//  字段布局与服务端约定（2026-11-30，两端一致），见 IO/UITypes/HexaState.h。
//  收包线程只写 HexaState 单例，UI 主线程读（仿 VCoreHandlers）。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../PacketHandler.h"

namespace ms
{
	// 0x0274 HEXA_MATRIX_INFORMATION
	class HexaMatrixInfoHandler : public PacketHandler
	{
	public:
		void handle(InPacket& recv) const override;
	};

	// 0x0272 HEXA_SKILL_UPDATE
	class HexaSkillUpdateHandler : public PacketHandler
	{
	public:
		void handle(InPacket& recv) const override;
	};

	// 0x0273 HEXA_STAT_UPDATE
	class HexaStatUpdateHandler : public PacketHandler
	{
	public:
		void handle(InPacket& recv) const override;
	};

	// 0x0271 HEXA_MESSAGE
	class HexaMessageHandler : public PacketHandler
	{
	public:
		void handle(InPacket& recv) const override;
	};

	// 0x0275 HEXA_MATRIX_ACTIVATE_RESULT
	class HexaActivateResultHandler : public PacketHandler
	{
	public:
		void handle(InPacket& recv) const override;
	};
}

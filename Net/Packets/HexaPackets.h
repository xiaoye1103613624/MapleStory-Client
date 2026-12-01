////////////////////////////////////////////////////////////////////////////////
//  HEXA_MATRIX_OPERATION (C→S 0x0490 = 1168) — HEXA 矩阵请求包
//
//  【字段布局按 TMS282.5 Tms282HexaMatrixRequest.java:10-16 的 265 body 对齐】
//   body = int type + 按 type 变长字段：
//     type 0 激活：int coreId
//     type 1 强化：int coreId, int levels, int costs...
//     type 2 属性：int coreId, 3×int stats
//     type 3 权重：int coreId, 8-byte weight
//     type 5 preset：int coreId, int preset
//     type 7：8-byte cost, int n, ...
//     type 8：string
//   type 上限 8（MAX_OPERATION_TYPE）。客户端开窗用 type=0? 不——查询走服务端下发，
//   开窗由服务端主动发 HEXA_MATRIX_INFORMATION(0x0274)，本包仅承载用户操作。
//
//  opcode 号由用户 2026-11-30 拍板：TMS282 原生号 0x0490（两端统一，已验证 083 空闲）。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../OutPacket.h"

#include <cstdint>
#include <vector>

namespace ms
{
	class HexaMatrixOperationPacket : public OutPacket
	{
	public:
		// type 0 激活核心：coreId（connectSkill 对应的 core id，如 10000000）。
		static HexaMatrixOperationPacket activate(int32_t core_id)
		{
			HexaMatrixOperationPacket p(0);
			p.write_int(core_id);
			return p;
		}

		// type 1 强化核心：coreId + 强化的等级数 + 每级消耗(简化版传 0)。
		static HexaMatrixOperationPacket enforce(int32_t core_id, int32_t levels)
		{
			HexaMatrixOperationPacket p(1);
			p.write_int(core_id);
			p.write_int(levels);
			p.write_int(0);   // costs 占位（简化版由服务端按 core 等级计算）
			return p;
		}

		// type 2 属性点分配：coreId + 3 项属性。
		static HexaMatrixOperationPacket set_stats(int32_t core_id, int32_t s1, int32_t s2, int32_t s3)
		{
			HexaMatrixOperationPacket p(2);
			p.write_int(core_id);
			p.write_int(s1);
			p.write_int(s2);
			p.write_int(s3);
			return p;
		}

	private:
		explicit HexaMatrixOperationPacket(int32_t type)
			: OutPacket(OutPacket::Opcode::HEXA_ACTION)
		{
			write_int(type);
		}
	};
}

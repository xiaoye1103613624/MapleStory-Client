//////////////////////////////////////////////////////////////////////////////////
// ColorPrismPackets — 七彩棱镜 C→S 发包（中文包协议，Opcode 0x11D）。
//
// 完整染色（2026-12-22）：0x11D 的 CONFIRM/CLEAR 统一以 tintKey 为目标键，
// 覆盖 coloring-prism2 的全部目标空间，服务端 ColoringPrismHandler 逐字对齐：
//   byte action
//     0 REQUEST — 无 body，服务端回 DYE_LIST(0x184 resp=1)。
//     1 CONFIRM — int tintKey, int hueBits, int satBits, int lightBits,
//                 short prismPos, byte layer（float 位原样写）。
//     2 CLEAR   — int tintKey, short prismPos, byte layer。
// tintKey：itemId（装备本体 / stage 现金特效）、itemId+10000000（装备特效图层）、
//          1/2/3（HAIR/FACE/SKIN）、skillId+30000000（技能）。
// hueBits 为有符号短整提升的 int（正旋转 / 负绝对 -(deg+1)），
// satBits/lightBits 为 [-100,100] 的 int，与 TintCache::HSL 一致。
// 浮点位用 memcpy(float→int32_t) 还原服务端 Float.intBitsToFloat，禁止强转丢位。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../OutPacket.h"

#include <cstdint>
#include <cstring>

namespace ms
{
	// action 常量（与服务端 ColoringPrismHandler / 客户端 handler 一致）
	static constexpr uint8_t CP_ACTION_REQUEST = 0;
	static constexpr uint8_t CP_ACTION_CONFIRM = 1;
	static constexpr uint8_t CP_ACTION_CLEAR = 2;

	/// 已穿戴槽的 invType 固定为有符号 -1（EQUIPPED）。服务端以 signed readByte 读。
	static constexpr int8_t CP_INVTYPE_EQUIPPED = -1;
	static constexpr int32_t CP_KEY_HAIR = 1;
	static constexpr int32_t CP_KEY_FACE = 2;
	static constexpr int32_t CP_KEY_SKIN = 3;
	static constexpr int32_t CP_KEY_EFFECT_BIAS = 10000000;
	static constexpr int32_t CP_KEY_SKILL_BIAS = 30000000;
	static constexpr int32_t CP_PRISM_ITEM = 5782000;

	/// float → IEEE754 bit pattern（等价 Java Float.floatToIntBits）。
	inline int32_t cp_float_bits(float value)
	{
		int32_t raw = 0;
		std::memcpy(&raw, &value, sizeof(raw));
		return raw;
	}

	/// action=0：请求本人染色列表（无 body）。
	class ColorPrismRequestPacket : public OutPacket
	{
	public:
		ColorPrismRequestPacket() : OutPacket(OutPacket::Opcode::COLORING_PRISM_ACTION)
		{
			write_byte(CP_ACTION_REQUEST);
		}
	};

	/// action=1：确认染色。hue∈[-360,359]、chroma/bright∈[-100,100]，按位写入。
	class ColorPrismConfirmPacket : public OutPacket
	{
	public:
		ColorPrismConfirmPacket(int32_t tint_key, int16_t hue, int8_t chroma, int8_t bright,
			int16_t prism_pos = -1, uint8_t layer = 0)
			: OutPacket(OutPacket::Opcode::COLORING_PRISM_ACTION)
		{
			write_byte(CP_ACTION_CONFIRM);
			write_int(tint_key);
			write_int(static_cast<int32_t>(hue));
			write_int(static_cast<int32_t>(chroma));
			write_int(static_cast<int32_t>(bright));
			write_short(prism_pos);
			write_byte(layer);
		}
	};

	/// action=2：清除某个 tintKey 的染色（还原原型）。
	class ColorPrismClearPacket : public OutPacket
	{
	public:
		ColorPrismClearPacket(int32_t tint_key, int16_t prism_pos = -1, uint8_t layer = 0)
			: OutPacket(OutPacket::Opcode::COLORING_PRISM_ACTION)
		{
			write_byte(CP_ACTION_CLEAR);
			write_int(tint_key);
			write_short(prism_pos);
			write_byte(layer);
		}
	};
}

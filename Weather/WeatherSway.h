//////////////////////////////////////////////////////////////////////////////////
// 草木摇摆 MVP（对齐 weathersway 思路，本端无 COM shear）：
// 进图扫描地图 Obj，白名单 nature 生成奇数剪变帧；Obj::draw 命中则替画。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../Graphics/MemoryTexture.h"
#include "../Template/Point.h"

#ifdef USE_NX
#include <nlnx/node.hpp>
#endif

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace ms
{
	namespace weather
	{
		class Sway
		{
		public:
			static Sway& get();

#ifdef USE_NX
			// 进图：扫描 map 根的 life/obj 层，装白名单植物。
			void on_map_loaded(nl::node map_src);
#endif
			void update(uint16_t timestep);
			void clear();

			// Obj::draw 调用：若该放置点被接管则画当前剪变帧并返回 true。
			bool draw_replacement(Point<int16_t> world_pos, bool flip,
				Point<int16_t> viewpos, float alpha) const;

		private:
			Sway() = default;

			static constexpr int kFrames = 7;          // 奇数，中间直立
			static constexpr int kMaxObj = 32;
			static constexpr float kLeanMax = 0.055f;  // 风暴最大倾角（相对高度）
			static constexpr size_t kPixelBudget = 3u * 1024u * 1024u;

			struct Entry
			{
				Point<int16_t> pos;
				bool flip = false;
				Point<int16_t> origin;
				std::vector<MemoryTexture> frames; // size == kFrames
				float phase = 0.0f;
			};

			std::vector<Entry> entries_;
			// key = (x<<16) ^ (y & 0xffff) — 同点碰撞极少
			std::unordered_map<uint32_t, size_t> by_pos_;
			uint32_t elapsed_ms_ = 0;
			size_t pixels_used_ = 0;
			size_t next_atlas_id_ = 0xE8000001u;

			static uint32_t pos_key(Point<int16_t> p);
			bool build_frames(const class Texture& src, Entry& out);
		};
	}
}

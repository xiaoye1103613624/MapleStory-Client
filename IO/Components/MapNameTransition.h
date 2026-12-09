//////////////////////////////////////////////////////////////////////////////////
//	地图名过场动画（还原原生 Map/Effect.img/maplemap/enter/<组>/0..16）
//	2026-12-07：过图黑幕期播放，替代纯黑屏。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../../Graphics/Animation.h"
#include "../../Graphics/Texture.h"

#include <cstdint>
#include <string>

namespace ms
{
	class MapNameTransition
	{
	public:
		MapNameTransition();

		// 过图时调用：按mapid选enter组加载动画并开始播放。
		void play(int32_t mapid);

		void update();
		void draw(float alpha) const;

		bool is_playing() const;

	private:
		Animation anim;
		bool playing = false;
		Point<int16_t> pos;         // 归一化居中后的绘制位置
		uint16_t elapsed = 0;
		uint16_t total = 0;

		// mapid → enter组名（最长前缀匹配，匹配不到返回空串→fallback不播）。
		static std::string group_for(int32_t mapid);
	};
}

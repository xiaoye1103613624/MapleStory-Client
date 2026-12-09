//////////////////////////////////////////////////////////////////////////////////
//	地图名过场动画实现（2026-12-07）
//////////////////////////////////////////////////////////////////////////////////
#include "MapNameTransition.h"

#include "../../Constants.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	// live实证14组（mapid前缀），按位数从长到短匹配。
	static const char* ENTER_GROUPS[] = {
		"104000000",
		"1000000", "1010000", "1010100", "1010200", "1010300", "1010400", "1020000", "2000000",
		"10000", "20000", "30000", "40000", "50000"
	};

	MapNameTransition::MapNameTransition() = default;

	std::string MapNameTransition::group_for(int32_t mapid)
	{
		const std::string s = std::to_string(mapid);
		for (const char* g : ENTER_GROUPS)
		{
			const std::string gs(g);
			if (s.size() >= gs.size() && s.compare(0, gs.size(), gs) == 0)
				return gs;
		}
		return std::string();
	}

	void MapNameTransition::play(int32_t mapid)
	{
		playing = false;
#ifdef USE_NX
		const std::string group = group_for(mapid);
		if (group.empty())
			return; // 冷门图无enter组→fallback纯黑幕（原生同样）
		nl::node enter = nl::nx::Map["Effect.img"]["maplemap"]["enter"][group];
		if (!enter)
			return;
		anim = Animation(enter);
		if (anim.get_frame_count() == 0)
			return;

		// 取最大帧尺寸归一化居中（各帧尺寸不同：152x53~225x91）。
		int16_t maxw = 0, maxh = 0;
		Point<int16_t> origin;
		nl::node enter_full = nl::nx::Map["Effect.img"]["maplemap"]["enter"][group];
		for (nl::node f : enter_full)
		{
			Texture tex(f);
			if (!tex.is_valid())
				continue;
			Point<int16_t> d = tex.get_dimensions();
			if (d.x() > maxw) maxw = d.x();
			if (d.y() > maxh) maxh = d.y();
			if (origin.x() == 0 && origin.y() == 0)
				origin = tex.get_origin();
		}
		const int16_t vw = Constants::Constants::get().get_viewwidth();
		const int16_t vh = Constants::Constants::get().get_viewheight();
		pos = Point<int16_t>((vw - maxw) / 2 + origin.x(), (vh - maxh) / 2 + origin.y());

		total = anim.total_delay();
		elapsed = 0;
		anim.reset();
		playing = true;
#endif
	}

	void MapNameTransition::update()
	{
		if (!playing)
			return;
		if (!anim.update(Constants::TIMESTEP, false))
		{
			playing = false; // 末帧停留后结束（settle）
			return;
		}
		elapsed += Constants::TIMESTEP;
		if (total > 0 && elapsed >= total)
			playing = false;
	}

	void MapNameTransition::draw(float alpha) const
	{
		if (!playing)
			return;
		anim.draw(DrawArgument(pos), alpha);
	}

	bool MapNameTransition::is_playing() const
	{
		return playing;
	}
}

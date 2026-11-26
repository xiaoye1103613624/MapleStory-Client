//////////////////////////////////////////////////////////////////////////////////
//	Minimal taming-mob (mount) look for MONSTER_RIDING preview
//////////////////////////////////////////////////////////////////////////////////
#include "TamingMobLook.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

#include "../../Util/Misc.h"

#include <string>

namespace ms
{
	void TamingMobLook::set_itemid(int32_t iid)
	{
		if (iid == itemid && has_anim)
			return;

		clear();
		itemid = iid;
		if (iid <= 0)
			return;

		// 坐骑外观帧真身在 Data/Character/TamingMob/ 下的 01902xxx.img（8 位补零），
		// 而 Data/TamingMob/0001-0010.img 只有 info/{speed,jump,fs,fatigue} 属性桩。
		// 旧实现只读 nl::nx::TamingMob（=Data/TamingMob）故永远空画——是路径 bug，非数据缺失。
		// 证据：orange-wz MCP 读 live Character/TamingMob/01902000.img 有
		// walk1=4/stand1=6/tired/jump/rope/fly 完整帧；三端 IDA 亦证实 190 系走外观动画。
		// 先试补零 8 位（01902000），再试原样/7 位兼容其它命名；最后回退属性桩根。
		std::string strid8 = string_format::extend_id(iid, 8);
		std::string strid = std::to_string(iid);
		nl::node src = nl::nx::Character["TamingMob"][strid8 + ".img"];
		if (!src)
			src = nl::nx::Character["TamingMob"][strid + ".img"];
		if (!src)
			src = nl::nx::Character["TamingMob"][strid];
		if (!src)
			src = nl::nx::TamingMob[strid + ".img"];  // 兼容桩根/其它版本命名
		if (!src)
			return;

		// 原生帧名优先级：01902xxx 实测为 stand1/walk1（各含多帧）；
		// 保留 stand/stand0、walk/move 兜底兼容桩根与其它版本。
		nl::node stand_n = src["stand"];
		if (!stand_n)
			stand_n = src["stand0"];
		if (!stand_n)
			stand_n = src["stand1"];
		if (!stand_n)
			stand_n = src["stand2"];
		nl::node walk_n = src["walk"];
		if (!walk_n)
			walk_n = src["walk1"];
		if (!walk_n)
			walk_n = src["walk2"];
		if (!walk_n)
			walk_n = src["move"];

		if (stand_n)
		{
			stand = Animation(stand_n);
			has_stand = true;
		}
		if (walk_n)
		{
			walk = Animation(walk_n);
			has_walk = true;
		}

		has_anim = has_stand || has_walk;
		if (!has_anim)
			itemid = 0;
	}

	void TamingMobLook::clear()
	{
		itemid = 0;
		has_anim = false;
		has_stand = false;
		has_walk = false;
		use_walk = false;
		stand = Animation();
		walk = Animation();
	}

	void TamingMobLook::draw(Point<int16_t> absp, bool f, float alpha) const
	{
		if (!has_anim)
			return;

		const bool walking = use_walk && has_walk;
		const Animation& anim = walking ? walk : (has_stand ? stand : walk);
		// 坐骑锚在脚下略下移，避免完全盖住角色中心。
		anim.draw(DrawArgument(absp + Point<int16_t>(0, 4), f), alpha);
	}

	void TamingMobLook::update()
	{
		if (!has_anim)
			return;
		if (use_walk && has_walk)
			walk.update();
		else if (has_stand)
			stand.update();
		else if (has_walk)
			walk.update();
	}

	void TamingMobLook::set_moving(bool moving)
	{
		use_walk = moving && has_walk;
	}
}

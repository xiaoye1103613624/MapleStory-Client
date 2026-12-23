//////////////////////////////////////////////////////////////////////////////////
//	This file is part of the continued Journey MMORPG client					//
//	Copyright (C) 2015-2019  Daniel Allendorf, Ryan Payton						//
//																				//
//	This program is free software: you can redistribute it and/or modify		//
//	it under the terms of the GNU Affero General Public License as published by	//
//	the Free Software Foundation, either version 3 of the License, or			//
//	(at your option) any later version.											//
//																				//
//	This program is distributed in the hope that it will be useful,				//
//	but WITHOUT ANY WARRANTY; without even the implied warranty of				//
//	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the				//
//	GNU Affero General Public License for more details.							//
//																				//
//	You should have received a copy of the GNU Affero General Public License	//
//	along with this program.  If not, see <https://www.gnu.org/licenses/>.		//
//////////////////////////////////////////////////////////////////////////////////
#include "Skill.h"

#include "../../Character/SkillId.h"
#include "../../Character/Player.h"
#include "../../Data/SkillData.h"
#include "../../Graphics/Animation.h"   // 方案B：effect3/effect4 大帧尺寸探测
#include "../../Constants.h"            // 方案B：多分辨率视口 get_viewwidth/get_viewheight
#include "../../IO/UITypes/VCoreState.h"
#include "../../Util/Misc.h"
#include "../../Util/Randomizer.h"
#include "../../Configuration.h"
#include "../../Util/DiagTrace.h"   // 6转特效 fit 分流真机诊断
#include <algorithm>
#include <cstring>   // std::strcmp：extra_nodes 循环内 screen 分支识别

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	Skill::Skill(int32_t id) : skillid(id)
	{
		const SkillData& data = SkillData::get(skillid);

		std::string strid;

		if (skillid < 10000000)
			strid = string_format::extend_id(skillid, 7);
		else
			strid = std::to_string(skillid);

		nl::node src = nl::nx::Skill[string_format::skill_namespace(skillid) + ".img"]["skill"][strid];

		projectile = true;
		overregular = false;

		sound = std::make_unique<SingleSkillSound>(strid);

		// ====================================================================
		// 5/6转技能施放特效（VSkill/Hexa，权威 192/282）
		// --------------------------------------------------------------------
		// audit EFFECT-CHAIN-2026-12-01:21 定位：5/6转技能无经典 effect 节点，
		// 旧工厂落 NoUseEffect（空 apply）→ 释放无可见特效。此处在既有 effect
		// 选择之前插入权威节点检测，命中则生成真实 VSkillUseEffect：
		//   - 192 400011001：summon/summoned 59帧 DXT5（sk 源节点存在才挂）。
		//   - 282 1141500：hit/0/0..10 CANVAS 真PNG帧（hit 节点存在才挂）。
		// 守卫条件严格按节点存在与否，旧技能（有 level/effect 树）完全走原分支，零回归。
		// ====================================================================
		// 5/6转判定必须满足「无经典 level 子树」+「有 summon/hit 权威动画节点」，
		// 否则老技能带 summon/hit 节点时会被误挂 VSkillUseEffect 覆盖原特效（回归风险）。
		// common 公式不是必要条件：live 134.img/1341500 只有 icon/hit 无 common。
		// 因此下面只算 vskill_anim_id，真正挂载放在 useeffect 选择的末尾兜底分支
		// （原 NoUseEffect 位置），确保有 level/effect 树的技能完全走原逻辑。
		const SkillData& vdata = SkillData::get(skillid);
		// 2026-12-04 6转特效不挂修复（方案①，最小侵入）：
		// 原判定 is_vskill = has_common_formulas && level.size()==0 在 live 134.img/1341500
		// 上失败——该技能只有 icon/hit 子树、无 common 公式（orange-wz 实证），
		// 导致 is_vskill=false → vskill_anim_id 空 → 落 NoUseEffect → 施放无特效。
		// 修正：5/6转的本质特征是「无经典 level/<lv> 子树」；只要有 summon/hit 权威动画
		// 节点，即使无 common 也应按 VSkill 挂特效。has_common 仅保留给需要公式的技能。
		// 零回归：仍要求 level.size()==0（老技能有 level 树，一律不走此分支），
		// 且最末挂载点 :103 仍要求 !has_classic_effect（有 effect 树的技能完全走原逻辑）。
		bool no_level_tree = src["level"].size() == 0;
		bool has_summon = src["summon"].size() > 0;
		bool has_vskill_hit = src["hit"].size() > 0; // 6转：hit/0/0..10 CANVAS 帧
		// has_common 保留供他处引用（common→Stats 合成在 SkillData 内部完成，不在此决策）。
		bool has_common = vdata.has_common_formulas();
		bool is_vskill = no_level_tree && (has_common || has_summon || has_vskill_hit);
		std::string vskill_anim_id;
		if (is_vskill && has_summon)
			vskill_anim_id = "summoned";       // 5转召唤入场帧（192 summon/summoned）
		else if (is_vskill && has_vskill_hit)
			vskill_anim_id = "0";              // 6转 hit 组号（282 hit/0/0..10，get_animation("0")→hit/0 8帧）
		// [2026-12-07] effect3/effect4(从1起帧)在下方 extra_nodes 段走 VSkillUseEffect 整LIST播放，
		// 不在此处设 vskill_anim_id，避免与 TwoHandedUseEffect(effect/1) 重复挂同一技能。

		bool byleveleffect = src["CharLevel"]["10"]["effect"].size() > 0;
		bool multieffect = src["effect0"].size() > 0;
		bool isanimation = src["effect"]["0"].data_type() == nl::node::type::bitmap;
		bool haseffect1 = src["effect"]["1"].size() > 0;
		// 经典 effect 节点存在即不走 V 技能兜底：与下面原分支判定同口径，保证零回归。
		bool has_classic_effect = byleveleffect || multieffect || isanimation || haseffect1;

		if (byleveleffect)
		{
			useeffect = std::make_unique<ByLevelUseEffect>(src);
		}
		else if (multieffect)
		{
			useeffect = std::make_unique<MultiUseEffect>(src);
		}
		else
		{
			// isanimation/haseffect1 已在上方公共判定中计算，复用（避免重复声明）。
			if (isanimation)
			{
				useeffect = std::make_unique<SingleUseEffect>(src);
			}
			else if (haseffect1)
			{
				useeffect = std::make_unique<TwoHandedUseEffect>(src);
			}
			else if (!vskill_anim_id.empty() && !has_classic_effect)
			{
				// 5/6转权威节点命中且无经典 effect：生成真实施放特效替代 NoUseEffect。
				// 此分支仅在原 NoUseEffect 位置生效，旧技能零回归。
				useeffect = std::make_unique<VSkillUseEffect>(skillid, vskill_anim_id);
				// 日志闭环（2026-12-01）：真机抓 "[Skill] VSkill useeffect" 确认
				// 400011004 实走 5/6转 VSkill 分支（而非旧 NoUseEffect 静默返回）。
				// 实际加载帧数由 VSkillUseEffect 构造函数以
				// "[SkillUseEffect] VSkillUseEffect ... frames=N" 紧随打印。
				LOG(LOG_INFO, "[Skill] VSkill useeffect skillid=" << skillid
					<< " anim=" << vskill_anim_id
					<< " frames=" << static_cast<VSkillUseEffect*>(useeffect.get())->frame_count()
					<< " summon=" << (int)has_summon
					<< " hit=" << (int)has_vskill_hit);
			}
			else
			{
				switch (skillid)
				{
				case SkillId::IRON_BODY:
				case SkillId::MAGIC_ARMOR:
					useeffect = std::make_unique<IronBodyUseEffect>();
					break;
				default:
					useeffect = std::make_unique<NoUseEffect>();
					break;
				}
			}
		}

		bool bylevelhit = src["CharLevel"]["10"]["hit"].size() > 0;
		bool byskilllevelhit = src["level"]["1"]["hit"].size() > 0;
		bool hashit0 = src["hit"]["0"].size() > 0;
		bool hashit1 = src["hit"]["1"].size() > 0;

		if (bylevelhit)
		{
			if (hashit0 && hashit1)
				hiteffect = std::make_unique<ByLevelTwoHHitEffect>(src);
			else
				hiteffect = std::make_unique<ByLevelHitEffect>(src);
		}
		else if (byskilllevelhit)
		{
			hiteffect = std::make_unique<BySkillLevelHitEffect>(src);
		}
		else if (hashit0 && hashit1)
		{
			hiteffect = std::make_unique<TwoHandedHitEffect>(src);
		}
		else if (hashit0)
		{
			hiteffect = std::make_unique<SingleHitEffect>(src);
		}
		else
		{
			hiteffect = std::make_unique<NoHitEffect>();
		}

		bool hasaction0 = src["action"]["0"].data_type() == nl::node::type::string;
		bool hasaction1 = src["action"]["1"].data_type() == nl::node::type::string;

		if (hasaction0 && hasaction1)
		{
			action = std::make_unique<TwoHandedAction>(src);
		}
		else if (hasaction0)
		{
			action = std::make_unique<SingleAction>(src);
		}
		else if (data.is_final_attack())
		{
			// 三端原生对齐（MinMS Skill.cpp:331-336）：终极攻击被动播 OF 动作池，
			// 不用常规 O1/O2/O3。
			action = std::make_unique<FinalAttackAction>();
			overregular = true;
		}
		else if (data.is_attack())
		{
			bool bylevel = src["level"]["1"]["action"].data_type() == nl::node::type::string;

			if (bylevel)
			{
				action = std::make_unique<ByLevelAction>(src, skillid);
			}
			else
			{
				action = std::make_unique<RegularAction>();
				overregular = true;
			}
		}
		else
		{
			action = std::make_unique<NoAction>();
		}

		// [2026-12-07] 高版本V技能弹道在 shootobj/layerList/b1（非传统 ball）：优先检测，
		// 命中则用 VSkillBullet 取弹道贴图，交 Bullet 飞行系统渲染（外观/命中闭环）。
		bool hasshootobj = src["shootobj"]["layerList"]["b1"].size() > 0;
		bool hasball = src["ball"].size() > 0;
		bool bylevelball = src["level"]["1"]["ball"].size() > 0;

		if (hasshootobj)
		{
			bullet = std::make_unique<VSkillBullet>(src, skillid);
		}
		else if (bylevelball)
		{
			bullet = std::make_unique<BySkillLevelBullet>(src, skillid);
		}
		else if (hasball)
		{
			bullet = std::make_unique<SingleBullet>(src);
		}
		else
		{
			bullet = std::make_unique<RegularBullet>();
			projectile = false;
		}

		// 2026-11-23 校准：瞬移 / 二段跳的施放动画原生直接挂在 Effect/BasicEff.img，
		// Skill.img 的 <skill>/effect 节点里没有对应条目 —— 上面 else 分支必然落到
		// NoUseEffect，这正是用户报「没有动效」的根因。这里在 useeffect 已确定之后
		// 统一覆盖（不改动前面 effect 选择逻辑，零回归面）：
		//   TryRegisterTeleport@0x957b74 播 BasicEff.img/Teleport
		//   DoActiveSkill_BoundJump@0x96be38 播 BasicEff.img/Flying
		// 走 BasicEffUseEffect -> show_attack_effect，尊重 SysOptSkillEffects 画面开关。
		if (SkillId::is_teleport(skillid))
		{
			useeffect = std::make_unique<BasicEffUseEffect>("Teleport");
			LOG(LOG_DEBUG, "[Skill] teleport useeffect=BasicEff/Teleport skillid=" << skillid);
		}
		else if (SkillId::is_flash_jump(skillid))
		{
			useeffect = std::make_unique<BasicEffUseEffect>("Flying");
			LOG(LOG_DEBUG, "[Skill] flashjump useeffect=BasicEff/Flying skillid=" << skillid);
		}

		// 第二轮补齐：orange-wz 跨 img 实证 live Skill/*.img 含 6 类额外特效节点
		// （prepare/keydown/keydownend/screen/special/tile，多为 CANVAS 帧动画）。
		// 首轮只探 210.img 误判为"资源缺源"，此处按节点存在逐个挂接，原地逐帧播放。
		// receiver 三端真缺，不接。finish 已挂接（A2）：四源深核 2026-11-24 用
		// orange-wz 实测 live finish 有 7 节点（111.img×4/1111.img×2/520.img×1），
		// 旧注释"finish 全库无源"已翻案（见 SKILLFX-RESOURCE-AUDIT.md:20/31）。
		// special/tile 的多段落点物理本端 EffectLayer 暂降级为原地动画
		// （诚实可见近似；special rain→add_fall 接线属后续单项立项）。
		{
			auto composite = std::make_unique<CompositeUseEffect>();
			static const char* extra_nodes[] = {
				"prepare", "keydown", "keydownend", "screen", "special", "tile", "finish",
				// [2026-12-07 终局审计] 400011047 的 repeat/0(208x204 真CANVAS)连招持续段；
				// 1341502 的 effect3/effect4 从1起帧(17+7帧,672x380)。原数组无名→有素材不播。
				"repeat", "effect3", "effect4"
			};
			int added = 0;
			for (const char* node_name : extra_nodes)
			{
				nl::node extra = src[node_name];
				if (!extra || extra.size() == 0)
					continue;

				// [2026-12-07] effect3/effect4 从1起帧，无 ["0"]，ExtraNodeUseEffect 取第0帧会空。
				// [2026-12-15 方案B] 高版本 effect3/effect4 大帧（如 1341502 effect3 1168×808、
				// effect4 876×516，源端无 origin）= 场地技屏幕空间演出，IDA 282 sub_1433BA3F0
				// 证实走独立 FieldSkill 播放器按视口定位；本端旧走 VSkillUseEffect 角色脚底锚点
				// → 大帧左上角贴脚点铺向右下 = 真机"右下角1/4屏漩涡"。按最大帧尺寸分流：
				//   - 大帧（宽>视口半宽 或 高>=视口高）→ ScreenFxLayer fit 模式，多分辨率居中缩放；
				//   - 小帧（如 1311001 158×72 / 5111006 77×150）保持 VSkillUseEffect 角色锚点，零回归。
				if (std::strcmp(node_name, "effect3") == 0 || std::strcmp(node_name, "effect4") == 0)
				{
					// CANVAS 尺寸经 nl::node(bitmap) → Texture::get_dimensions 读取，
					// 用临时 Animation 的按索引只读接口（技能构造期一次性，零播放副作用）。
					Animation probe(extra);
					int16_t max_w = 0, max_h = 0;
					for (size_t i = 0; i < probe.get_frame_count(); ++i)
					{
						Point<int16_t> dim = probe.get_dimensions_at(i);
						if (dim.x() > max_w) max_w = dim.x();
						if (dim.y() > max_h) max_h = dim.y();
					}
					int16_t vw = Constants::Constants::get().get_viewwidth();
					int16_t vh = Constants::Constants::get().get_viewheight();
					// [2026-12-15 实测补强] 真机录屏(21-41)仍见"黑暗契约"(1341502)右下角大漩涡，
					// 说明技能构造期 probe 读尺寸可能为 0（bitmap 未就绪），尺寸判定漏触发。
					// 白名单 = orange-wz 逐帧实证的无origin大帧技能（1341502 effect3 1168×808、
					// effect4 876×516；3241502 effect3 560×268），强制走屏幕空间 fit，不依赖探测。
					bool known_large = (skillid == 1341502 || skillid == 3241502);
					bool is_field_large = known_large || (max_w > vw / 2) || (max_h >= vh);
					if (is_field_large)
					{
						composite->add(std::make_unique<ScreenUseEffect>(extra, /*fit*/true));
						LOG(LOG_INFO, "[Skill] " << node_name << " -> ScreenFxLayer(fit) skillid=" << skillid
							<< " max=" << max_w << "x" << max_h << " view=" << vw << "x" << vh);
						// 真机诊断：确认该节点是否真的走了 fit（Release 下 LOG no-op）
						if (skillid == 1341502 || skillid == 3241502)
								+ " FIT max=" + std::to_string(max_w) + "x" + std::to_string(max_h)
								+ " probe=" + std::to_string(probe.get_frame_count()));
					}
					else
					{
						composite->add(std::make_unique<VSkillUseEffect>(skillid, node_name));
						if (skillid == 1341502 || skillid == 3241502)
								+ " ANCHOR max=" + std::to_string(max_w) + "x" + std::to_string(max_h));
					}
					++added;
					continue;
				}

				// 5/6转 screen 节点 = 全屏场地技演出（IDA 192/282 证实，PLAN §3）。
				// 必须在 extra["0"] 选帧之前分流：screen 的 extra["0"] 是 1×1 透明占位帧，
				// 取它只会播空白；且原生语义是屏幕空间，不是角色脚底锚点。
				// 传整个 LIST（48 帧）给 ScreenUseEffect → ScreenFxLayer，
				// 其余 6 类节点维持原 ExtraNodeUseEffect 路径，一行未改，零回归面。
				if (std::strcmp(node_name, "screen") == 0)
				{
					// [2026-12-15 全屏技能动画普查] screen 大帧（如 12121052 1532×1100、
					// 400021002 1868×1736、400051021 1368×768）在 800×600 design 基准下会溢出。
					// 用 Texture 逐帧读真实尺寸（不依赖 Animation 构造期探测，避免读0），
					// 大帧(>800×600)走 fit 自适应视口，小帧/1×1占位帧保持原 design 基准零回归。
					int16_t sw = 0, sh = 0;
					for (auto sf : extra)
					{
						if (sf.data_type() != nl::node::type::bitmap) continue;
						Texture st(sf);
						Point<int16_t> sd = st.get_dimensions();
						if (sd.x() > sw) sw = sd.x();
						if (sd.y() > sh) sh = sd.y();
					}
					bool screen_large = (sw > 800) || (sh > 600);
					composite->add(std::make_unique<ScreenUseEffect>(extra, /*fit*/screen_large));
					++added;
					LOG(LOG_INFO, "[Skill] screen -> ScreenUseEffect skillid=" << skillid
						<< " max=" << sw << "x" << sh << " fit=" << (int)screen_large);
					continue;
				}

				// tile/sub 节点是 LIST（含 0/1/2 子帧），其余取第 0 帧动画。
				// z 由 Effect(src) 内部读 anim["z"]（默认 0）。
				nl::node anim = extra["0"].size() > 0 ? extra["0"] : extra;
				composite->add(std::make_unique<ExtraNodeUseEffect>(anim));
				++added;
			}
			if (added > 0)
			{
				extrauseeffect = std::move(composite);
				LOG(LOG_DEBUG, "[Skill] extra vfx nodes=" << added << " skillid=" << skillid);
			}
		}
	}

	void Skill::apply_useeffects(Char& user) const
	{
		useeffect->apply(user);
		if (extrauseeffect)
			extrauseeffect->apply(user);

		sound->play_use();
	}

	void Skill::apply_actions(Char& user, Attack::Type type) const
	{
		// 三端原生对齐（MinMS Skill.cpp:491-525，Angel SendSkillUseRequest 指定action）：
		// 爬梯/绳施法时，对「WZ 显式指定 action」的技能改播 ladder2/rope2 帧；
		// RegularAction（无 WZ action）不重定向。
		if (user.is_climbing() && action->is_appointed())
		{
			user.attack(user.get_char_state() == Char::LADDER ? "ladder2" : "rope2");
			return;
		}

		int32_t level = user.get_skilllevel(skillid);
		const SkillData& data = SkillData::get(skillid);
		// 双飞斩/三连环光击破 body 必须匹配飞镖常规投掷(SWINGO1/O2 via RANGED)，
		// 不能被陈旧 wire type 复活成 magic1/2/3 施法帧。
		if (skillid == SkillId::LUCKY_SEVEN || skillid == SkillId::TRIPLE_THROW)
			type = Attack::RANGED;
		else if (skillid == SkillId::THREE_SNAILS)
			type = Attack::MAGIC; // 三蜗牛走魔法攻击
		else if (data.get_stats(level).matk || data.get_stats(1).matk)
			type = Attack::MAGIC;

		action->apply(user, type);
	}

	// Tier-0 被动增幅：WZ req 指向 base 技能，被动自身从不被 cast。
	// 三端原生对齐 MinMS Skill.cpp:541-549，s9 以客户端 damage 权威结算（不吃双算）。
	static const SkillData::Stats* passive_upgrade(const Char& user, int32_t passive_id)
	{
		const int32_t lv = user.get_skilllevel(passive_id);
		if (lv <= 0)
			return nullptr;
		return &SkillData::get(passive_id).get_stats(lv);
	}

	// 属性蓄力码（MinMS Skill.cpp:50-69 / Angel sub_7908E7）：火2 冰1 雷3 圣5。
	static int32_t charge_element_code(int32_t charge_skill)
	{
		switch (charge_skill)
		{
			case SkillId::SWORD_FIRE_CHARGE: case SkillId::BW_FIRE_CHARGE: return 2;
			case SkillId::SWORD_ICE_CHARGE: case SkillId::BW_ICE_CHARGE: return 1;
			case SkillId::SWORD_LIT_CHARGE: case SkillId::BW_LIT_CHARGE: return 3;
			case SkillId::SWORD_HOLY_CHARGE: case SkillId::BW_HOLY_CHARGE: return 5;
			default: return 0;
		}
	}

	static char element_letter(int32_t code)
	{
		switch (code)
		{
			case 1: return 'I';
			case 2: return 'F';
			case 3: return 'L';
			case 4: return 'S';
			case 5: return 'H';
			case 6: return 'D';
			default: return 0;
		}
	}

	void Skill::apply_stats(const Char& user, Attack& attack) const
	{
		int32_t level = user.get_skilllevel(skillid);
		// [TMS282 2026-12-06 功能修复 #3] V核心加成可能把有效等级抬到 30，
		// 但 SkillData 只按 common/maxLevel(25) 合成 1..25 的 Stats，get_stats(30) 返回全 0
		// → damage=0/attackcount=0 → 怪不掉血。钳到 WZ 上限，保证取到最高一级的真实数值。
		const int32_t wz_master = SkillData::get(skillid).get_masterlevel();
		if (wz_master > 0 && level > wz_master)
			level = wz_master;
		const SkillData::Stats stats = SkillData::get(skillid).get_stats(level);

		// 被动增幅族（MinMS Skill.cpp:551-575）：命中技能被对应被动升级时，
		// 用被动等级的 damage% 替换基础 ratio；BULLSEYE 还要把攻击包 skillid
		// 报成被动自身，否则 s9 damage check 390% vs 148% 超 1.5x 被判失败。
		const SkillData::Stats* burst = nullptr;
		bool report_upgrade = false;
		if (skillid == SkillId::PIRATE_DOUBLE_SHOT)
			burst = passive_upgrade(user, SkillId::BURST_FIRE);
		else if (skillid == SkillId::CHARGE)
			burst = passive_upgrade(user, SkillId::ADVANCED_CHARGE);
		else if (skillid == SkillId::HOMING_BEACON_SKILL)
		{
			burst = passive_upgrade(user, SkillId::BULLSEYE);
			report_upgrade = burst != nullptr;
		}
		attack.skill = report_upgrade ? SkillId::BULLSEYE : skillid;

		// 元素属性透传（A1）；CHARGE 无 WZ elemAttr 时按当前属性蓄力回退。
		attack.element = SkillData::get(skillid).get_element();
		if (attack.element.empty() && skillid == SkillId::CHARGE)
		{
			const Player* player = dynamic_cast<const Player*>(&user);
			const char letter = element_letter(player
				? charge_element_code(player->get_buff_skillid(Buffstat::Id::WK_CHARGE)) : 0);
			if (letter != 0)
				attack.element = std::string(1, letter);
		}

		if (stats.fixdamage)
		{
			attack.fixdamage = stats.fixdamage;
			attack.mindamage = static_cast<double>(stats.fixdamage);
			attack.maxdamage = static_cast<double>(stats.fixdamage);
			attack.damagetype = Attack::DMG_FIXED;
		}
		else if (stats.matk)
		{
			// pre-BB 魔法公式（MinMS CharStats.cpp:797-824 / Angel MDamage@0x791617）：
			// min/max 用 MAD² 二次项 + skill mastery 下限，非旧的线性式。
			const auto& cs = static_cast<const Player&>(user).get_stats();
			const float skill_mastery = std::max(cs.get_mastery(), 0.1f + static_cast<float>(stats.mastery) * 0.05f);
			attack.matk += stats.matk;
			attack.mindamage = cs.get_magic_mindamage(stats.matk, skill_mastery);
			attack.maxdamage = cs.get_magic_maxdamage(stats.matk);
			attack.damagetype = Attack::DMG_MAGIC;
			attack.type = Attack::MAGIC;
		}
		else
		{
			float ratio = burst ? burst->damage : stats.damage;
			// ELEMENTAL_BOOST 对烈焰/寒冰喷射是加算（Angel PDamage 0x79006f）。
			if (skillid == SkillId::FLAME_THROWER || skillid == SkillId::ICE_SPLITTER)
				if (const SkillData::Stats* boost = passive_upgrade(user, SkillId::ELEMENTAL_BOOST))
					ratio += boost->damage;
			attack.mindamage *= ratio;
			attack.maxdamage *= ratio;
			attack.damagetype = Attack::DMG_WEAPON;
		}

		attack.critical += stats.critical;
		attack.ignoredef += stats.ignoredef;

		// SACRIFICE 强制无视防御（Angel PDamage hard-skip PDD）。
		if (skillid == SkillId::SACRIFICE)
			attack.ignoredef = 1.0f;

		// ASSASSINATE 潜行秒数倍率：min(stealth_seconds, WZ time)/3+1（整数除法，
		// 满 3 秒才跳档；Angel PDamage 0x79028F）。
		if (skillid == SkillId::ASSASSINATE)
		{
			const int32_t seconds = std::min(
				static_cast<const Player&>(user).stealth_seconds(), stats.time);
			const double factor = static_cast<double>(seconds / 3 + 1);
			attack.mindamage *= factor;
			attack.maxdamage *= factor;
		}

		// criticalDamage 是百分比（105 = +5% 暴伤），叠加到官方暴击倍率区间（基准 1.35）。
		if (stats.criticaldamage > 100.0f)
		{
			float bonus = (stats.criticaldamage - 100.0f) / 100.0f;
			attack.critical_min += bonus;
			attack.critical_max += bonus;
		}
		attack.mobcount = stats.mobcount;
		// VSKILL-RANGE-2026-12-01 第二道防线（声明前移供 :426/:463 共用）：
		// 5/6转 common 公式技能判定，与 :443 段数修复同口径，零回归守卫就靠它。
		const SkillData& skill_data = SkillData::get(skillid);
		// common 公式技能若 stats.hrange 仍为 0（SkillData 合成旧缓存 / 异常路径），
		// 0 会让 Combat.cpp:271 命中区宽度塌成 0 → find_closest 选不中怪。
		// 对齐 Attack.h:85 默认 1.0f 给合理默认；仅 common 公式技能生效，
		// 普通技能沿用 stats.hrange，零回归。
		attack.hrange = (skill_data.has_common_formulas() && stats.hrange <= 0.0f)
			? 1.0f : stats.hrange;

		// 三端原生对齐（MinMS Skill.cpp:660-665）：三蜗牛固定伤害+必中，
		// 走魔法攻击而非弓箭 RANGED。
		if (skillid == SkillId::THREE_SNAILS)
			attack.always_hit = true;

		// 5/6转段数修复（audit EFFECT-CHAIN:22「段数0」）：这类技能无 level/<lv> 子树，
		// 旧 get_stats 全 0 → attackcount=0。SkillData 已按 common 公式合成每级 Stats
		// （attackCount="6"/"14" → stats.attackcount），这里统一取该值。
		// V 技能（common 公式）无远程弹道 bullet 概念，强制走 attackcount 分支，
		// 避免 RANGED 误取 bulletcount=1（合成默认 1）导致段数退化成 1。
		// skill_data 已在上方 :426 前移声明，此处直接复用。
		if (skill_data.has_common_formulas())
		{
			attack.hitcount = stats.attackcount;
			LOG(LOG_DEBUG, "[Skill] VSkill hitcount skillid=" << skillid
				<< " level=" << level << " hitcount=" << (int)attack.hitcount);
		}
		else
		{
			switch (attack.type)
			{
			case Attack::RANGED:
				attack.hitcount = stats.bulletcount;
				break;
			default:
				attack.hitcount = stats.attackcount;
				break;
			}
		}

		// VSKILL-RANGE-2026-12-01 命中区第二道防线：
		// 数据源头 SkillData.cpp common 合成已写入真值/兜底 range，此处再兜一层，
		// 防 stats.range 因旧缓存 / 异常路径仍为空。守卫严格限定 common 公式技能，
		// 普通技能（有 level/<lv> 子树 / WZ 显式 lt/rb）走原分支，零回归。
		if (skill_data.has_common_formulas() && stats.range.empty())
		{
			// 与 SkillData.cpp common 合成同一兜底盒（2026-12-04 放大）：
			//   取同端权威 WZ 真值 400011027 lt(-690,-350)/rb(520,190) 的盒
			//   (-690,520,-350,190)（orange-wz probe 本端+192 双证，详见 SkillData.cpp:265-286
			//   证据注释）；原 (-80,80,-60,40) 过小使 find_closest 选不中怪
			//   （FULL-AUDIT-20261204.md §三:24）。
			attack.range = Rectangle<int16_t>(-690, 520, -350, 190);
			attack.stepped_range = false;
			LOG(LOG_INFO, "[Skill] VSkill range fallback skillid=" << skillid
				<< " level=" << level << " WZ-authoritative (-690,520,-350,190)");
		}
		else if (!stats.range.empty())
		{
			// 三端原生对齐（MinMS Skill.cpp:680-686）：WZ 显式 lt/rb（治疗/呐喊等）
			// 保持轴对齐命中区，不叠加默认投射物的锥形 stepped 标记。
			attack.range = stats.range;
			attack.stepped_range = false;
		}

		if (projectile && !attack.bullet)
		{
			switch (skillid)
			{
			case SkillId::THREE_SNAILS:
				switch (level)
				{
				case 1:
					attack.bullet = 4000019;
					break;
				case 2:
					attack.bullet = 4000000;
					break;
				case 3:
					attack.bullet = 4000016;
					break;
				}
				break;
			default:
				attack.bullet = skillid;
				break;
			}
		}

		if (overregular)
		{
			attack.stance = user.get_look().get_stance();

			if (attack.type == Attack::CLOSE && !projectile)
				attack.range = user.get_afterimage().get_range();
		}
	}

	void Skill::apply_hiteffects(const AttackUser& user, Mob& target) const
	{
		hiteffect->apply(user, target);

		sound->play_hit();

		// 三端原生对齐（MinMS Skill.cpp:735-768，Angel TryDoingMeleeAttack@0x952453）：
		// 忍者冲击 4121008：prop 概率把目标击退，1-10级 100px、11级+ 200px。
		Randomizer randomizer;
		if (skillid == SkillId::NINJA_STORM)
		{
			const SkillData::Stats& st = SkillData::get(skillid).get_stats(user.skilllevel);
			if (st.chance > 0.0f && randomizer.below(st.chance))
				target.push_back(user.skilllevel >= 11 ? 200 : 100);
		}
		// 回马 5101002：把命中怪聚到「攻击者 + 15+rand(0..19)」同一锚点。
		else if (skillid == SkillId::BACK_SPIN_BLOW)
		{
			target.gather(user.position, 15 + static_cast<int32_t>(randomizer.next_int(20)));
		}
	}

	Animation Skill::get_bullet(const Char& user, int32_t bulletid) const
	{
		return bullet->get(user, bulletid);
	}

	uint16_t Skill::get_bullet_rotate_period(const Char& user) const
	{
		// 三端原生对齐（MinMS Skill.cpp:776-779）：委托给弹道资源读 rotatePeriod。
		return bullet ? bullet->get_rotate_period(user) : 0;
	}

	bool Skill::is_attack() const
	{
		return SkillData::get(skillid).is_attack();
	}

	bool Skill::is_final_attack() const
	{
		return SkillData::get(skillid).is_final_attack();
	}

	bool Skill::is_skill() const
	{
		return true;
	}

	int32_t Skill::get_id() const
	{
		return skillid;
	}

	SpecialMove::ForbidReason Skill::can_use(int32_t level, Weapon::Type weapon, const Job& job, uint16_t hp, uint16_t mp, uint16_t bullets) const
	{
		if (level <= 0)
			return FBR_OTHER;

		// 脚本/道具习得技能在 WZ 未装载或 level 表为空时 masterlevel=0，
		// 旧判 level>0 会误拒；仅在 WZ 有有效上限时才钳等级。
		const int32_t wz_master = SkillData::get(skillid).get_masterlevel();
		// [核心强化+5] V 核心抬高技能等级上限：wz_master(25) + 核心加成(5) = 30，
		// 与 Player::get_skilllevel 的叠加口径一致，避免核心加成后的等级被此处钳回。
		// 普通技能/无核心数据时 bonus=0，行为与改动前完全一致（零回归）。
		const int32_t core_bonus = VCoreState::get().get_skill_level_bonus(skillid);
		const int32_t eff_master = wz_master + core_bonus;
		if (wz_master > 0 && level > eff_master)
			return FBR_OTHER;

		// 技能书 level>0（含 help/脚本/GM 授予）即以持有为准；不再用 job.can_use
		// 二次拦截——跨职学来的瞬移/二段跳否则永远 FBR_OTHER。
		(void)job;

		const SkillData::Stats stats = SkillData::get(skillid).get_stats(level);

		if (hp <= stats.hpcost)
			return FBR_HPCOST;

		if (mp < stats.mpcost)
			return FBR_MPCOST;

		const bool is_atk = SkillData::get(skillid).is_attack();

		// 攻击技仍校验武器；瞬移/二段跳等非攻击技允许脚本跨职持有后直接用。
		// [TMS282 2026-12-06] 用 accepts_weapon 支持高版本 V 技能 weapon..weapon9 多武器
		// （原只认单一 reqweapon，持 weapon2 的玩家被误拒 FBR_WEAPONTYPE 打不到怪）。
		if (is_atk && !SkillData::get(skillid).accepts_weapon(weapon))
			return FBR_WEAPONTYPE;

		// 非攻击位移技不耗飞镖；旧逻辑对 CLAW 一律查子弹会误拒二段跳。
		if (!is_atk || stats.bulletcost <= 0)
			return FBR_NONE;

		switch (weapon)
		{
		case Weapon::BOW:
		case Weapon::CROSSBOW:
		case Weapon::CLAW:
		case Weapon::GUN:
			return (bullets >= stats.bulletcost) ? FBR_NONE : FBR_BULLETCOST;
		default:
			return FBR_NONE;
		}
	}
}
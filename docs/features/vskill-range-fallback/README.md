# 5转技能「打不到怪」修复 — range/hrange 兜底（VSKILL-RANGE-2026-12-01）

> 个人学习与技术研究用途，面向单机/离线环境。

## 一、根因（file:line 级，逐行核对）

| 环节 | 文件:行 | 事实 |
| --- | --- | --- |
| 数据源 | `Data/SkillData.cpp:263-270`（改前） | common→Stats 合成时 `hrange=0.0f`、`Rectangle<int16_t>()` 空盒 |
| 消费者 | `Gameplay/Combat/Skill.cpp:458`（改前） | `if(!stats.range.empty())` 不成立 → 不设 `attack.range` |
| 默认值 | `Gameplay/Combat/Attack.h:84-85` | `range` 默认空、`hrange` 默认 1.0f（但被 stats 的 0 覆盖） |
| 命中判定 | `Gameplay/Combat/Combat.cpp:271` | `hrange = range.left() * attack.hrange` → 空盒+0 系数 |
| 选怪 | `Gameplay/Combat/Combat.cpp:478` | `mob->is_in_range(range)` 恒假 → mob_targets 空 → 无伤害 |
| 铁证注释 | `Gameplay/Combat/RegularAttack.cpp:40-44` | 「空 range 让 find_closest 选不中怪」，普攻兜底 `Rectangle(-80,80,-60,40)`，Skill 路径此前缺失 |

## 二、orange-wz MCP 只读 probe 结果（2026-12-01）

路径：`E:/MXD/BeiDou-Client-xy/Data/Skill/40001.img`，key=128B DEFAULT_KEY + GMS IV `TSPHKw==`（AGENTS.md §1/§3），`load_files(exclusive:false)` → `query_nodes/get_node_detail` → `unload_all`，全程只读。

- **`skill/400011004/common` 无 `lt`/`rb`**（11 个子节点：maxLevel/damage/mobCount/attackCount/attackDelay/cooltime/mpCon/cr/ignoreMobpdpR/w/w2）→ **必须走 body-size 兜底**。
- **同类 5转 common 普遍带 `lt`/`rb` 真值**（VECTOR_PROPERTY），实测：
  - 400011003 lt(-500,-150) / rb(30,30)，lt2(-2500,-1500)/rb2(2500,1500)
  - 400011027 lt(-690,-350) / rb(520,190)
  - 400011047 lt(-420,-225) / rb(420,150)
  - 400011068 lt(-650,-400) / rb(100,15)
  - 400011072 lt(-210,-100) / rb(210,30)
  - 400011131 lt(-500,-500) / rb(500,500)，另 `common/range="250+10*x"`（STRING 公式）
  - 400011001 `summon/attack1/info/range/lt(-355,-195)/rb(90,0)`（summon 子树，非 common）
- 裁定：**真值优先 + 无真值兜底**。因 `common.range` 是未校准的 STRING 公式，遵照「禁止想象修改」不臆造 hrange 公式，统一取 `1.0f`（对齐 Attack.h:85）。

## 三、修复（改后行号）

1. `Data/SkillData.cpp:255-316`（common 合成路径）：
   - `:276-288` 先取 WZ `common/lt`+`common/rb` 真值（`Rectangle<int16_t>(lt.x, rb.x, lt.y, rb.y)`），无真值回退 body-size `Rectangle(-80,80,-60,40)`；`:288` `vskill_hrange=1.0f`。
   - `:305` 用 `vskill_hrange`/`vskill_range` 替换原 0/空盒。
   - `:308-316` 上线级 INFO 日志：记录 range 来源（WZ/fallback）、lt/rb 坐标、hrange，线上可一锤定音。
2. `Gameplay/Combat/Skill.cpp:426-434, 466-484`（第二道防线）：
   - `:428` `skill_data` 声明前移（原 :443），供 hrange/range 守卫与段数分支共用。
   - `:433-434` `hrange<=0` 且 common 公式技能 → `1.0f`，普通技能沿用 `stats.hrange`。
   - `:470-477` common 公式技能且 `stats.range.empty()` → body-size 兜底 + INFO 日志；`:478-484` 其余非空 range 走原分支。
3. 零回归：`stats.empty() && common_formulas` 守卫限定；普通技能 `level/<lv>` 的 range 路径（`SkillData.cpp:206-236`）原样不动，Skill.cpp 普通技能分支完全不变。

## 四、编译验证（独立 OutDir/IntDir，不删主 obj、不部署）

- 脚本：`tools/_build_vskill_range_verify.bat`（VS2022 18.x MSBuild，v145，`/t:Rebuild`，DebugType=none）
- 日志：`build-vskill-range-verify.log` → **`BUILD_EXITCODE=0`**
- 两个改动文件均编译：`SkillData.cpp` → `build-vskill-range-verify-obj/SkillData.obj`、`Skill.cpp` → `.../Skill.obj`（均 23:19 生成）
- 产物：`build-vskill-range-verify/MapleStory.exe`（6,064,640 B，23:27:46）
- error 数 0；日志中命中 2 处 `LNK4098/LNK4099` 为**既有 warning**（库冲突/PDB 缺失），非 error。
- warning C4100/4244/4005/4267 等均为全项目既有类型；新增 `static_cast<int16_t>` 未引入新 warning。
- **未部署证据**：live `E:/MXD/BeiDou-Client-xy/MapleStory.exe` 时间戳 2026-12-01 22:38:22、大小 6,255,616 B，与独立产物不同 → 未覆盖 live。

## 五、未做到项 / 真机未验声明

- **未做真机点测**：源码证据 + 编译证据齐全，但未登录游戏实测「5转技能命中怪物并产生伤害」。真机发包/伤害验收未完成，不声称已实测。
- **未做单元/集成测试**：工程无可直接运行的命中判定单测；验证以完整 Rebuild 通过 + 行号级静态核对为主。
- `common/range` 公式（如 400011131 `"250+10*x"`）未解析为 hrange，因语义未经 REA/IDA 校准，按「禁止想象修改」保持 1.0f 默认。若后续 REA/IDA 证实其语义，可再优化。
- 未 git commit、未部署、未碰 ItemParser / 服务端（按约束）。

## 六、产物清单

- 源码改动：`Data/SkillData.cpp`、`Gameplay/Combat/Skill.cpp`
- probe 脚本：`tools/_vskill_common_range_probe.py`、`tools/_vskill_ltrb_values_probe.py`（+ `.out.txt`）
- 编译脚本：`tools/_build_vskill_range_verify.bat`；日志 `build-vskill-range-verify.log`
- 独立 obj/exe：`build-vskill-range-verify-obj/`、`build-vskill-range-verify/`

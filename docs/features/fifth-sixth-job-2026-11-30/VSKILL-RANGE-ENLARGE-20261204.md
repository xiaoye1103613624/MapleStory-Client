# 5转 range 兜底盒放大（2026-12-04）

> 任务：残余根因「5转打不到怪」= range 兜底盒 ±80×(-60,40) 偏小，非「空 range」。skill 门禁：证据驱动、行号级、闭环、零回归。真机未验。

## 根因（file:line）

- `docs/features/fifth-sixth-job-2026-11-30/FULL-AUDIT-20261204.md:21-26`（§三伤害闭环，尤其 :24）：range 兜底已生效（SkillData.cpp:276、Skill.cpp:434/471），但 ±80 盒偏小，怪稍远 find_closest 选不中。
- 原兜底：`Data/SkillData.cpp:276` = Rectangle(-80,80,-60,40)；`Gameplay/Combat/Skill.cpp:474` = 同款小盒；`Gameplay/Combat/RegularAttack.cpp:44` 普攻兜底同款。

## 修复（行号级，改后）

| 文件 | 行 | 改动 |
| --- | --- | --- |
| Data/SkillData.cpp | 272-284 | 新增「兜底盒放大·证据驱动」注释块（两端 probe 裁决） |
| Data/SkillData.cpp | 290 | 兜底盒 `(-80,80,-60,40)` → `(-690,520,-350,190)` |
| Data/SkillData.cpp | 292-301 | **未动**：WZ lt/rb 真值优先分支（有真值技能仍走真值，零回归） |
| Data/SkillData.cpp | 302 | **未动**：hrange=1.0f |
| Data/SkillData.cpp | 324-330 | 上线 LOG 保留（动态打 WZ/fallback + 实际盒坐标） |
| Gameplay/Combat/Skill.cpp | 473-477 | 二次兜底注释同步 |
| Gameplay/Combat/Skill.cpp | 478 | 兜底盒 → `(-690,520,-350,190)` |
| Gameplay/Combat/Skill.cpp | 480-481 | 上线级 LOG 保留，坐标同步 |

## orange-wz probe 证据（本端 + 192 权威）

脚本与原始输出：`_xy_test_temp/vskill-range-20261204/`（probe_local.py/.out、probe_192.py/.out、find192.py）。
调用走 127.0.0.1:10012/mcp（HTTP 探活 400「缺少 Mcp-Session-Id」= 服务在跑，未重启 start-mcp.bat）。

- **本端**：live `hud_sidedock_out/Data/Skill/40001.img`，GMS IV `TSPHKw==` + 128B DEFAULT_KEY。
  - `skill/400011004/common`（probe_local.out:9）：仅 maxLevel/damage/mobCount/attackCount/attackDelay/cooltime/mpCon/cr/ignoreMobpdpR/w/w2 —— **无 lt/rb/range**。
  - `skill/400011003/common/lt=(-500,-150)/rb=(30,30)`（:13）；`400011027 lt=(-690,-350)/rb=(520,190)`（:17）；`400011047 lt=(-420,-225)/rb=(420,150)`（:21）—— 与本端 SkillData.cpp:267-268 注释一致。
- **192 权威**：`Skill_019.wz`，IV `AAAAAA==` + 128B DEFAULT_KEY。
  - `40001.img/skill/400011004/common`（probe_192.out:9-12）：与本端同构，**无 lt/rb/range**（lt/rb/range 查询均「节点路径不存在」）。
  - `400011003 lt(-500,-150)/rb(30,30)`（:22-23）、`400011027 lt(-690,-350)/rb(520,190)`（:28-29）—— 与本端逐字一致。
  - 197 服务端 `wz/Skill.wz` 无 400011004（V 技能不在该 XML 体系）。

## 放大值裁决（禁臆造）

两端 400011004 都无权威 range 可抄；本端普攻兜底又恰是同款小盒（RegularAttack.cpp:44）→ 都无法放大。
取同端同体系 V 技能 **400011027 的真实 WZ 盒 lt(-690,-350)/rb(520,190)**（本端 probe:17 + 192 probe:28-29 双证）作无 lt/rb 时的兜底放大值：属「同端权威值」非臆造，覆盖 400011003/047 跨度，是有证据的保守选择。hrange 保持 1.0f（权威 Attack.h:85 默认）。

## 零回归

- 有 lt/rb 真值的技能：SkillData.cpp:294-301 真值分支未动，仍取 WZ 真值。
- 普通技能路径：Skill.cpp:483-488 / SkillData.cpp:228 未动。
- 两处上线级 LOG（SkillData.cpp:324 / Skill.cpp:480）保留。
- `git diff` 仅 2 个文件、仅兜底盒数值 + 注释 + LOG 文本。

## 编译验证

- 隔离脚本 `build-vskill-range-enlarge-20261204.bat`（独立 OutDir/IntDir/log，/m:1）。
- `MapleStory.vcxproj -> build-vskill-range-enlarge-20261204\MapleStory.exe`，**EXITCODE=0**。
- 日志 `build_vskill_range_enlarge_20261204.log`：`error C` / `error LNK` 行数 **0**；警告为既有的 C4505/C4005/LNK4098 等（历史存量）。

## 未做到 / 风险

- 真机未验：盒放大后是否命中、是否过大（400011027 盒 1210×540，可能超出「接近近战」预期）需真机抓 `Skill.cpp:480` LOG 确认。
- vskill-damage-audit 独立报告文件未找到（已读 FULL-AUDIT §三 + VSKILL-NPE-FIX-20261203.md 伤害闭环文档）。
- 未 git commit / 未部署 / 未碰 ItemParser / 未碰服务端。

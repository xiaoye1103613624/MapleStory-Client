# 6转特效不挂修复 + H2双技能补齐取证（2026-12-04）

> 子任务：vskill-hexa-h2-fix。约束：编译独立 OutDir；不 commit / 不部署 / 不执行 DDL。真机未验。

## 任务A：6转施放特效根本不挂（P0）— 已修复

### 根因（四路取证交叉）
- `docs/features/fifth-sixth-job-2026-11-30/FULL-AUDIT-20261204.md:17`：live 134.img/1341500 无 common 节点 → `Skill.cpp:68 is_vskill = has_common_formulas && level.size()==0` 为 false → 走 NoUseEffect，6转施放无特效。
- orange-wz MCP probe（GMS IV `TSPHKw==` + 128B DEFAULT_KEY，加载 `/e/MXD/BeiDou-Client-xy/Data/Skill/134.img`）：
  - `skill/1341500` 子节点仅 `icon / iconMouseOver / iconDisabled / hit` → **确认无 common，也无 level 树**。
  - `skill/1341500/hit/0/0..7` = 8 帧 DXT5 CANVAS（172×136 ~ 192×216），非 1×1 → 动画帧健康。

### 修复（方案①，最小侵入，零回归）
- 文件：`Gameplay/Combat/Skill.cpp:68-87`（改动后行号；含 :76-86 核心逻辑）。
- 判定从 `has_common && level.size()==0` 放宽为 `no_level_tree && (has_common || has_summon || has_vskill_hit)`：
  - 6转 H1（无 common、无 level、有 hit）→ `is_vskill=true` → anim_id="0" → 挂 VSkillUseEffect。
  - 5转（有 common、无 level）→ 不变。
  - 老技能（有 level 树）→ `no_level_tree=false` → 不变。
  - 挂载点 :114 仍要求 `!has_classic_effect`（有 effect 树完全走原逻辑）→ 二次零回归守卫。
- anim_id 正确性：`Data/SkillData.cpp:669` `get_animation("0")` → `skill_root["hit"]["0"]` → 返回上述 8 帧，验证通过。
- 方案②（给 1341500 补 common 公式树）未选：需 orange-wz 改 live img（§3.1 换钥门禁）+ 引入 282 权威数值（live 缺 common），侵入远大于方案①。

### 编译结果（通过）
- 隔离构建：MSBuild `/t:Rebuild` Release/x64/v142，独立 `OutDir=build-vskill-hexa-h2-20261204`、`IntDir=build-vskill-hexa-h2-20261204-obj`、`log=build_vskill_hexa_h2_20261204.log`。
- 产物：`build-vskill-hexa-h2-20261204/MapleStory.exe`（6,352,896 B，mtime 12:20）；`Skill.obj` mtime 12:15（本次改动的编译单元）。
- 日志：exit code 0，全量编译+链接成功；error 扫描 0 条；仅有既有 C4100/C4244/C4505/LNK4098 等历史 warning，**无 Skill.cpp 新警告**。

## 任务B：6转H2双技能补齐 — 阻塞（ID 体系分歧，需 lead 拍板）

### 已探明事实（证据驱动，不臆造）
1. **本端脚本**：`BeiDou-Server_s9/gms-server/scripts-zh-CN/BeiDouSpecial/快速转职.js:366-372`，14 职业仅 7 位 H1（1141500/1241500/1341500/2141500/2241500/2341500/3141500/3241500/3341500/4141500/4241500/4361500/5141500/5241500）；:386-404 `grantSixthJobSkills` 满级 30 赋予。
2. **live 客户端 H2 资源全缺**：orange-wz 批量 probe 18 个相关 img（114/124/132/134/214/224/232/314/324/334/412/422/434/436/512/522/524/534），`skill/` 下只有 xxx1500（H1），**无任何 xxx1503**。例：134.img 仅 1341500。
3. **服务端 H2 XML 无有效数据**：`BeiDou-Server_s9/gms-server/wz/Skill.wz/` 的 6转 img.xml：114/134 无 1503；其余 11 个职业（124/214/224/234/314/334/414/424/436/514/524）虽有 1503 节点，但均为空壳（`common/maxLevel=30` 或空 `<imgdir>`，如 `314.img.xml:367-370`），无 damage/attackCount/action 等伤害数据，与 HEXA-XML-S9-FILL-EVIDENCE.md:90 记载的历史错映射脏数据一致。1500 补全见该文件 :21/33/85。
4. **ID 体系分歧（关键）**：
   - 任务描述「H2 = H1+3，如 1141500→1141503」，源自 282 `SixthJobSkillConstants.java:145-164`；**该文件全盘不存在**（find/grep 无结果），无法核对源码。
   - 282 权威 `hexa-connect-skills.tsv:55-69`（每职业第二个 hexa skill）给出的是**不规则 ID**：1141502 / 1241504 / 1341502 / 2141504 / 2241505 / 2341507 / 3141503 / 3241502 / 3341505 / 4141503 / 4241503 / 4361504 / 5141507 / 5241503 / 5341502。与 H1+3 不符。
   - 282 权威 skill XML（`evidence/tms282/skill/114.img.xml` 等）**无 7 位 1503 节点**；+3 只存在于 8 位 ID 体系（`11141500→11141503`，见 1114.img.xml:883/1330），而 8 位是不同职业段、与脚本 7 位体系不同空间。
   - 结论：本端 7 位 ID 体系下，「H2=H1+3」在 282 权威源无对应节点，直接按 +3 改脚本 → 客户端无图标+服务端无伤害数据 = 空技能，违反「资源同步意识 / 禁止想象开发」门禁。

### 需 lead 拍板
- H2 到底采用哪套 ID：① 8 位 ascend 体系（11141503 等，282 有 XML+资源，但需跨 ID 段改造脚本/技能栏）；② 7 位 H1+3（1141503 等，282 权威源无节点，需确认另一个权威源）；③ TSV 第二组不规则 ID（1141502 等，282 权威源有 connectSkill）。
- 资源补齐路径：若确定 H2 ID，需确认是否允许从 282 跨 key 导入 icon/hit（`§3.1 batch_convert_key`）并补服务端 XML——当前 live/服务端均缺，不可只改脚本。

## 未做到项
- 任务B 双技能补齐：因 ID 体系分歧 + 两端资源全缺，未改脚本（补了会显示空图标/空技能），待 lead 决策。
- 真机施放点测：未验（按用户偏好如实声明）。

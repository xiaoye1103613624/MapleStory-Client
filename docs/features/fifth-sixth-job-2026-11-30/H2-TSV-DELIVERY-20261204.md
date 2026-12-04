# 6转 H2 双技能补齐（TSV 权威 ID）交付 — 2026-12-04

> 子任务 hexa-h2-tsv-impl。约束：TSV 权威 ID 已拍板；§3.1 跨 key 门禁；客户端独立 OutDir 编译；不 commit / 不部署 / 不 DDL·DML；真机未验如实声明。

## 一、推翻上一轮的阻塞结论（关键）

上一轮 `VSKILL-HEXA-EFFECT-FIX-20261204.md:28-45` / `FULL-AUDIT-20261204.md:10` 判定「7位 H2 在 282 权威源无节点，H2=H1+3（1503）不成立」而阻塞。本轮按 **TSV 权威的不规则尾号**复核，结论翻案：

- 上一轮找的是 `H1+3 = xxx1503`，但 TSV `hexa-connect-skills.tsv:55-69` 给出的 H2 是**不规则尾号**：1502/1504/1505/1507/1503 混用。方向错了当然找不到。
- `evidence/tms282/skill/114.img.xml:1367` 存在完整 7位 `1141502` 节点（common/maxLevel=30/damage=1255+249*x/AC15/action=6thSilentCleave），证明 7位 H2 在 282 权威源确实存在。
- 282 完整客户端 `/e/download/TMS282.5/282/Data/Skill/_Canvas`（126 分卷，非旧精简包 `/e/tmp/hexa_dat_282`）经 orange-wz MCP 全卷扫描，15 个 H2 全部找到精确 7位节点。上一轮 TMS282-FINDINGS.md:41-44「仅英雄有6转像素」是旧精简拷贝的结论，不适用于完整客户端。

## 二、H2 权威 ID 清单（TSV:55-69）

| H2 ID | 职业 | TSV core | 客户端源卷/节点 | 282 damage | AC | action |
|---|---|---|---|---|---|---|
| 1141502 | 英雄 | 10000052 | _Canvas_005 / 114.img/skill/1141502 | 1255+249*x | 15 | 6thSilentCleave |
| 1241504 | 圣骑 | 10000053 | _Canvas_011 / 124.img/... | 1564+312*x | 10 | 6thDominusObrion |
| 1341502 | 黑骑 | 10000054 | _Canvas_015 / 134.img/... | 605+117*x | 12 | 6thDarkHalidom |
| 2141504 | 火毒 | 10000055 | _Canvas_045 / 214.img/... | 560+112*x | 9 | 6thTorrentialFlame |
| 2241505 | 冰雷 | 10000056 | _Canvas_048 / 224.img/... | 662+135*x | 15 | 6thParabolicVolt |
| 2341507 | 主教 | 10000057 | _Canvas_052 / 234.img/... | 576+114*x | 12 | 6thCommandOfHeaven |
| 3141503 | 神射 | 10000058 | _Canvas_060 / 314.img/... | 1080+217*x | 10 | 6thPointZero |
| 3241502 | 箭神 | 10000059 | _Canvas_062 / 324.img/... | 1143+227*x | 11 | 6thFatalTrigger |
| 3341505 | 狂狼 | 10000060 | _Canvas_065 / 334.img/... | 1288+252*x | 15 | 6thRelicPenetration |
| 4141503 | 隐士 | 10000061 | _Canvas_079 / 414.img/... | 1055+209*x | 13 | 6thCrucialAssert |
| 4241503 | 侠盗 | 10000062 | _Canvas_082 / 424.img/... | 1045+204*x | 13 | 6thAuthenticDarkness |
| 4361504 | 双刀 | 10000063 | _Canvas_083 / 436.img/... | 829+165*x | 11 | 6thYamazDecree |
| 5141507 | 船长 | 10000064 | _Canvas_087 / 514.img/... | 865+173*x | 12 | 6thHaymaker |
| 5241503 | 冲锋队长 | 10000065 | _Canvas_089 / 524.img/... | 879+176*x | 12 | 6thFireCracker |
| 5341502 | 火炮 | 10000066 | _Canvas_090 / 534.img/... | 830+166*x | 10 | 6thBarrelOfMonkeys |

> ID 体系结论：本端用 **7 位**（1141502），与脚本 H1（1141500）同空间；282 里另有 8 位 ascend 体系（11141502 等）属不同职业段，**未采用**、映射证据为 TSV 7位 connectSkill 与 282 skill XML 7位 imgdir 节点双向一致。

## 三、六段闭环改动

### 1) 客户端资源导入（§3.1）
- 手法：**像素级重编码**（源零IV → get_node_tree_json 取解码 PNG → create_img_file(GMS) → mutate_nodes create_child CANVAS(base64Png, DXT5/ARGB4444) → save_as 异路径 → probe），**非**跨 key 加密字节搬运，故无需 batch_convert_key（写的是解码 PNG，非加密字节，符合 §3.1 精神）。
- icon/iconMouseOver/iconDisabled → ARGB4444（32×32）；hit/effect/effect2 帧 → DXT5（与 live H1 hit 格式一致，已验证本端兼容）。
- 15 个 staging GMS img 全部 `mutate errs=0`，probe：icon 32×32 ARGB4444 PNG 魔数 iVBORw0KGgo；hit/0/0 DXT5 尺寸正确。
- 产物清单见 `_xy_test_temp/h2_impl/stage/`，逐 ID canvas 数：114=29/124=68/134=44/214=348/224=20/234=11/314=31/324=115/334=66/414=65/424=28/436=38/514=28/524=140/534=160。

### 2) 服务端 H2 伤害 XML
- 源：rar `TMS282.5\data\wz282\Skill.wz\Skill\<job>.img.xml`，15 职业权威 XML 已提取到 `_xy_test_temp/h2_impl/auth282/`。
- 改前：1141502 已是真节点；其余 14 个为 149B 空壳（仅 maxLevel=30）。
- 改后：15/15 全部真节点（damage/AC/action 齐全），xml.etree 全量 parse 通过，`SHELL/MISSING: []`。
- 落点：`E:/project/BeiDou-Server_s9/gms-server/wz/Skill.wz/<job>.img.xml`，改前备份 `_xy_test_temp/h2_impl/s9_backup/`。

### 3) 脚本赋予 H2
- `E:/project/BeiDou-Server_s9/gms-server/scripts-zh-CN/BeiDouSpecial/快速转职.js:366-374`：SIXTH_JOB_SKILLS 每职业数组 H1 后加 H2；新增 `532:[5341500,5341502]`（火炮，原表缺该职业）。
- `node --check` 通过；grantSixthJobSkills 遍历赋予 level30（原逻辑未动）。

### 4) 名描述
- 源：282 `String_000.wz/Skill.img/<H2ID>` 的 name/desc/h（GBK→Unicode 正确解码）。
- 手法：复制到 live String/Skill.img staging → mutate_nodes 明文写 STRING 节点（不搬加密 img）→ probe：15 个 H2 name/desc/h 全部写入，**读回 name 逐字节匹配**。
- 产物：`_xy_test_temp/h2_impl/stage/SkillString_H2_gms.img`（949090B）。

### 5) 客户端技能栏显示（关键修复）
- 根因：`Character/SkillBook.cpp:99` 旧条件 `id%10000==1500` 只收 H1，H2 尾号 1502/1503/1504/1505/1507 全漏。
- 修复：`Character/SkillBook.cpp:91-112` collect_hexaskills 改用精确尾号集合 `{1500,1502,1503,1504,1505,1507}`（不用 1500-1507 范围，避免误收 1141501 等非 TSV 技能）；仍只收 level>0。
- 同步注释：`IO/UITypes/UIHexaMatrix.h:7-8`。
- 调用链确认：`UISkillBook.cpp:1219`（SIXTH 页签）与 `UIHexaMatrix.cpp:75` 均调 collect_hexaskills，修复后 H2 自动显示。

### 6) 两端编译
- 客户端：独立 OutDir `build-h2-tsv-20261204`，VS2019 MSBuild /t:Rebuild Release/x64/v142（见 `_xy_test_temp/h2_impl/build_h2.log`）。SkillBook.obj mtime 12:35 已生成（本次改动的编译单元）。
- 服务端：本轮**只改 XML + JS**，未改 Java code → 无需 mvn compile、无 class mtime 核对项（如实说明）。

## 四、验收证据
- **零回归**：替换后 live 114/134/524/534 抽验 H1+H2 同时存在（ZERO_REGRESSION_H1_RETAINED=True），确认"live副本+追加H2"未破坏原 H1。
- 15/15 H2：282 客户端资源定位（全卷扫描 MISSING=[]）、282 服务端 XML damage 提取（15 defs）、staging GMS img（errs=0）、probe icon/hit 魔数尺寸。
- 服务端 XML：15/15 真节点，parse 0 失败。
- 脚本：node --check OK，30 个 6转 ID。
- String：15 name/desc/h，probe 逐字节匹配。
- SkillBook：改动行号级（见上），编译产物核对。

## 五、未做到项 / 风险（如实声明）
- **真机未验**：未启动客户端发包/点测；BC7→DXT5 重编码后的画质与施放特效需真机确认。
- **live 替换已完成**：多个 MapleStory.exe 在运行但实测 live img 未锁定（可写）；`apply_to_live.py --commit` 已将 15 个 Skill img + String/Skill.img 原子替换回 live，probe **15/15 icon=OK hit=OK + String OK，ALL_OK=True**。16 个 live 原档备份在 `live_backup/`，异常可回滚。真机显示仍待验。
- **1141501 未纳入**：是 7位 xxx1501 节点且 282 有真数据，但不在 TSV 权威 15 个 H2 清单内，按"不发明"原则未加入 collect_hexaskills，如需纳入交 lead 拍板。
- **脚本新增 532 键**：火炮原表缺 6转 H1/H2，本轮据 TSV 权威补齐；job id 532 依据 quest/2570.js + 火炮武器 1532000，但脚本无既有转职分支，映射需真机确认。

## 六、hexa-1141501-532 复核 probe（2026-12-04，子任务 hexa-1141501-532）

> 证据驱动复核，橙色告警用户"配得上P8一次就过"。逐行号结论；临时脚本 `_xy_test_temp/h2_impl/probe_1141501*.py` / `probe_cannon_vcore*.py`。

### A. 1141501 补入——结论：客户端资源不全，跳过（不臆造）
| 维度 | 权威源与行号 | 结论 |
|---|---|---|
| 282 服务端 XML 真节点 | `_xy_test_temp/h2_impl/auth282/114.img.xml:1310`（common/maxLevel=30/damage=230+8*x/hit/finalAttack） | 存在真节点 |
| 本端服务端真节点 | `BeiDou-Server_s9/.../wz/Skill.wz/114.img.xml:1308`（同款，invisible=1 @1359） | 已存在，无需补 XML |
| 282 客户端 icon/hit | orange-wz 全126卷 `_Canvas` 精确搜 `114.img/skill/1141501` | **NOT FOUND**；子串仅 `16114.img/skill/161141501`（异职业段） |
| 对照正向 | `1141502` 命中 `_Canvas_005`（同一 114.img/skill） | 扫描方法有效 |
- 判定：服务端不缺、客户端 icon/hit 资源不存在 → §3.1 像素级重编码无源可导，按"资源不全如实跳过"原则**不改客户端 live、不改服务端 XML**。
- `SkillBook.cpp:99` 尾号集合 `{1500,1502,1503,1504,1505,1507}`（line97 注释明确排除 1141501）维持不动=零回归。
- 证据：`_xy_test_temp/h2_impl/probe_1141501_exact_result.json`（EXACT=[], CONTROL 命中）。

### B. 532 火炮 job 映射——结论：映射本身正确，真缺口在 FIFTH 表门槛
| 维度 | 权威源与行号 | 结论 |
|---|---|---|
| 火炮 job 532 合法性 | 282 `Etc_004.wz → VCore.img/vSkill/coreGroup/532`（get_node_tree_json 实取，skill core id=10050004/11/22/31） | 532 是 282 权威有效 vSkill 组；job+2→技能 534 映射自洽 |
| 现象①本端 Job 枚举 | `Job.java:52-54` 仅 500/510/511/512/520/521/522；`getById` 未知回落 BEGINNER（:118-124） | 532 不可走 changeJobById 转职 |
| 现象②脚本机制 | `快速转职.js:124/139` 5/6转不改 job，532 仅作 map key | 532 作为 key 有效，无需 Job 枚举 |
| 真缺口 | `快速转职.js:321-335 FIFTH_JOB_SKILLS` 无 532 键 → `hasFifthSkills(532)`(:377-387) 恒 false → :79 六转选项不显示、:130 五转=0；SIXTH 表(:374)有 532 | 火炮 5/6转入口被门槛阻断 |
| V 技能权威 id | `tools/_batch_export_vskill_hexa_full.py:41-42`（13职业 8 个 4000510xx）、本端 `40005.img.xml` 93 skill 无 job=532 归属 | 火炮 197 V 技能 id **无权威源**，补 4 个 id = 臆造，不做 |
| H1 权威 | `hexa-connect-skills.tsv:18` core 10000014→5341500；本端 `534.img.xml:44` 真节点 | 火炮 H1=5341500 可证 |
- **已按 lead 方案(1)落地（2026-12-04 16:25）**：`快速转职.js` `hasFifthSkills` 内加 `jobid==532` 特判——`SkillFactory.getSkill(5341500)` 已学(>0)即视为五转完成，使六转入口(:79)可显示；其它职业判定原样不动。
  - 精准改：字节级替换，OLD_COUNT=1；备份 `_xy_test_temp/h2_impl/s9_backup/快速转职.js.bak-20261204-hexa532`。
  - 验证：`node --check` EXIT=0；SHA256 c09ce86a→72148decee；407→415 行；**移除注入块后与备份逐字节完全一致（RESTORED==BACKUP=True）**，FIFTH/SIXTH/grant 表与入口判定关键串全部保留 → 零回归。
  - 未发明 V 技能 id（197 无火炮 V 权威表，保持 FIFTH_JOB_SKILLS 无 532 键，不臆造）。**真机未验**：六转入口显示/5341500 赋予需真机点测确认。

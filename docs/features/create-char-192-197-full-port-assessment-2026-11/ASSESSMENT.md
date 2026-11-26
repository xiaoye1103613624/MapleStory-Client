# 192/197 高版本「创建角色页面 + 全链路职业/技能/资源」移植评估（阶段 0/0.5 · 只读）

> 时间：2026-11-25 · 状态：**评估完成，未改任何业务代码，未做真机点测**。
> 证据口径：① 源码行号来自当前工作树（`E:\project\MapleStory-Client`，分支 `feature/dev_0.0.1`）与 s9 服务端（`E:\project\BeiDou-Server_s9`）、197 服务端（`E:\download\冒险岛TMS280\197\...\server197`）；② 资源节点经 **orange-wz MCP** 只读解析（192 客户端 `E:\MXD\【2023.8.8江浩生日福利】怀旧岛192整合版\怀旧岛192客户端\冒险岛online192`，零 IV `AAAAAA==` + 128B key，逐会话 `unload_all`）；③ 历史结论标注来源文档与日期，历史"已闭环"≠真机已验。
> 限制：Hindsight 页面服务本会话 401（无 apiToken）不可用；192 主程序 IDA 强加壳（`job-expansion-192-align/README.md:23-39`：`total_functions=3`），本次未做脱壳/内存 dump，行为层证据以 WZ/XML + 既有 s9/Angel 校准为准。

---

## 0. 一句话结论

**"只把 192/197 创角页搬过来"在技术上可行，但它绝不是换一套 UI 图片：创角页是整条职业体系的入口，只要新增职业，就必须同时打通 服务端建角/转职/技能/数值 + 客户端 UI/协议/技能槽/职业名 + WZ 资源/跨端转钥 + 数据库，工作量是「数周～数月、需分波次」级别；如果只搬 UI 不搬链路，玩家会选到无法创建或创建后无技能/无法转职的职业。** 当前所谓"只支持四转"是三处独立上限叠加：客户端 `Job::Level` 枚举止于 FOURTH、技能书只有 5 页签、服务端 s9 `Job` 枚举与技能资源只到四转；五转/六转另需 V 矩阵与 VSkill 效果引擎（后者是明确的阻塞项）。

---

## 1. 现状基线与证据

### 1.1 当前创角链路（客户端，源码行号）

- 入口：`UICharSelect.cpp:1299` 打开 `UIRaceSelect`；`UIStateLogin.cpp:303-316` 把 RACESELECT/CLASSCREATION 列为 step 窗口。
- 双路径：`UIRaceSelect.cpp:67-78` 由 `LoginUiAssets::use_classic_race_select()` 决定 classic / modern；`LoginUiAssets.cpp:58-69` 见 `RaceSelect` 节点即强制 classic。当前实际走 **classic 五卡**。
- 五卡固定映射：`UIRaceSelect.cpp:60-65` `classic_classes[0..4] = {CYGNUSKNIGHTS, EXPLORERS, ARAN, EVAN, DUALBLADE}`（`UIRaceSelect.h:86-120` 的 `Classes` 枚举虽已列到 192 的 JETT/HAYATO/KANNA/CHASE/ADELE/KAIN/YETI/LARA 等，但**仅作资源索引**，`enter_creation()` `UIRaceSelect.cpp:765-782` 只分派五个派生类）。
- 卡资源：`UIRaceSelect.cpp:119-127` `RaceSelect/{knight,normal,aran,evan|Evan,dual|dualBlade}` + `Bt*/normal/0`、`mouseOver/0`、`OnAnimation`、`text/0`；龙神/双刀走 WZ 专属节点，缺则 LocalPng（`UIRaceSelect.cpp:138-216`，`UI/Creation/RaceSelect/{evan,dual}_*.png` 8 张已落盘）。
- 职业字符串→发包 job：`UICommonCreation.h:137-144` `class_map = {"000"→adventurer,"1000"→cygnusKnight,"2000"→aran,"2001"→evan,"0004"→dualBlade}`；权威发包映射 `UICommonCreation.cpp:1282-1291`（adventurer=1 / aran=2 / cygnus=0 / evan=3 / dualBlade=4），`job>=0` 才发包。
- 发包：`Net/Packets/CharCreationPackets.h:45-62` `CreateCharPacket`（opcode `CREATE_CHAR=22`，`Net/OutPacket.h:53-54`），字段 `name / job / face / hair / hair_color / skin / top / bottom / shoes / weapon / female`（10×int32+1×byte）；外观参数计算 `UICommonCreation.cpp:1247-1280`，验证 `UICommonCreation.cpp:1419-1428`（UTF-8 码点 2–12）。
- 外观页：`UICommonCreation.cpp:105-115` job 0-4 告知 LoginBackground 相机；modern 路径 `UICommonCreation.cpp:171-175` 龙神/双刀回落冒险家 `CustomizeChar` 板。卡面中文标签硬编码 `UIRaceSelect.cpp:290-292`（未走 locale）；`locale/en-US.ini:1047-1132`、`zh-CN.ini:1047-1130` 的 `job.*` 只到四转+Evan 10 转。
- 历史状态：`docs/features/create-char-192-ui-fusion-2026-11/README.md:3-4,15-16,33-36,59-61` —— 192 仅抽了 evan/dual 两张卡（`button/4|8`），转钥合入 `Login.img.new` 因进程锁**未应用 live**，五卡真机点验**未做**；`create-char-classic-dual-path/README.md:358-360` 明确"未点确定发包建角"。

### 1.2 192/197 目标形态（资源与服务端证据）

- **orange-wz 实测（本轮）**：192 `Login.img/RaceSelect_new` 顶层 30 个节点（`order/bgm/newList/hotList/new/hot/confirm/deny.../button/buttonDisabled/ToolTip/...`）；`order` 有 **0–36 + 178/183/186/190/192** 共 42 个分组、`button` 有 **0–26 + 1000/1001/1002/1003 + pos/intervalX** 等 30+ 槽位（192 创角可选职业 ≈ 30 个）。`Login.img/NewChar` 有 `avatarSel/0..` 多槽。对照当前 classic 五卡——这是**整套 UI 范式差异**（书架+列表 vs 五卡），不是加几张图能解决。
- **197 服务端职业分类**：`src/handling/login/JobType.java:5-35` 枚举 **31 种建角职业**（反抗者/冒险家/骑士团/战神/龙神/双弩/恶魔猎手/幻影/暗影双刀/米哈尔/夜光/狂龙/萝莉/火炮/尖兵/神之子/隐月/品克缤/超能力者/魔链影士/圣晶使徒/影魂异人/古迹猎人/虎影/御剑骑士/炼狱黑客/白雪人/元素师/墨玄/剑豪/阴阳师/林之灵），`type` 即 CREATE_CHAR job 字段；`CreateCharHandler.java:47,143-155` 按 `JobType` 分派。
- **192 主程序**：IDA 强加壳，`job-expansion-192-align/README.md:23-39` 记录 `total_functions=3`，静态还原不可行；以 192 WZ/XML（Skill_*.wz、String、`40000.img.xml`）+ 197 源码 + 本端 s9/Angel 校准为行为权威。

### 1.3 "只支持四转"的三重含义（用户点名的约束）

| 层 | 证据 | 含义 |
|---|---|---|
| 客户端职业模型 | `Character/Job.h:31-38` `enum Level {BEGINNER,FIRST,SECOND,THIRD,FOURTH}`；`Job.h:40-53` `get_next_level` 默认返回 FOURTH；`Job.cpp:78` `is_sub_job` 只循环到 FOURTH；`Job.cpp:123-145` `get_subjob` 无 FIFTH/SIXTH；`Job.cpp:175-354` `get_name` 无 5/6 转 ID | 代码层无法表达五转/六转职业等级 |
| 客户端技能 UI | `UISkillBook.h:156-160` 仅 `BT_TAB0..BT_TAB4` 5 页签；`UISkillBook.cpp:961` 循环 `<= FOURTH`；`UISkillBook.cpp:1282-1297` `joblevel_by_tab` 只映射 t=1..4 | 即使服务端下发五转技能，玩家也看不到/点不到 |
| 服务端与资源 | s9 `Job.java:28-71` 枚举止于 EVAN10(2218) / BLADE_MASTER(434) / 骑士团四转(1112..1512)，无 5th；`Job.java:86` `maxId=22`；技能资源缺口见 `job-expansion-192-align/README.md:44-52`（骑士团四转空壳、双刀 430-434 与龙神 2001/22xx 原缺、V `400001xxx` 缺）；s9 `Character.java:5011`  documented gate `isCygnus()?120:200`（`job-families/README.md:70-73`） | 职业上限与金币/等级门槛写死在服务端配置与数据 |

注：`Character/ExpTable.h:26` `LEVELCAP=256` 是等级上限，**与四转上限是不同轴**；197 侧 `ServerConstants.java:37` `JOB_ORDER=195`、`MapleCharacter.java:17143` `check5thJobQuest()` 说明 197 支持五转流程，但本端没有对应客户端逻辑。

---

## 2. 链路模块地图（新增职业必须逐条打通）

| # | 模块 | 客户端位置 / 服务端位置 | 新增职业时要做什么 | 已有基础 / 缺口 |
|---|---|---|---|---|
| M1 | 创角选择 UI | `IO/UITypes/UIRaceSelect.cpp:60-65,119-127,765-782`；192 `RaceSelect_new` | 加卡位、order、按钮态、禁用表、`enter_creation()` 分派、新派生 Creation 类 | classic 五卡已通；modern 书页只认 5 项（`UIRaceSelect.cpp:372-379` 白名单） |
| M2 | 创角外观页 | `UICommonCreation.cpp:133-300`、5 个 `UI*Creation.h`；192 `CustomizeChar/<jobId>`、`NewChar/NewCharKnight/...` | 新职业外观模板（发型/脸/肤色/上下衣/鞋/武器池）、相机 step4 模板 | 龙神/双刀目前回落冒险家板（`UICommonCreation.cpp:171-175`），非原生 |
| M3 | 发包协议 | `CharCreationPackets.h:45-62`、`OutPacket.h:53-54` | job 编码扩展（197 `JobType.type` 32+ 种）、hairColor 兼容 | 字段结构目前固定 11 字段，高版本可能加字段 → 必须 REA/抓包校准，禁止猜 |
| M4 | 服务端建角 | s9 `CreateCharHandler.java:60-127`（switch 仅 0-4，default 拒绝）、`creator/novice/*Creator.java`、`MakeCharInfoValidator`、`ItemConstants.java:259-345` 默认外观白名单、`GameConfig` 开关、DB 迁移 | 新增 case + Creator 类 + 默认外观白名单 + 配置 + i18n + 迁移 | Evan/DualBlade 的完整先例（git `a4a6319c4c`）可直接复用为模板 |
| M5 | 职业模型 / 转职链 | `Character/Job.h/.cpp`（四转上限）、s9 `Job.java`/`Character.changeJob`、`dualblade-adv-chain.md:9-15`、`evan-adv-chain.md:11-22` | 新职业 ID + 转职 NPC/等级/任务；五转还要 `Job::Level` 扩 FIFTH/SIXTH | 现链止于 434/2218/1112-1512；197 五转流程可参考 |
| M6 | 技能数据/资源 | `Data/JobData.cpp:28-47`（按 `Skill.nx` 动态读）、`Character/SkillId.h:24-196`、`job-expansion-192-align/evidence/wz-192-skill-inventory.json` | 导入 192 对应 `Skill_*.wz`/XML（骑士团四转 1112..1512、双刀 430-434、龙神 2001/22xx、V 400001xxx），`batch_convert_key` 转 GMS key 重建 Skill.nx，String 文案同步 | 波次1/2 已落地的仅是这些缺口的一部分（`wave1-*/wave2-*` 证据），完整度仍受 `wz-vs-xml-completeness.md` 约束 |
| M7 | 技能 UI | `UISkillBook.h:156-160`、`.cpp:955-966,1282-1297` | 五转/六转加页签、新技能图标、快捷键 | 固定 5 页签；V 矩阵用独立 `UIVMatrix`（`IO/UITypes/UIVMatrix.cpp:48-95`） |
| M8 | 战斗/效果引擎 | `Character/Player.cpp`、`Gameplay/Combat/Skill.cpp`；s9 `StatEffect.java`(2010 行)、197 `VSkill.java`(3726 行/448 case) | 5/6 转技能效果与 indie buffstat/ForceAtom 等；**VSkill 移植目前阻塞**（`server197-full-port README.md:126-130`：11 个方法签名引用 s9 不存在类型，无 hook 点） | 这是全链路**最大技术阻塞**，非"拷一个文件" |
| M9 | 资源跨端转钥 | AGENTS.md §3.1 强制流水线 | 192 零 IV `AAAAAA==` → GMS IV `TSPHKw==`，`orange-wz` load→copy_paste→`batch_convert_key(verify:true)`→另存→本端 `--resource-probe`/短启 | 历史 StatusBar3 教训：不转 key 的包 orange-wz 能读但客户端 `0xC0000374` 堆损坏；转 key + probe 不可省 |
| M10 | 多语言 / 图标 / String | `locale/*.ini`、`String.wz`、`Etc/MakeCharInfo.img` | 新职业名、创角提示、String/Quest/任务文案、职业图标 | `job.*` 现只到四转；`analyze_resource_links` 同步 String/Character |
| M11 | 存档 / DB | s9 DB 迁移（如 `V1.11.8`）、`Character` 表 job 字段 | 新职业可存档/读档；等级/技能/转职状态回写 | Evan/DualBlade 迁移先例（WHERE NOT EXISTS 防重） |
| M12 | 验收 | 真机发包/点测 | 创角→进游戏→转职→技能释放→存档重登全链回归 | 全部历史文档标记的真机空白；本评估也未做 |

---

## 3. 可行性分级（推荐口径）

| 方案 | 范围 | 可行性 | 主要理由 |
|---|---|---|---|
| **A. 保留 classic 骨架，继续"按职业逐个抽卡 + 补链"**（Evan/DualBlade 模式） | 每次 1–2 个新职业：卡图+Creator+转职链+技能资源+locale | **中—高**（已在 3/4 上验证过流程） | 不动服务端协议结构；192/197 资源可通过转钥入库；先例完整。但每职业都是 M1–M11 全套，非纯 UI |
| **B. 整套移植 197 `JobType` 31 职业 + 192 `RaceSelect_new` 书架 UI** | 新 UI 范式 + 31 职业全链 | **低（数月级）** | 创角包字段语义差异（197 type 与 s9 job 0-4 不同）需抓包校准；31 套外观/转职/技能/效果；M8 VSkill 阻塞；历史文档两次否决整包 `RaceSelect_new` |
| **C. 只做 5/6 转（不增创角职业）** | 扩 `Job::Level` + 技能书页签 + V 矩阵 + VSkill | **中，但 M8 是硬阻塞** | V 矩阵 C1 客户端代码已存在（`UIVMatrix`/VCore*），但效果引擎需重构；建议单独立项 |

**推荐**：按 A 分波次推进；每波只上 1–2 个职业并**先真机闭环再上下一波**。B 仅在用户明确要"全部职业"且接受数月工期时启动，并须先解决 M3 协议校准与 M8 效果引擎。5/6 转（C）与创角页移植解耦，单独立项。

---

## 4. 实施步骤（按 A 方案，单职业模板；可直接套到任一目标职业）

**阶段 0 — 取证（每职业必做）**
1. 用 orange-wz 查 192 `Login.img/RaceSelect_new/button/<n>` 与 `CustomizeChar/<jobId>`：卡图槽位、origin、帧、外观模板节点（本轮已确认 `button` 0-26/1000-1003、`order` 42 组）。
2. 197 源码确认该职业的 `JobType.type`、起始 jobId/地图/等级、转职链；192 `Skill_*.wz`/XML 确认技能 ID 段与 String 文案。
3. REA/IDA：192 exe 强壳 → 若需行为级细节（发包字段/UI 状态机）必须脱壳/dump 后再问，否则以 WZ + 197 源码 + s9 校准为准。**禁止凭记忆编字段**。

**阶段 1 — 服务端先行（建角必须成功）**
4. s9 `CreateCharHandler` 加 case、`creator/novice/<Job>Creator.java`、`MakeCharInfoValidator`、`ItemConstants` 默认外观白名单、`GameConfig` 开关、i18n `job.*`、DB 迁移（照 `a4a6319c4c` 模板）。
5. `Job.java` 加枚举、转职链（NPC/等级/技能）、`JobCommand`/技能工厂容忍高版本字段（`common/maxLevel` NPE 修复先例：`skillfactory-level-npe-fix.md`）。
6. 服务端 `mvn package` + 单测；数据库按 skill 门禁 17 先确认通道，DDL/DML 需用户明确同意。

**阶段 2 — 资源入库**
7. 192 源 `.img` 经 orange-wz：`load_files(K192, exclusive:false)` → `copy_paste_nodes` → `save_as` staging → **`batch_convert_key(K192→GMS, verify:true)`** → 最终 `save_as` → `unload_all`；**禁止**裸拷或只 `change_key`（AGENTS.md §3.1 / StatusBar3 教训）。
8. 关端后原子替换进 live `Data`，`--resource-probe` 确认 UI 根出现新 img 且无 `0xC0000374`；重建 `.nxcache`（历史 UI.nx 移走教训）。

**阶段 3 — 客户端**
9. `UIRaceSelect.h/.cpp`：classic 卡数组扩容或 modern 白名单放行；新增 `UI<Job>Creation.h`（外观池/相机模板）。
10. `UICommonCreation.cpp`：job 映射（发包与相机）扩新值；`CharCreationPackets.h` 字段若需变更——**必须先抓包/REA 校准**，不得猜。
11. 技能：`Job.cpp` 新 ID 分支、`SkillId.h` 新枚举、`JobData` 资源落地、`UISkillBook` 如需新页签；五转另加 V 矩阵接线（已有 `UIVMatrix` 基础）。
12. `locale/*.ini` 职业名/提示；`analyze_resource_links` 同步 String/Character。
13. MSBuild 全量构建 EXIT=0，部署前实时核对 live exe SHA（登录器回滚先例）。

**阶段 4 — 验收（不可跳过）**
14. 用户关端 → 应用新 resource → 本端启动 → 创角页逐卡点选 → 发包建角（校验 DB 新角色、job 正确）→ 进游戏 → 转职 → 技能释放/冷却/图标 → 存档重登。
15. 逐条记录真机结果；未跑项在 README 如实标 ⏳，禁止用源码/构建证据替代。

**回滚**：每波独立 commit + 独立产物目录；资源保留 `Login.live.bak-before-*` 与 `*.img.new` 旁路；DB 迁移带 WHERE NOT EXISTS 与回滚 SQL。

---

## 5. 待用户拍板（阶段 1 决策点）

1. **目标职业范围**：只补当前五职业残缺（卡图 live 应用 + 真机点验）？还是新增 197 `JobType` 中的哪些职业（请指定名单，1–2 个/波）？
2. **创角 UI 形态**：沿用 classic 五卡逐格扩展（推荐，低成本），还是启用 192 `RaceSelect_new` 书架范式（高成本，需重做 UI/交互）？
3. **5/6 转是否同批**：若要做，需先决定是否为 VSkill 效果引擎单独立项（M8 阻塞）；不同批则本次只评估、不动四转上限。
4. **数据库通道**：若实施阶段需写库（新职业/迁移），按 skill 门禁 17 先选 dbx / 自备 MCP / 暂不碰库；未授权仅 SELECT。
5. **真机验收人**：复杂功能由用户回归（记忆中的协作方式），本会话只交付构建+测试文档；请确认沿用此方式。

---

## 6. 证据索引（本轮新增）

- `evidence/orange-wz-192-createchar-2026-11-25.md` —— orange-wz 只读解析 192 `RaceSelect_new`/`NewChar` 节点与 key 规格。
- 既有关键文档：`docs/features/create-char-192-ui-fusion-2026-11/README.md`、`create-char-classic-dual-path/README.md` 与 `CHARFIX-REPORT.md`、`job-expansion-192-align/README.md`+notes/evidence、`server197-full-port-2026-11/README.md`、`skill-completeness-initiatives-2026-11-25/README.md`、`high-version-stats-feasibility/README.md`。

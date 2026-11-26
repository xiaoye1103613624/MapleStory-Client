# PLAN — 创角页新旧开关 + 五职业全链路闭环 + 五/六转同批（2026-11-26）

> 状态：**待用户确认计划，确认前不写业务实现**。评估依据见同目录 [ASSESSMENT.md](ASSESSMENT.md) + [缺陷清单](notes/create-page-defects.md)。
> 证据口径：全部为源码/配置/文档/live 落盘证据；**本轮未做真机点测**，历史"已闭环"仅源码层。

## 0. 已确认决策（用户 2026-11-26 拍板）

| 决策点 | 用户答复 | 落地口径 |
|---|---|---|
| 方案 | A：先补当前五职业 | 不新增 197 的 31 职业；把骑士团/冒险家/战神/龙神/双刀这条链**闭环**（"补"=闭环，非新建） |
| UI 形态 | classic 五卡扩展 | 不整包 `RaceSelect_new` 书架；在 `classic_classes[0..4]` 上加配置开关 |
| 5/6 转 | 同批 | 与创角闭环同批推进；VSkill 效果引擎阻塞在本批内给出处理结论（见 W3） |
| 增量功能/测试数据 | 服务端脚本 + 直接改库 | 增量逻辑走 GraalJS 脚本；测试数据 INSERT/UPDATE 进 `beidou` 库（**本功能已获写库授权**，仅限测试数据） |
| 验收 | 沿用 | 复杂功能由用户回归；本会话交付构建 + 测试文档，不冒充真机已验 |
| **新增** | **创建页加新旧配置开关** | 先加 `ui.create_char` 开关（classic / modern / auto），**旧页现存缺陷列入后续修复波次** |

## 1. 证据摘要（决定计划形态的关键事实）

1. **无现成开关**：当前 classic/modern 由资源探测硬决定——`Util/LoginUiAssets.cpp:58-69`（`use_classic_race_select`）与 `:71-74`（`use_classic_creation`）；调用点 `UIRaceSelect.cpp:67`、`UICommonCreation.cpp:117`。新开关**必须同时覆盖两个函数**，否则页1/页2 混合。
2. **配置机制现成**：`Configuration::StringEntry`（`Configuration.h:236-241`），仿 `HudTheme`（`:580-582`）/ `get_hud_theme`（`Configuration.cpp:981-989`）；注册 `settings.emplace<...>()`（`Configuration.cpp:245`）与 `config.section`/`config.comment`（`Configuration.cpp:188-195`、`locale/*.ini`）。
3. **五职业发包链已对齐源码**：`CharCreationPackets.h:45-62`（10×int32+1×byte，hair+hairColor 拆分）、`UICommonCreation.cpp:1247-1304` job 0..4；服务端 s9 `CreateCharHandler.java:100-127` switch 仅 0-4 + `ItemConstants` 默认外观白名单。
4. **live 资源未应用**：`Login.img` 7,212,655B vs `Login.img.new` 7,409,271B，`APPLY_Login_merge.bat` 未执行；五卡点选/发包真机均未验（D01-D03）。
5. **四转上限三处**：`Job.h:31-38`、`UISkillBook.h:156-160`+`UISkillBook.cpp:961/1282-1297`、s9 `Job.java:28-71`；VSkill 效果引擎阻塞（`server197-full-port README.md:126-130`，3,726 行/11 缺失类型/无 hook）。
6. **服务端脚本**：GraalJS（`AbstractScriptManager.java:25,49,72-82`），DB 经 `Java.type('org.gms.util.DatabaseConnection')`（`DatabaseConnection.java:14-18`、`当前地图掉落_物品查询.js:13,88-119`）；**low-code 模型被 `ExpressionSanitizer.java:13-19` 禁止 Java.type，须用 raw JS `deployRaw`**；无"运行任意脚本"REST 端点，需挂 NPC/event 触发或新增管理端点。
7. **跨端转钥匙门禁**：AGENTS.md §3.1 — 192 零 IV → GMS 必须 `batch_convert_key(verify:true)` + `--resource-probe`，禁止裸拷（StatusBar3 `0xC0000374` 教训）。

## 2. 目标 / 非目标

**目标**
- G1 新增 `ui.create_char` 配置，可切换 classic / modern / auto，auto 保持现有探测行为。
- G2 五职业创角链闭环：live 资源应用 + 服务端 Creator 校验 + 缺陷修复 + 端到端发包可验。
- G3 五/六转同批：客户端职业模型/技能槽/资源、V 矩阵接线、效果引擎给出可行路径或阻塞结论。
- G4 增量逻辑以服务端脚本承载，测试数据写库可复现、可回滚。
- G5 一次成型交付：构建通过、测试文档、产物归档、逐条真机待测清单。

**非目标**
- 不新增 197 的 31 个职业、不移植 `RaceSelect_new` 书架 UI（用户已否决 B 方案）。
- 不把任何源码/构建证据写成"真机已验"。
- 不改无关功能；不为修 bug 引入跨模块重构（VSkill 例外需单独确认）。

## 3. 任务分解（波次 W0–W6，依赖顺序）

### W0 — 新旧创角页配置开关（先做，最小改动）
1. `Configuration.h` 新增 `struct CreateCharMode : StringEntry { CreateCharMode() : StringEntry("ui.create_char", "auto") {} }`，紧邻 `HudTheme`（:580-582）注释说明 classic/modern/auto 语义。
2. `Configuration.h` 声明 `std::string get_create_char_mode() const;`；`Configuration.cpp` 实现（仿 :981-989，空值回 `auto`），`settings.emplace<CreateCharMode>()`（仿 :245）。
3. `locale/zh-CN.ini`、`en-US.ini` 增 `config.section`/`config.comment` 条目（UTF-8 无 BOM；AGENTS.md 编码门禁）。
4. `Util/LoginUiAssets.cpp/.h` 新增 `configured_create_char_mode()`：`auto` → 保留 :58-69 / :71-74 现有探测；`classic`/`modern` → 强制覆盖。`use_classic_race_select()` 与 `use_classic_creation()` **同时**改为读该函数（页1/页2 不分裂）。
5. 删除/门禁调试后门 `UIRaceSelect.cpp:708-712`（`C` 翻转 classic_mode）与 `UICommonCreation.cpp:1089-1093`（`G` 翻转 female 不重算池）——它们与新开关冲突（D23）。
6. 构建 + `config.ini` 写入 `ui.create_char=classic|modern` 实测两种路径可进页（本端启动截图自查，非真机发包验）。

**验收**：auto 行为与改动前一致；classic/modern 两值能分别进对应页1+页2；无混合模式；编译 EXIT=0。

### W1 — 五职业 live 资源应用 + 端到端发包闭环（D01-D04）
7. 关端 → 备份 live `Login.img` → 应用 `Login.img.new`（或重跑 `APPLY_Login_merge.bat`）→ 重建 `.nxcache/UI.nx` → `--resource-probe` 确认 `RaceSelect/evan|dual` 存在且无 `0xC0000374`。
8. 服务端（s9，跨仓只读核对）：`CreateCharHandler.java:100-127` case 3/4、`MakeCharInfoValidator`、`ItemConstants.java:259-345` 默认外观白名单、`Job.java` 430-434/2200-2218 枚举与 i18n 逐条核对，缺项在 s9 仓另开波次补（本会话不改服务端业务代码，除非用户授权跨仓）。
9. 真机待验清单落盘：五卡逐卡点选 → 命名 → step4 → 点「确定」→ DB `characters` 新行 job 正确 → 进游戏 → 转职 → 技能栏。逐条标 ⏳ 交用户回归（沿用）。

**验收**：live SHA 实时核对（登录器回滚教训）；资源 probe 通过；测试文档含逐条真机勾选项。

### W2 — 旧页缺陷修复（用户"后面也要修复"，本批内独立子波，先 P1 后 P2）
按 defects 清单一次性改完（禁止挤牙膏）：
- P1/D18 `UIRaceSelect.cpp:1027-1035` 索引越界：返回合法索引或调用方边界检查（modern 路径）。
- P1/D20 `UICommonCreation.cpp:1596-1622` 换发型色池 clamp + `get_hair()` 判空（对比安全实现 :1789-1791）。
- P1/D21 `UICommonCreation.cpp:1426-1482` 名字字符类补齐 `[a-zA-Z0-9\u4e00-\u9fa5]`，与服务端 `CreateCharHandler` 校验同口径（先读服务端正则再改，禁止猜）。
- P1/D17 modern evan/dual 回落 adventurer 板 → 若 `CustomizeChar/2001|000_1` 存在则优先原生节点，否则保留回落并写显式 TODO。
- P1/D16 modern 白名单（`UIRaceSelect.cpp:372-379`）随 `ui.create_char=modern` 明确为"仅五职业可用"，不假开 30 职业。
- P2/D05-D15、D22、D24、D25：几何 (323,150)/statTb/charAlert、BtViewAll 兜底图、卡面文字走 locale、version.prefix 消费、场景清理、热区尺寸——**集中在一次改动中处理**，能改的改、需真机定标的写成 `notes/geometry-tbd.md` 并保留常量。
- D08（scroll 故意不绘）、D26-D29（已修）保持不动，仅回归验证不回归。

**验收**：逐条对照缺陷清单标 fixed / needs-device / by-design；编译 EXIT=0；无新增 DBG 日志。

### W3 — 五/六转同批（V1）
10. 客户端：`Job.h:31-53` 枚举扩 `FIFTH/SIXTH` + `get_next_level`；`Job.cpp:78,123-145,175-354` 全量补五/六转 id 与 `get_subjob`/`get_name`；`UISkillBook.h:156-160` 加页签、`UISkillBook.cpp:961/1282-1297` 扩循环映射。
11. 资源：192 `Skill_*.wz` 的 `400001xxx` V 技能 + `40000.img.xml` + String 文案，经 orange-wz `batch_convert_key(192零IV→GMS, verify:true)` → 另存 → 本端 probe；Skill.nx 重建；`SkillId.h` 加枚举，`SkillData/SkillFactory` 容忍 `vSkill/combatOrders/common/maxLevel`（`skillfactory-level-npe-fix.md` 先例）。
12. V 矩阵：复用已有 `UIVMatrix.cpp:48-95` / `VCoreState` / `VCorePackets` / `VCoreHandlers`，服务端 VCore 三件套与 opcode 0x3770-0x3772 在 s9 侧核对；缺口在 s9 另波补。
13. **VSkill 效果引擎（阻塞项）处理结论**：按 `server197-full-port README.md:126-130`，11 个 s9 缺失类型 + 无 hook 点。本波给出二选一并交用户拍板：
    - **V1a**：在 s9 `StatEffect` 增 hook + 最小 indie 乘区/ForceAtom 类型（改 5+ 核心类，全职业回归风险）；
    - **V1b**：本批只做数值/UI/技能栏/存档可见（V 矩阵可装备、技能可学可放但效果走近似），VSkill 原生效果标显式阻塞 + 后续单独立项。
    > 推荐 V1b 先行闭环可见链路；V1a 需用户明确接受全职业回归风险才做。

**验收**：Job/技能栏/技能图标可显示（源码+probe）；真机效果释放列 ⏳ 交用户；VSkill 结论写入产物（不得宣称已实现）。

### W4 — 服务端脚本承载增量 + 测试数据写库
14. 增量功能（如创角测试辅助、五转测试辅助）以 **raw JS** 脚本落 `scripts-zh-CN/BeiDouSpecial/`：`Java.type('org.gms.util.DatabaseConnection')` → `getConnection()` → 参数化 `prepareStatement`（参照 `当前地图掉落_物品查询.js:13,88-119`）。**不用 low-code model**（`ExpressionSanitizer.java:13-19` 禁 Java.type）。
15. 部署走 `POST /script/v1/deploy {source:"content", previewOnly:true}` 预演 → `previewOnly:false` 落盘（目标文件须先存在，`ScriptDeployService.java:155`）；`POST /script/v1/hash` 校验；NPC 类下次对话生效、event/portal/map 用 `/reload`（`ScriptController.java:70-78`）。
16. 测试数据：仅对 `beidou` 库做本功能测试数据 INSERT/UPDATE（用户已授权）；固定测试标记/id，`getGeneratedKeys()` 记录 PK，写前后 SELECT 计数；**DELETE 清理需再次确认**。DDL 一律走 Flyway 迁移，不从脚本执行。
17. 安全：脚本 UTF-8 无 BOM（`ScriptDeployService.java:173-174`）；写库参数化，禁止字符串拼接；不读/不写账号密码；脚本 auto git commit 属预期副作用。

**验收**：脚本 hash/落盘核对通过；SELECT 计数可复现；写库项列清单（表/字段/PK/前后值，脱敏）交用户复核。

### W5 — 构建、产物、文档、提交
18. 客户端 MSBuild Release|x64 全量 EXIT=0；部署前实时核对 live exe SHA（登录器回滚教训，**声明"已部署"前必做**）。
19. 服务端 `mvn compile`（package 可能被无关半成品阻塞，如实记录）；脚本 `preview`/`hash` 核对。
20. 产物归档：`docs/features/create-char-192-197-full-port-assessment-2026-11/` 下 `PLAN.md`、`notes/create-page-defects.md`、`notes/geometry-tbd.md`、`evidence/`（orange-wz 解析、转 key fingerprint、资源 probe、脚本 hash、写库清单脱敏）、`resources/`（清单非整包）。
21. 每完成一段并构建通过后提交一次（用户硬规则），原子提交、说明写清决策与证据边界。

### W6 — 真机回归（用户执行）
22. 交付 `notes/live-regression-checklist.md`：创角页两种开关各自 → 五职业逐卡 → 发包建角 → 转职 → 技能/五转 V 矩阵 → 存档重登 → 截图（**默认视为当前端；若标注参考端则不作本端证据**）。逐条勾选项 + live SHA 记录位。

## 4. 涉及文件 / 模块 / 资源预估

| 波次 | 客户端 | 服务端 / 脚本 | 资源 |
|---|---|---|---|
| W0 | `Configuration.h/.cpp`、`Util/LoginUiAssets.*`、`UIRaceSelect.cpp`、`UICommonCreation.cpp`、`locale/*.ini` | — | — |
| W1 | `UIRaceSelect.cpp`、`UICommonCreation.cpp`、`CharCreationPackets.h` | s9 `CreateCharHandler`/`MakeCharInfoValidator`/`ItemConstants`（核对，跨仓改动需授权） | live `Login.img` + `.nxcache/UI.nx` |
| W2 | `UIRaceSelect.cpp:1027-1035`、`UICommonCreation.cpp:641-643/1157-1158/1426-1482/1596-1622`、`locale/*.ini` | — | BtViewAll PNG 兜底（如需） |
| W3 | `Job.h/.cpp`、`SkillId.h`、`UISkillBook.h/.cpp`、`UIVMatrix.*`、`VCore*` | s9 `Job.java`/`StatEffect`/VCore | 192 `Skill_*.wz` V 段 + `40000.img.xml` + String |
| W4 | — | `scripts-zh-CN/BeiDouSpecial/*.js`、`ScriptDeployService`/`ScriptController`（现成） | — |
| W5/W6 | 产物文档 + 测试清单 | — | — |

## 5. 验证门禁

- 每个 C++ 波次：MSBuild Release|x64 EXIT=0；声明部署前实时核对 live exe SHA。
- 资源：orange-wz `batch_convert_key(verify:true)` + `--resource-probe` + 短启，无 `0xC0000374`；禁止裸拷/只 `change_key`。
- 脚本：`preview` → `hash` → 落盘核对；写库参数化 + 前后计数；无 DDL。
- 真机：全部交用户回归；本会话只声明源码/构建/DB 证据，逐条标 ⏳。
- 调试日志：开发期可开，闭环后删临时 DBG、保留上线级日志。

## 6. 待确认（执行前最后一个阻塞点）

1. **W3 的 VSkill 路径**：选 **V1b**（本批只闭环可见链路，效果标阻塞，推荐）还是 **V1a**（本批改 s9 `StatEffect` + 5+ 核心类，接受全职业回归风险）？
2. **跨仓改动授权**：W1/W3 的 s9 服务端改动是否授权本会话直接改 `E:\project\BeiDou-Server_s9`？（默认只读核对，缺项列清单交用户。）
3. **写库明细**：测试数据的目标表/固定标记/id 范围，是否沿用 s9 现有测试数据约定？DELETE 清理是否授权？
4. **旧页缺陷修复批次**：确认按 W2 在**本批内**一次改完（符合"一次性改完"硬规则），而非推到下一个任务。

> 以上 4 项请回一句即可；无异议则回"按推荐执行"（= V1b + s9 只读核对 + 只 INSERT/UPDATE 不 DELETE + W2 本批改完），我即进入实现。

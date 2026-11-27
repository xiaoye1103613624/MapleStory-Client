# PLAN v2 — 192 登录整链 + 30 职业真实可创建（2026-11-27 校准版）

> 依据：`FULL-CHAIN-192-ASSESSMENT.md`、`PLAN-192-FULLCHAIN.md`（v1，25 职业置灰口径）+ 本轮三路只读勘察（s9 服务端建角链 / 客户端逐页 / 192 资源完整性）+ 197 `JobType.java` / `CreateCharHandler.java` 权威源码交叉验证。
> **状态**：用户 2026-11-27 拍板「全部按 192 的来、连 25 个未开放职业也要真能创建、现在启动」。本 Plan 取代 v1 的「25 职业置灰」口径。
> **诚实边界**：所有结论为源码 / 配置 / orange-wz 节点证据，**未做真机发包点测**（本会话无 GUI 输入注入能力，UIPI 阻挡）。逐页真机 Layout Contract 交用户当前端截图验收。

## 0. 已锁定决策（不再回头问）

| 项 | 决策 | 证据 |
|---|---|---|
| 范围 | 登录→频道→选角→创角→进游戏整链 192 原生；书架 **30 职业全部真实可创建**（非置灰） | 用户 2026-11-27 明确 |
| 双模式 | 083 保持现状零回归；192 按 192；`ui.login_skin` 切换（启动决定，非热切） | `Configuration.cpp:449-451`、`UI.cpp:109-119` |
| job id 方案 | **CREATE_CHAR 的 job 字段 = 192/197 `JobType.type` 原生 type code**（`order/192` 的 30 值：1,8,13,15,27,25,1000,24,23,22,21,20,19,3,4,5,7,10,16,2,9,0,6,14,11,12,18,1001,1002,1003）；服务端引入 `JobType` 映射表把 type code → s9 内部 jobId + 出生规格，与 197 第 8 版同构 | 197 `JobType.java:5-37`：`type` 与 `jobId` 是两个字段；`CreateCharHandler.java:46-47` `job_type=getByType()` |
| 协议 | **保持 083 的 11 字段结构不变**（`name/job/face/hair/hairColor/skin/top/bottom/shoes/weapon/gender`）；服务端 `CreateCharHandler:43-55` 无 `available()` 长度断言，job 传任意 int32 无阻塞 | s9 `CreateCharHandler.java:43-55`、`ByteBufInPacket.java:35-57`、客户端 `CharCreationPackets.h:38-60` |
| 资源隔离 | 异名 img 共存（`Login192.img` 等），不覆盖 083；`LoginSkinAssets` 门面已就绪 | `Util/LoginSkinAssets.cpp:16-54`、7 页已接入 |
| 出生规格来源 | 以 197 `JobType.java`（level/mapId/jobId）+ `CreateCharHandler.java:110-159` stat override 为权威，逐职业落 s9 建角表 | 197 源实测 |
| DB | 角色表 `job INT(11)` 容纳全部 type code，**无表结构迁移**；仅当配 `enable_xxx` 开关时加 game_config 迁移 | `V1.0.6__create_characters.sql:20`、`V1.11.8__enable_evan_dual_blade.sql:1-37` |

## 1. 勘察结论（决定波次的三个关键事实）

1. **客户端 7 页里只有 `UIWorldSelect` 是真阻塞**：其余 6 页节点层已兼容或只需 `ui.create_char=modern` 配置切换。`UIWorldSelect.cpp:302-424` 读的 8 个 083 节点中 7 个在 192 不存在（`world/channel/BtGoworld/alert/BtViewChoice/chBackgrn/scroll`）；192 用 `BtWorld{release/44..134}`、`BtChannel{button:0..39,button:GoWorld}` 组合控件（orange-wz 实测）→ 必须重建映射，非改名可解。读到空只空白不崩（`Texture.cpp:95-98`、`MapleButton.cpp:55-78`）。
2. **s9 建角链有 4 道硬门**（不改必被拒）：`CreateCharHandler:123-126` switch 仅 case 0-4；`MakeCharInfoValidator:26-38` default→null；`ItemConstants:259-353` 7 个白名单仅 job 0-4；客户端 `UICommonCreation.cpp:1345-1353` job 映射仅 5 项。引入 JobType 表一次性打通。
3. **s9 现有 case 0-4 是自定义紧凑映射，与 197 type code 语义不同**（s9: 0=骑士团/2=战神/3=龙神/4=双刀；197: 0=反抗者/2=骑士团/3=战神/4=龙神/8=双刀）。因此**不能简单把 192 code 塞进现有 case**：必须在服务端建 JobType 映射表，客户端在 192 模式按 192 code 发包，映射表把 code→正确 s9 内部 job/Creator，保证 083 模式旧路径零回归。

## 2. 波次分解（W0–W8，依赖顺序；每波独立构建 + 提交）

### W0 — 配置与双模式基线（不动视觉）
1. 确认 `ui.login_skin` 与 192 视口分支现状（`Configuration.h:609-611`、`Configuration.cpp:449-451/610-623`、`UI.cpp:109-119`）——已就位，仅补文档与回归注记，不改行为。
2. `ui.create_char` 在 192 模式下由配置显式设 `modern`（083 保持 `classic`）；`LoginUiAssets::use_classic_race_select()/use_classic_creation()` 已读该配置（`Util/LoginUiAssets.cpp:61-98`），核实双模式分流正确，无需新增代码。
3. 验收：083 模式行为零回归；192 模式创角页走 `RaceSelect_new`（配置层），MSBuild EXIT=0。

### W1 — 服务端 JobType 映射表 + 30 职业建角数据（s9 跨仓，用户已授权）
4. s9 新增 `JobType` 枚举/表（照 197 `JobType.java:5-37` 的 31 项 type/jobId/mapId/level/faceMark/cape/bottom/cap），并加 `getByType`。
5. 新增 s9 `CreateCharTypeHandler`（或改 `CreateCharHandler.java:103-126`）按 type code 分派：现有 5 职业映射到正确 Creator（骑士团 code2→NoblesseCreator、冒险家 code1→BeginnerCreator、战神 code3→LegendCreator、龙神 code4→EvanCreator、双刀 code8→DualBladeCreator），其余 25 职业按 197 `getDefault` 语义建出生规格（level/stats/equips/guidebook，`CreateCharHandler.java:97-190`）。
6. `MakeCharInfoValidator.java:26-38` 扩 switch：所有 type code 映射到 `charMale/charFemale` 池（192 `MakeCharInfo.img` 有 48 键覆盖全部职业，资源子代理实测）；`ItemConstants:259-353` 白名单改为按 JobType 表查，保留 083 模式旧分支。
7. i18n：`message_zh_CN/en_US.properties` 补 `job.name.*` 与 `CreateCharHandler.handlePacket.job.*` 新条目。
8. `Job.java:77 maxId`、`JobCommand.java:44,59` 上限同步（如需上排行榜）。
9. 验收：`mvn compile` EXIT=0；30 个 type code 每个都有 Creator/白名单映射（代码级清单），无 default 拒绝路径遗漏。

### W2 — 客户端 job 映射扩展（192 模式发 type code）
10. `UICommonCreation.cpp:1345-1353` 改为：083 模式沿用旧 0-4 映射；192 模式按 `className→JobType.type` 发 192 code（冒险家=1/骑士团=2/战神=3/龙神=4/双刀=8/其余按 order/192 对应 type code）。
11. `UICommonCreation.cpp:1946-2052` `load_char_look()` 对高版本 job（>4）兜底到冒险家外观模板，防空节点。
12. `UIRaceSelect.cpp` 192 模式书架 `order/button/buttonDisabled` 索引同源复核（`w3-w4` 已修过"龙神弹双刀"，回归不破坏）。
13. 验收：MSBuild EXIT=0；30 职业点选后发包 job 值与 JobType 表一一对应（代码级清单）。

### W3 — UIWorldSelect 192 节点重建（整链唯一硬阻塞）
14. `UIWorldSelect.cpp:302-424` 节点源改 192 `BtWorld{release/数字段}/BtChannel{button:N,button:GoWorld}/BtViewAll/BtGateway`；`draw_world:1177-1255` 世界 id→槽位映射改读 `BtWorld/release/button:N`。
15. 坐标按 192 `BtChannel/pos` 与 `Gateway.img/WorldSelect/backgrnd2|3`（1024×768）重定；保留键盘导航、分页、满员门闩、auto_login 发包（`:448-468`）、一路回车（`:1086-1100/1149-1162`）。
16. 192 独有但 s9 无数据的面板（waitingQueue/Burning）——当前代码不读，保持不显示（不加置灰代码，`Texture.cpp:95-98` 已安全早退）。
17. 验收：进程内自截图显示世界/频道面板非空（真机自截图），按键导航/回车链不回归。

### W4 — 其余 5 页视觉校准（节点已兼容，只做必要修正）
18. `UILogin`：仅真机复核 3 处 1280 坐标（`:58/:88-89/:255-257`），192 `PosByCenter` 分支已正确。
19. `UICharSelect`：删/置灰 2 个 192 空按钮（`:383-384`）；其余节点链与 auto/回车链保留（真机已闭环 `03/04-charselect-192skin.png`）。
20. `UICommonCreation`：192 走 modern；`:228/242` 空节点守护（历史闪退点）；`CustomizeChar` 32 类已实测覆盖。
21. `LoginBackground` step 常量（`:36-56/90-109/116-129/313`）按 1024×768 重算（可延后到截图校准阶段）。
22. 验收：逐页当前端截图 Layout Contract PASS/FAIL（用户执行）；无 0xC0000374。

### W5 — 资源完整性补齐
23. 192 `MakeCharInfo.img`（48 键）异名导入 live（`MakeCharInfo192.img`），`UICommonCreation` 门面接入；Character/String 依赖用 `analyze_resource_links` 同步。
24. 创角场景 `Map/Obj/login.img` 分包定位（orange-wz 逐包 find_node），确认 192 `CustomizeChar/<key>` 场景背景齐全后导入（跨 key 强制 `batch_convert_key(verify:true)`）。
25. 验收：`--resource-probe` 逐 img children 数 + 短启不崩；禁止裸拷。

### W6 — 构建、产物、提交
26. 客户端 MSBuild Release|x64 全量 EXIT=0；s9 `mvn compile` EXIT=0；部署前实时核对 live exe SHA（登录器回滚教训）。
27. 产物归档：`evidence/`（JobType 映射表、orange-wz 节点证据、转 key fingerprint、resource probe）、`notes/layout-*.json`、回滚说明。
28. 每波原子 commit（用户硬规则）。

### W7 — 真机回归（用户执行）
29. `notes/live-regression-checklist-v2.md`：083 / 192 两模式各自 → 登录→频道→选角→书架 30 职业逐项 → 创角发包 → DB 新角色 type/job 正确 → 进游戏 → 转职 → 存档重登；逐条勾选 + live SHA 记录位。

## 3. 爆炸半径与回滚
- 客户端：8 个 UI 类 + 门面 + UICommonCreation job 映射；083 路径全保留。
- 服务端：s9 新增 JobType 表 + CreateChar 分派 + 白名单/validator + i18n；跨仓改动单独 commit（用户已授权"连25职业真能创建"）。
- 回滚：`ui.login_skin=083` + `ui.create_char=classic` 即回现链路；s9 映射表保留但旧 case 分支不动，双模式共存。

## 4. 明确未做（不假装闭环）
- 30 职业的**完整 4 转链/技能书/V 矩阵**：本 Plan 只保证"可创建 + 进图不崩 + 出生规格正确"；技能/转职链按 `s9-fifthjob-audit` 属独立项目（除非用户追加）。
- 192 exe 强壳（IDA `total_functions=3`）：行为层证据靠 197 源码 + IMG 节点 + 本端自截图，不做静态反编译。
- 真机 GUI 点击链（点具体职业卡→确定发包）：本会话无法注入（UIPI），交用户回归。

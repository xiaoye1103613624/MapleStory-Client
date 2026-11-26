# 创角页新旧开关 + 五职业闭环 + 五转 V 矩阵完整闭环（2026-11-26/27）

> 最终实现文档。计划见 [PLAN.md](PLAN.md)，评估见 [ASSESSMENT.md](ASSESSMENT.md)。
> 证据口径：**源码/配置/DB/构建证据**；**未做真机发包/点测**。所有"已部署"均实时核对过 live SHA。

## 1. 已确认决策与落地

| 决策 | 落地 |
|---|---|
| A / 先补五职业 | 闭环现有五职业创角链（不新增 197 的 31 职业） |
| classic 五卡扩展 | 保留 classic，新增配置开关 |
| 五转同批 | V1b：完整闭环可见链路 + VCore 数据链，VSkill 效果引擎标阻塞 |
| 增量走服务端脚本 + 测试数据直接改库 | raw JS 脚本 + DBX 写入（本功能已授权写库） |
| 沿用回归 | 构建+测试文档交付，真机由用户点验 |
| 新增配置开关 | `ui.create_char` = classic / modern / auto |

## 2. 逐波次实现与提交

### W0 — 创角页配置开关（客户端 commit `5ea0473e`）
- `Configuration.h` 新增 `CreateCharMode : StringEntry("ui.create_char","auto")` + `get_create_char_mode()`（`Configuration.h:98`/`:583` 附近）；`Configuration.cpp` 注册 setting + 实现 getter + section 映射。
- `Util/LoginUiAssets.cpp:58-` 新增 `configured_create_char_mode()`，`use_classic_race_select()`/`use_classic_creation()` **同时**读它（页1/页2 不分裂）；auto 保留原资源探测行为。
- 删除与配置冲突的 C/G 调试后门（`UIRaceSelect.cpp:731`、`UICommonCreation.cpp:1153`）。
- 验证：MSBuild Release|x64 EXIT=0。

### W1 — 五职业 live 资源应用（无代码提交，部署记录 [w1-deploy-and-s9-audit.md](notes/w1-deploy-and-s9-audit.md)）
- live `Login.img` 7,212,655B → 7,409,271B（含 `evan`/`dual`），orange-wz probe 确认 `RaceSelect` children 含 evan/dual。
- 清 `.nxcache/UI.nx`，s9 建角链只读核对通过（EVAN validator / 武器白名单 / 名字正则 `Character.java:1078`）。
- 保留备份 `Login.img.bak-w0-*` / `MapleStory.exe.bak-w0-*`。

### W2 — 旧页缺陷一次性修复（客户端 commit `c236e4a4`）
逐条对照 [create-page-defects.md](notes/create-page-defects.md)：
- D18 `UIRaceSelect.cpp:1053` `get_corrected_class_index` 未命中回退槽位 0（原返回越界 class id）。
- D20 `UICommonCreation.cpp:1661` 换发型色池 clamp + `get_hair()` 判空 + 空池防下溢。
- D21 `UICommonCreation.cpp:92/1492` 名字逐码点字符类校验，对齐 s9 `[a-zA-Z0-9\u4e00-\u9fa5]{2,12}`。
- D17 `UICommonCreation.cpp:189` 空 CustomizeChar 回落 adventurer 防崩。
- D16 `UIRaceSelect.cpp:391` modern 书架仅放行五职业 + 边界守卫。
- D12/D13 卡面标签与版本前缀走 locale（新增 5 键）；D14 可创建数取服务端 slots 剩余值（新 getter `UICharSelect::get_slots_remaining`）。
- D22 BtSelect 资产缺失回退透明 AreaButton；D23 调试后门已删（W0）。
- D05/D06/D07/D09/D25 几何类保留现常量，列 [geometry-tbd.md](notes/geometry-tbd.md) 待真机定标；D08 设计性不修；D26-D29 已修项回归验证。
- 验证：MSBuild EXIT=0。

### W3 — 五转 V 矩阵完整闭环（双仓）
**方向纠正**（[s9-fifthjob-audit](evidence/s9-fifthjob-audit-2026-11-26.md)）：原生五转不改 job id（197 `MapleJob` 最高 17512 四转），走 V 矩阵 `400001xxx`；原 PLAN 的 `Job::Level` 加 FIFTH/SIXTH + 技能书加页签方向**错误，已停止，未实施**。
- 服务端（s9 commit `6a9f1f0e6f`）：
  - 新增 `VCoreDAO.java`（原生 JDBC，三表 CRUD，按 characterid 先删后插单事务；`lock`/`index`/`extend`/`unlock` 保留字加反引号）。
  - `VCoreService`：`loadOnce` 首访从 DB 载入 + `getCores/getFragments/getSlotExtend` 接入 + `touch()` 写回 + 7 处变更后 save hook + `clear()` 清库 + `load()` 登录别名。
  - `VCoreHandler`：新增 action=3 查询列表，`listPacket` 改 public；`PlayerLoggedinHandler` 登录预加载。
  - 导入 192 五转技能数据 `40000-40005.img.xml`（约 13.7MB）+ String 1222 条 400001xxx 技能名（只加 9 位五转 id，短 id 旧三转不误加）。
  - `mvn compile` EXIT=0；DBX 实测三表 SQL 全通过（含 MySQL 8.0.39 `AS new` 别名语法），测试数据标记 99999999 已清理。
- 客户端（commit `67200c0f`）：`VCorePackets::request_list()`（action=3）+ `UIVMatrix` 构造时主动拉取；MSBuild EXIT=0。
- live exe 部署 SHA `ace548a7…`（实时核对 MATCH，含 W0/W2/W3）。
- **VSkill 效果引擎仍阻塞**（`server197-full-port README.md:126-130`，未实现，如实标注）。

### W4 — 脚本 + 测试数据（s9 commit `070ede63a3`）
- `scripts-zh-CN/BeiDouSpecial/V核心测试.js`：GM 对话触发，`Java.type` 调 `VCoreService.addCore + gainFragments`（走正规 DB 数据链）。
- DBX 直接写入真实角色 1（Admin）测试核心 400001000 + 140 碎片，SELECT 核对通过（用户授权本功能测试数据写库，仅 INSERT/UPDATE）。

## 3. 真机回归清单（交用户，本会话未做）

见 [w1-deploy-and-s9-audit.md](notes/w1-deploy-and-s9-audit.md) §3 + 追加：
1. 启动新 exe（SHA ace548a7…），创角页 `ui.create_char=classic/modern` 分别进页，五卡逐卡点选（job3/4 专属图）。
2. 命名→step4→点确定发包→DB `characters` 新行 job 正确→进游戏→转职→技能栏→存档重登。
3. 打开 V 矩阵（侧栏/快捷键）→应显示 Admin(角色1) 的 400001000 核心 + 140 碎片；点行装备/分解。
4. 服务端重启后重登→核心数据仍在（验证 DB 持久化生效，非内存缓存）。
5. 截图默认视为当前端；标注参考端的截图不作验收证据。声明"已验证"前复核 live exe SHA（登录器会回滚）。

## 4. 回滚
- 客户端：`MapleStory.exe.bak-w0-*`/`.bak-w3-*`；git revert `5ea0473e`/`c236e4a4`/`67200c0f`。
- 服务端：git revert `6a9f1f0e6f`/`070ede63a3`；String 备份 `Skill.img.xml.bak-before-vskill-*`。
- DB：三表按 characterid 删除测试数据（测试标记 99999999 已清、角色1 测试数据可按需删）。
- 资源：`Login.img.bak-w0-*`、`UI.nx.bak-w0-*`。

## 5. 诚实边界
- 全部为源码/配置/DB/构建证据，**未做真机发包/点测**，V 矩阵显示/创角发包均待用户回归。
- VSkill 效果引擎（indie/ForceAtom）未实现，五转技能释放效果为阻塞项。
- 补丁/脚本运行时行为（GraalJS 脚本实机触发）未验证。
- s9/客户端工作树各有大量无关未提交改动（270+/186），本会话提交均精确隔离，未裹挟。

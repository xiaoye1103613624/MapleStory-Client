# s9 五/六转支持现状审计（2026-11-26，只读）

> 证据口径：s9 (`E:\project\BeiDou-Server_s9`) + 197 (`E:\download\冒险岛TMS280\197\...\server197`) 源码只读；**未改代码、未查/写库**。

## 决定性发现：原生五/六转不改 job id

- 197 `src/client/MapleJob.java` 枚举**只到四转**：最高 `墨玄4转(17512)`，全表无 5/6 位 job id、无 FIFTH/SIXTH 概念。
- 197 五转走 **V 矩阵技能 `400001xxx`** + `show5thJobEffect()`（`AbstractPlayerInteraction.java:4302`）、`check5thJobQuest()`（`MapleCharacter.java:17143`），**不是新 job 层级**。
- 结论：PLAN W3 原设想「`Job::Level` 加 FIFTH/SIXTH + 技能书加页签」**方向错误**——原生五转技能不在技能书页签里，而在 V 矩阵窗口；强加会破坏现有 5 页签技能书，且服务端无对应 job id 可显示。**该方向不执行。**

## s9 VCore 现状：注册但空壳

| 项 | 证据 | 状态 |
|---|---|---|
| VCoreSkillEntry | `client/inventory/VCoreSkillEntry.java:24-214` | 完整数据类（197 移植），无 TODO |
| VCoreService | `service/VCoreService.java:51-399` | **重桩**：无 DB(load/save TODO :8,108-116)、公式重建值、无 VCoreDataEntry 配置、`addCore()` 零调用方 → 缓存恒空 |
| VCoreHandler | `net/.../VCoreHandler.java:63-211` | 仅 4 action 实现(equip0/unequip1/enhance4/decompose5)，其余 TODO；**登录无初始 VCORE_LIST 同步**，列表恒 count=0 |
| 迁移 | `db/migration/V1.11.32__vcore.sql:1-53` | 文件头明写"只落文件，不执行"；Service 从不碰库 |
| opcode | `RecvOpcode:247 VCORE_ACTION=0x3770`、`SendOpcode:445/446 VCORE_LIST=0x3771/VCORE_RESULT=0x3772` | 已注册 `PacketProcessor:306-307` |
| 五转技能数据 | `gms-server/wz/Skill.wz/` 92 个 img.xml，最高 `2218.img.xml`，**无 40000.img.xml / 400001xxx 节点** | 五转技能无法加载 |

## 客户端现状

- `IO/UITypes/UIVMatrix.cpp:48-95` V 矩阵 UI 已有代码（`VMatrixUI.img/VMatrix`，4 tabs），`VCoreState`/`VCorePackets`/`VCoreHandlers` 已存在；opcode 0x3770-0x3772 与服务端对齐。
- 192 侧有 `400001xxx` 技能资源与 `40000.img.xml`（2.15MB，见 job-expansion evidence），可经转 key 入库。
- VSkill 效果引擎阻塞（`server197-full-port README.md:126-130`）依旧。

## 修正后的 W3 边界（V1b 正确解读）

1. **不改** `Job::Level` / `UISkillBook` 页签（原生五转不经此路径）。
2. 客户端：192 `400001xxx` + `VMatrixUI.img` 经 `batch_convert_key(verify:true)` 入库；核对 UIVMatrix 框架与 opcode。
3. 服务端：VCore 数据链目前无法显示任何真实五转数据——要"可见链路闭环"必须补：执行 V1.11.32、加 DAO、addCore 调用方、登录初始 VCORE_LIST 同步、导入 40000.img.xml 技能数据、VCoreDataEntry 配置。**这超出原授权" s9 只读核对"，需用户授权改 s9 Java 代码。**
4. VSkill 效果（indie/ForceAtom）保持阻塞，本批不实现。

## 待拍板
- 是否授权改 s9 服务端 Java 代码以补全 VCore 数据链（让五转可见链路真实可跑）？
- 若不授权：W3 退化为"客户端资源入库 + 框架预留 + 显式阻塞说明"，五转无法真实验收。

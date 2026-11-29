# 武器级突破上限移植（方案 C 混合）— 最终实现逻辑（2026-11-25）

> 用户 2026-11-25 明确选择 (b)：坚持要 197/TMS 武器级突破属性；授权直接操作 BD 测试数据、新增业务走服务端脚本。
> 状态：**代码三端闭环 + 编译/构建/opcode 门禁通过 + DB 测试数据已写入**；**真机发包/点测未做（交用户回归）**。
> 取证与方案：`notes/analysis-report.md`、`PLAN.md`。本文件是最终实现逻辑。

## 1. 核心设计

197/TMS 的「武器突破上限」是**武器数值字段**（不是角色破功值、不是 flag）。本实现把它接入 s9 + 083 端已有的 0x3730 破功值通道：

```
生效伤害上限（0x3730 下发的单个 long）
  = clamp( 角色破功值 limitBreak + 主/副武器突破汇总, [0, 2.1e9] )
客户端 clamp = min(配置 cap, 上面这个值, 2^53)   ← Damage.h:effective_cap 未改
```

- 主武器(-11)/副手(-10) 取「突破卷累计 limitBreak + 极限突破石加成 addLimitPoint」较大者（对齐 197 `PlayerStats.java:8093-8110`）。
- 与 192 突破石（角色破功值成长）**叠加共存**，互不覆盖。
- **不引入** 197 的 `LOAD_GAME_INFO(493)`/opcode 834 协议墙与 autoban 封号逻辑。
- WZ `info/limitBreak` 基础值本部署无数据（197 随服务端分发的 Item.wz XML 检索 0 命中，见 PLAN.md D3），故基础值按 0；突破值只能由脚本/卷轴显式写入。

## 2. 服务端改动（BeiDou-Server_s9）

| 文件 | 改动 |
|---|---|
| `db/migration/V1.11.30__add_equip_limitbreak.sql` | 新建：`inventoryequipment` + `auctionequipment` 各加 `limitBreak BIGINT/addLimitPoint BIGINT/addLimitNum INT`（DEFAULT 0，旧装备读出 0 即无突破属性）。**已在本机 BD 手工执行**（用户授权）。 |
| `client/inventory/Equip.java` | 加 3 字段（@Getter）+ setter + `getTotalLimitBreak()`；`copy()` 补拷 3 字段（研究 R7 漏拷教训）。 |
| `client/inventory/ItemFactory.java` | INSERT 占位符 35→38；`loadEquipFromResultSet` 读 3 列；`setEquipInsertParams` 写 3 列（唯一装备装载/落库路径）。 |
| `service/AuctionService.java` | EquipSnapshot 加 3 字段；寄存读取/快照/购回/DB INSERT 全链路同步（拍卖后突破值不丢）。 |
| `util/PacketCreator.java` | `addItemInfo` 装备包尾追加 `writeLong(limitBreak)+writeLong(addLimitPoint)+writeInt(addLimitNum)`（在 potState/addState 之后，**不平移**已有字段）。 |
| `client/Character.java` | 新增 `computeEffectiveDamageCap()`（主/副武器汇总 + 角色破功值，clamp 到 MAX_LIMIT_BREAK，异常降级仅角色值）；`syncLimitBreak()` 改发复合值；`equipChanged()` 内加 `syncLimitBreak()`（补 197 换装实时性，s9 原本只登录/突破石下发）。 |
| `net/server/channel/handlers/PlayerLoggedinHandler.java:271-274` | 登录下发改 `computeEffectiveDamageCap()`。 |
| `scripting/AbstractPlayerInteraction.java` | 新增脚本 API：`getEquipLimitBreak(short)` / `getEquipAddLimitPoint(short)` / `setEquipLimitBreak(short,long)` / `setEquipAddLimitPoint(short,long)` / `getEffectiveDamageCap()`。 |
| `scripts/npc/9901001.js` | 新建测试 NPC：查询/突破卷 +10000/突破石 +50000/清除（走脚本 API，不直接改 DB）。 |

## 3. 客户端改动（MapleStory-Client）

| 文件 | 改动 |
|---|---|
| `Character/Inventory/Equip.h/.cpp` | 加 3 成员 + getter + `get_total_limit_break()`；构造函数末尾加 3 个默认参数（0）。 |
| `Character/Inventory/Inventory.h/.cpp` | `add_equip` 签名同步追加 3 默认参数。 |
| `Net/Handlers/Helpers/ItemParser.cpp` | 装备尾段在 potState/addState 之后按 `recv.length() >= 20` 门控读 3 字段（long+long+int），旧包不读保持 0（追加不平移，延续 bp3/potState 模式）。 |
| `IO/Components/EquipTooltip.h/.cpp` | 主窗 + 对比窗各加一条突破行：`has_breakthrough_line(_preview)` + `breakthrough_line(_preview)`；突破值>0 才建行，紧随金锤子之后绘制，height 同步 +LINE_STEP。 |
| `locale/zh-CN.ini` / `en-US.ini` | 新增 `equip.breakthrough`（`突破上限武器  突破上限 +{}  可突破次数 {}`），`Locale::format_all` 双占位符。 |
| 标题链（无需改代码，验证过） | `CommonHandlers.cpp:58-78` 读 0x3730 → `Window::set_limit_break` → `Window.cpp:710-714` 标题段。服务端现在下发的是合成值、且换装即重发，所以标题里的伤害上限会随武器切换/突破值变化即时更新。 |

## 4. 客户端标题「伤害上限值更新」问题的结论

标题的【破功值：x】段直接显示 0x3730 下发值（`Window.cpp:710-714`，`CommonHandlers.cpp:58-78`）。本实现后：
- 登录：`PlayerLoggedinHandler` 下发合成值 → 标题显示「角色破功值 + 武器突破」。
- 换装：`Character.equipChanged()` 调 `syncLimitBreak()` → 0x3730 重发 → 标题即时更新（原来 s9 换装不刷新，这是本方案补上的 197 实时性）。
- 突破石/脚本改值：走 `setLimitBreak`/脚本 API → `syncLimitBreak()` → 标题同步。
- 因此标题数值与实际 clamp 上限始终一致，无需改客户端标题代码。

## 5. 验证记录（如实区分源码/构建证据与真机验证）

| 项 | 结果 | 类型 |
|---|---|---|
| s9 `mvn -o -pl gms-server -am compile` | BUILD SUCCESS，1377 源文件，0 error（2026-11-25 16:51） | 源码/构建证据 |
| `javap` 校验 class | `Character.computeEffectiveDamageCap()`、`Equip.getTotalLimitBreak()/getAddLimitPoint()` 存在 | 源码/构建证据 |
| 客户端 `tools/build_smoke.bat` | GATE OK / EXITCODE=0（2026-11-25 17:00） | 构建证据 |
| opcode 门禁 | `GATE OK: opcode matrix matches both sources`（重生成矩阵后） | 构建证据 |
| live exe | `E:/MXD/BeiDou-Client-xy/MapleStory.exe`，2026-11-25 17:12，SHA256 `2514950e52b5031d7d6a9d7f…`（最终构建，含 tooltip 对齐修正；因客户端进程占用，由隔离 OutDir 产物原子覆盖，实时核对 SHA 一致）。locale zh-CN/en-US 的 `equip.breakthrough` 键已同步到 live | 构建证据 |
| DB DDL | `inventoryequipment` / `auctionequipment` 三列已加并核对 COLUMN_TYPE/DEFAULT | DB 证据（用户授权） |
| DB 测试数据 | Admin(id=1) 主武器(-11, inventoryitemid=36879) 写入 `limitBreak=500000, addLimitPoint=250000, addLimitNum=1`；期望合成上限=949999（角色 199999 + 750000） | DB 证据（用户授权） |
| **真机发包 / tooltip 截图 / 标题点测** | **未做** —— 需用户启动 s9（当前未运行）+ 客户端，用 Admin 角色登录验收 | **未验收，交用户回归** |

## 6. 用户回归清单（真机）

1. 启动 s9（当前进程未运行，`_restart_qa.bat` 从 target/classes 启动，compile 已刷新 classes）+ 客户端。
2. Admin(id=1) 登录：标题【破功值】段应显示 ≈949999（199999+500000+250000）。
3. 打开装备栏，悬停主武器：应显示「突破上限武器  突破上限 +750000  可突破次数 1」；对比窗（有已装备对比物时）同样显示。
4. 换下/换上主武器：标题破功值应即时变化（换下后回落约 199999，换上恢复 949999）。
5. 通过测试 NPC 9901001 脚本改值：tooltip 与标题应同步刷新（验证脚本 API 链路）。
6. 攻击怪：伤害数值不超过上限；0x3730 抓包值 = 标题值。

## 7. 产物与回滚

- 产物目录：`docs/features/damage-cap-breakthrough-197-192-align-2026-11/`（`README.md` / `PLAN.md` / `notes/analysis-report.md`）。
- 回滚：代码按 git diff 还原；DB 需用户另行授权 `ALTER TABLE … DROP COLUMN`（本轮只加列不删列，DEFAULT 0 对旧数据是透明的）。测试数据可用脚本 9901001「清除武器突破值」或直接 SQL 置 0。
- 临时调试日志：无（仅上线级 WARN/INFO）。

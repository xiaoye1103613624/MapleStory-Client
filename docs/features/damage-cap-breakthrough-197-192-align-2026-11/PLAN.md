# 武器级突破上限移植（方案 C 混合）Plan — 2026-11-25

> 用户 2026-11-25 16:32 明确选择 **(b) 坚持要武器级突破属性**；方案 C = 197 武器级数值 + 复用 192/s9 已打通的 0x3730 通道。
> 状态：**Plan 待用户确认**。未改业务代码、未连库、未真机验收。
> 取证来源：`notes/analysis-report.md`、s9 `Equip.java:60-120`、`ItemFactory.java:60,145-148,161,192-193`、`PacketCreator.java:660-710`、`PlayerLoggedinHandler.java:271-274`、`DamageLinesConfig.java:24-63`；客户端 `ItemParser.cpp:145-173`、`Inventory.h:78`、`Equip.h:75-98`、`EquipTooltip.cpp:1423-1468`、`Damage.h:42-83`；197 `PlayerStats.java:8093-8110`、`PlayerSkillHandler.java:4009-4068`、`Equip.java:68-71,1813-1835`、`ItemConstants.java:1078-1096`、`MapleItemInformationProvider.java:3747-3748,2493-2620`。

## 0. 设计决策（已定）

1. **不引入 197 协议墙**：不用 `LOAD_GAME_INFO(493)` 子命令 22、不用 `LIMITBREAK_EFFECT(834)`、不用 197 的封号逻辑。上限下发统一走 s9 既有 `0x3730`（单 long）。
2. **武器值叠加角色值**：`0x3730` 下发值 = `角色破功值 limitBreak`（192 突破石成长，另一会话在打磨）**+** `武器突破汇总值`（本方案新增）。二者共用同一个 clamp 入口 `Damage.h:effective_cap`，互不冲突。
3. **装备字段追加不平移**：沿用 6 槽 potState/addState 的成熟做法（s9 `PacketCreator` 尾部追加、客户端 `ItemParser.cpp` 按 `recv.length()` 门控读取），旧包不读不影响前段。
4. **数值字段而非 flag**：对齐 197，武器突破 = `long limitBreak`（突破卷累计）+ `long addLimitPoint`（突破石一次性）+ `int addLimitNum`（0/1 防重复），DB 三列；副手武器（-10）取主/副较大者（197 `PlayerStats.java:8100-8106`）。
5. **基础值缺省**：197 读 WZ `info/limitBreak` 默认 999999；s9 WZ 无该字段 → 基础值取 0，由「卷轴累计 + 突破石加成 + 角色破功值」构成；需要原生基础值时再单独移植 WZ 数据（见待决项 D3）。

## 1. 待用户拍板（阻塞项）

- **D1 · DB DDL 授权**：需对 `inventoryequipment` 加 3 列（`limitBreak BIGINT DEFAULT 0`、`addLimitPoint BIGINT DEFAULT 0`、`addLimitNum INT DEFAULT 0`）。按 skill 门禁 17，**无明确授权不做任何 DDL**；仅 SELECT 只读可用。
- **D2 · 并发 sequencing**：另一会话当前正在改 `Equip.h/.cpp`、`ItemParser.cpp`、`UIBreakthroughStone.cpp`、`WaveAShellHandlers.cpp`、`PacketSwitch.cpp` 与 s9 `Character.java`、`PacketCreator.java`（文件 mtime 今日，git diff 未提交）。本方案必碰同一批文件。**请选择**：(a) 等对方提交后我 rebase 再动；(b) 我接管这些文件的合并，先与对方划清改动行段。
- **D3 · 基础 WZ 值 —— 已只读消解（2026-11-25 round1）**：197 `Item.wz`（`server197/wz/Item.wz`，1211 个 img.xml）`grep -ril limitbreak` 命中 **0**；`info/limitBreak` 只存在于读取代码 `MapleItemInformationProvider.java:3748` 且带默认值 999999L，即源码支持该字段但**197 随服务端分发的 XML 数据里根本没写该属性**。s9 WZ 同样没有。结论：**无基础值表可移植**，武器突破值只能由突破卷/极限突破石显式写入；默认 0，符合"没有突破就不显示突破属性"。此项不再阻塞，不需用户拍板。

## 2. 任务分解（D1-D3 确认后一次性实现）

### 批次 1 · 服务端数据层（s9）
1. `db/migration/V1.11.30__add_equip_limitbreak.sql`：3 列 DDL（**仅在 D1 授权后执行**）。
2. `client/inventory/Equip.java`：新增 3 字段 + getter/setter（对齐 197 `Equip.java:68-71,1813-1835`）；`copy()` 补拷（现成模式 `Equip.java:118-155`，研究 R7 曾因漏拷出 bug）。
3. `client/inventory/ItemFactory.java`：`INSERT_INVENTORY_EQUIPMENT` 占位符 35→38，`:145-148` 装载段读 3 列，`:161-193` 填充段写 3 列。
4. `AuctionService.java`：拍卖装备落库/读取的同构补列（现成 6 槽模式 `:275,572-574,614-616,726`），避免拍卖取出后突破值丢失。

### 批次 2 · 服务端发包 + 上限汇总
5. `util/PacketCreator.java` `addItemInfo` 尾段追加 3 字段：`writeLong(limitBreak) + writeLong(addLimitPoint) + writeInt(addLimitNum)`，追加在 potState/addState 之后（与客户端门控对齐）。
6. 新增上限汇总方法（建议 `Character.computeEffectiveDamageCap()`）：主武器(-11)/副手(-10) 汇总 `基础值 + limitBreak + addLimitPoint`，副手取大，叠加 `this.limitBreak`（角色破功值），clamp 到 `[0, MAX_LIMIT_BREAK]`（s9 `Character.java:2797-2801` 口径）。
7. 重算触发点：登录（`PlayerLoggedinHandler.java:271-274`）、`setLimitBreak/gainLimitBreak`（`Character.java:2797-2826`）、**换装后**（装备变更 handler 追加 `syncLimitBreak()`，补 197 实时性）。统一走 `PacketCreator.limitBreakSync(long)`。

### 批次 3 · 客户端解析 + 显示
8. `Character/Inventory/Equip.h/.cpp`：新增 `limitBreak/addLimitPoint/addLimitNum` 成员 + getter；`add_equip` 签名追加 3 个默认参数（现成模式 `Equip.h:42-43`）。
9. `Character/Inventory/Inventory.h:78` / `.cpp:147`：`add_equip` 签名同步追加。
10. `Net/Handlers/Helpers/ItemParser.cpp:145-173`：在 potState/addState 之后按 `recv.length() >= 13` 门控读 3 字段（long+long+int），传入 `add_equip`；旧包不读保持 0。
11. `IO/Components/EquipTooltip.cpp`：在「可升级次数/金锤子」之后、潜能行之前显示：
    - `突破上限武器`（当 `limitBreak>0 || addLimitPoint>0` 或道具标记为突破武器时）
    - `突破上限 +N`（= limitBreak + addLimitPoint）、`可突破次数 M`（= addLimitNum==1 ? 1 : 0，或按 197 的余量公式）
    - 主窗 `:1270` 与对比窗 `:851` 两处都要改（现成 hammers 双写模式）。
12. `locale/zh-CN.ini` / `en-US.ini`：新增 `equip.breakthrough.*` 文案（现成 `breakthrough.no_stone` 在 `zh-CN.ini:1405`）。

### 批次 4 · 验证 + 产物
13. 服务端 `mvn -o -pl gms-server -am compile`（JDK 21，参照 `damage-calc-cap-parity-2026-11/evidence/s9_maven_compile.txt`）；客户端 `tools/build_smoke.bat` 全量 Rebuild（EnumMap/构造签名变更必须整工程重建）。
14. opcode 门禁 `tools/gen_opcode_matrix.py --check`（本方案不新增 opcode，仍跑一遍确认无回归）。
15. 钳制不变量自检：构造「无突破字段旧包」「有突破字段新包」两种 ItemParser 输入，验证尾部不错位（参考 `docs/features/damage-calc-cap-parity-2026-11/evidence/attack_layout_*.txt` 的对拍风格）。
16. 归档：`docs/features/damage-cap-breakthrough-197-192-align-2026-11/README.md`（最终实现逻辑）+ `evidence/`（构建日志、DDL 脚本、对拍结果），更新本文状态为已闭环。

## 3. 验证门禁 / Definition of Done

- [ ] D1 DDL 已获用户明确授权后再执行；未授权时**只写代码与迁移脚本，不执行 DDL**。
- [ ] 三端同版本构建：客户端 Rebuild 0 error；s9 `mvn compile/package` 0 error；live exe/jar SHA 实时核对（禁止拿旧部署声明充数）。
- [ ] 装备包尾新字段与主/副武器汇总后，`0x3730` 下发值与 `Damage.h:effective_cap` 的 clamp 一致；攻击包字节布局对拍无错位。
- [ ] Tooltip 双处（主窗/对比窗）显示突破属性；无突破装备不显示（不产生误导性 0 行）。
- [ ] 换装后上限即时刷新（补 197 实时性，消除 s9 仅登录/突破石下发的缺口）。
- [ ] 192 突破石成长与武器突破叠加正确（两条链路共存、互不覆盖）。
- [ ] 临时调试日志清理；仅保留上线级节点日志（skill 门禁 15）。
- [ ] **真机发包/点测未做则如实声明「未验收」**，产物写明交用户回归清单。

## 4. 风险与回滚

- **并发冲突**（D2）：与另一会话同文件改动，必须先划清行段或等其提交后 rebase；否则会互相覆盖。
- **存档兼容**：3 列 DEFAULT 0，旧装备读出 0 → 不显示突破属性、上限不受影响；迁移只加列不删列，可回滚（DROP COLUMN 需另行授权）。
- **双通道叠加语义**：若角色破功值 199999 + 武器突破值，起始上限仍可能偏低；需在 D3 后与用户确认目标数值量级（197 基线 2e11 vs s9 天花板 2.1e9）。
- **协议墙规避**：坚持只用 s9 0x3730，绝不在客户端引入 197 的 `LOAD_GAME_INFO(493)` 或 opcode 834，避免 opcode 加密与版本解析崩溃。

## 5. 明确不做

- 不移植 197 的 `DamageParse` 封号逻辑（超上限 autoban）；当前端沿用 s9 宽松反外挂。
- 不移植 197 的突破卷 26140xx / 极限突破石 2614082 流转（那是"如何获得突破值"，本方案只接"突破值如何参与上限"）；若后续要做属另一 initiative。
- 不修改 `Damage.h` 的 clamp 语义（仍 `min(配置 cap, 破功值, 2^53)`），只在 0x3730 下发值里合成武器突破。

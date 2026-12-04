# 神秘之力 / 奥术之力系统 全量补全 · 详细开发文档（PLAN-FULL-FORCE）

> 日期：2026-12-02（Asia/Shanghai）
> 性质：**READ-ONLY 深挖 + 详细开发文档**。本轮**零文件修改**（唯一新增＝本文件）；**真机未验**。
> 决策来源：用户拍板「全量补全神秘之力 / 奥术之力系统」。按新准则：先全量证据（IDA / 197 源码 / 282 资源 / 文档）→ 详细开发文档，再实现；本轮只出文档。
> 方法门禁：`xiaoye-maple-story-dev` 门禁 1/5/8/17/18/19（先证据后文档后实现、WZ 走 orange-wz MCP、DDL 须授权、IMG 为权威来源、截图仅备选）+ AGENTS.md §1/§3.1（orange-wz 优先、跨 key 转换硬门禁）。
> 配套：同目录 `PLAN-ARCANE.md`（ArcEquip UI 移植，389 行）、`RESEARCH-PLAN.md`、`IMPLEMENT-ARCANE.md`（并发已落地的徽章栏扩展）。

---

## 0. 一句话结论（先给结果，再给证据）

1. **官方 192/TMS 没有「神秘徽章宝珠」这个命名或系统**（192 全 UI/String/IDA 0 命中，`RESEARCH-PLAN.md:20-23`、`PLAN-ARCANE.md:14`）。官方真实存在的是 **Arcane Force（秘法符文，号段 1712000-1712006）** 与 **Authentic Force（真實符文，号段 1713000-1713005 + 1714000-1714001 豪華真實符文）** 两套**装备实例级**系统。本端要照做的是 **197 源码 + 282 资源这套 ARC/AUT**，不是照「MysticBadge」这个名字。
2. **根因级差距**：197 的 ARC/AUT 是**穿在身上的符文装备实例自带的 level/exp**（`Equip.getArcLevel/getArcExp/getAutLevel/getAutExp`），升级＝扣金币 + 消耗 EXP/同 ID 符文，属性由 `recalcArcStat/recalcAutStat` 按职业重算；本端 s9 是**角色级 4 个 int 缓存**（`ArcaneForceService` 的 `ARCANE_FORCE/AUTHENTIC_FORCE/ARCANE_LEVEL/AUTHENTIC_LEVEL`），`levelUpForce`（`:177-194`）只做固定 `+10/+100`、**无装备、无 slot、无金币、无 EXP、无消耗道具**。这是**数据模型错误**，不是数值偏差。
3. **三阶段全貌**：① 神秘之力 ARC＝2016-07 五转 V 矩阵 / Arcane River 引入，7 个符文（1712000-06），满级 20，EXP 公式 `l²+11`，金币按 itemID+level 查表（7 段数组，单段 19 项）；② 奥术之力 AUT＝2023-07-13 NEW AGE 六转（260 级）/ Grand Authentic 引入，8 个符文（1713000-05 + 1714000-01），满级 11，EXP 公式 `9l²+20l`，金币按 itemID 查表（3 段数组，单段 10 项）；③ 六转 Grand Authentic＝AUT 的高阶形态（282 `Tms282GrandAuthenticSymbols` 类管理，1714000/1714001 豪華真實符文）。**任务书「2020 NEO」作为 ARC/AUT 引入点不成立**，NEO 是 V Matrix 强化期，见 §1.1 版本史证据。
4. **本端已有的是「半套 UI + 私有骨架协议」**：`UIForce.{h,cpp}` 只用两块 `backgrnd` + 通用壳按钮（`UIForce.cpp:60-83/108-131`）；`UIForceState.h:23-32` 6 字段（4 真值 + unlockMask/gate）；`ForcePackets.h:23-62` mode 0..9 私有协议；`ForceHandler.java:66-95` 只认 mode 0/1/2/3/4..9（解锁是徽章扩展，非 ARC/AUT 原生）；`ArcaneForceProvider.canEnterMap`（`:51-56`）有入口但**无调用点**。
5. **资源硬缺口（逐文件实证）**：本端 `Data/Character/ArcaneForce/` 有 7 个 img（01712000-06.img）、`Data/Character/AuthenticForce/` **只有 3 个**（01713000-02.img）——**缺 1713003/1713004/1713005/1714000/1714001 共 5 个图标**；15 个道具的 String name/desc 未逐条入库（`tms282_vs_live_NOTPORTED_20261201.csv` 仅抽样命中 1713005）。导入必须走 §3 跨 key 流水线，禁止裸拷。
6. **本轮取证局限（如实声明）**：orange-wz MCP 本会话工具表未暴露（`ops_discover_tools` 无匹配；HTTP 10012 返回 400＝服务在跑但未握手），故 15 道具的 **desc 明文**与 **Equip 图标 canvas 节点级细节**未能由本 agent 独立逐节点读回；`name` 明文由 282 TSV（简/繁双份）取证，`desc` 的 WZ 节点路径给出但内容标"待 orange-wz 连上后补读"。282 服务端类 `Tms282GrandAuthenticSymbols` 在 `TMS282.5_Server.rar`（834MB）内、本机无解压工具（unrar/7z 均无）→ 该类源码标"未逐字复核"，仅按任务书给定类名+282 客户端资源佐证。

---

## 1. 权威系统全貌（197 源码 + 282 资源 + 版本史，逐条取证）

### 1.1 官方版本史（web 交叉验证，纠偏任务书锚点）

| 阶段 | 时间 | 引入内容 | 与本系统关系 | 证据 |
| --- | --- | --- | --- | --- |
| 五转 V 矩阵 / Arcane River | **2016-07** | Arcane Force(ARC)、秘法符文装备 | **ARC 引入点** | [동아 2023 报道](https://bizn.donga.com/news/article/all/20230612/119729395/2)：「2016년 7월 5차 전직 이후 7년 만에 6차」；[RekoWiki](https://newkomica-kari.fandom.com/zh-tw/wiki/%E6%A5%93%E4%B9%8B%E8%B0%B7?oldid=57381#3)：奥术之河每图指定 ARC 量，未达减伤 |
| NEO | 2020 | V Matrix 强化 / BoD 等改版 | **非 ARC/AUT 引入点**（纠偏） | 上述韩/中资料均无 2020 作为 ARC/AUT 起点；任务书此锚点不成立，按证据不采纳 |
| NEW AGE 六转 / HEXA | **2023-07-13** | 六转（260 级）、Authentic Force(AUT)、Grand Authentic、HEXA Matrix | **AUT + 豪華真實符文引入点** | [namu 六转](https://namu.wiki/w/%EB%A9%94%EC%9D%B4%ED%94%8C%EC%8A%A4%ED%86%A0%EB%A6%AC/6%EC%B0%A8%20%EC%A0%84%EC%A7%81)：「260레벨…어센틱포스를 사용하는 그란디스…세르니움」；[HEXA 매트릭스](https://namu.wiki/w/HEXA%20%EB%A7%A4%ED%8A%B8%EB%A6%AD%EC%8A%A4)：2023-07-13 NEW AGE 导入 |

> 术语对照（避免实现时串味）：197 源码中文注释把 `arc` 叫「神秘之力」、`aut` 叫「奥术之力」；282 TMS 繁中把 `1712xxx` 叫「秘法符文 ArcaneForce」、`1713xxx/1714xxx` 叫「真實符文 AuthenticForce」。**号段是唯一权威**：`1712=ArcaneForce`、`1713=AuthenticForce`（`ItemConstants.java:757-763` 的 `isAuthenticForce` 仅判 `itemId/1000==1713`，**1714 不在其内**——这是 197 与 282 的版本差，见 §7.3 风险 R1）。

### 1.2 号段判定（197 源码逐行）

`E:/download/冒险岛TMS280/197/2026-05-16服务端带源码/server197/src/constants/ItemConstants.java`：

| 行号 | 方法 | 判定式 | 覆盖 ID |
| --- | --- | --- | --- |
| `:757-759` | `isArcaneForce(int)` | `itemId / 1000 == 1712` | 1712000-1712999（实际用到 1712000-06） |
| `:761-763` | `isAuthenticForce(int)` | `itemId / 1000 == 1713` | 1713000-1713999（197 实际 1713000-02；282 扩到 1713005） |

> 注意：197 的 `isAuthenticForce` **不识别 1714xxx**（豪華真實符文，282 六转新增）。实现全量版时必须扩展判定为 `itemId/1000 == 1713 || itemId/1000 == 1714`，否则 1714000/1714001 无法升级——这是"照 197 做"会漏的点，按 282 资源补。

### 1.3 15 个宝珠道具 ID 清单（282 TSV 明文 + 节点路径）

来源：`E:/MXD/BeiDou-Client-xy/tms282_ids_full_20261201.tsv`（繁体）与 `..._simplified.tsv`（简体），字段：`类别 子类 ID 名称 来源节点`。

| # | ID | 简体 name | 繁体 name | 系统 | 来源节点（String_000.wz 内） | 本端图标 img | 图标缺口 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 1712000 | 秘法符文 | 祕法符文 | ARC | `Eqp.img/Eqp/ArcaneForce/1712000/name` | `Data/Character/ArcaneForce/01712000.img` ✅ | — |
| 2 | 1712001 | 秘法符文：消逝的旅途 | 祕法符文：消逝的旅途 | ARC | `.../1712001/name` | `01712001.img` ✅ | — |
| 3 | 1712002 | 秘法符文：啾啾艾尔兰 | 祕法符文：啾啾艾爾蘭 | ARC | `.../1712002/name` | `01712002.img` ✅ | — |
| 4 | 1712003 | 秘法符文：拉契尔恩 | 祕法符文：拉契爾恩 | ARC | `.../1712003/name` | `01712003.img` ✅ | — |
| 5 | 1712004 | 秘法符文：阿尔卡娜 | 祕法符文：阿爾卡娜 | ARC | `.../1712004/name` | `01712004.img` ✅ | — |
| 6 | 1712005 | 秘法符文：魔菈斯 | 祕法符文：魔菈斯 | ARC | `.../1712005/name` | `01712005.img` ✅ | — |
| 7 | 1712006 | 秘法符文：艾斯佩拉 | 祕法符文：艾斯佩拉 | ARC | `.../1712006/name` | `01712006.img` ✅ | — |
| 8 | 1713000 | 真实符文：赛尔尼温 | 真實符文：賽爾尼溫 | AUT | `Eqp.img/Eqp/AuthenticForce/1713000/name` | `Data/Character/AuthenticForce/01713000.img` ✅ | — |
| 9 | 1713001 | 真实符文：阿尔克斯 | 真實符文：阿爾克斯 | AUT | `.../1713001/name` | `01713001.img` ✅ | — |
| 10 | 1713002 | 真实符文：奥迪温 | 真實符文：奧迪溫 | AUT | `.../1713002/name` | `01713002.img` ✅ | — |
| 11 | 1713003 | 真实符文：桃源境 | 真實符文：桃源境 | AUT | `.../1713003/name` | ❌ 无 | **缺** |
| 12 | 1713004 | 真实符文：阿尔特利亚 | 真實符文：阿爾特利亞 | AUT | `.../1713004/name` | ❌ 无 | **缺** |
| 13 | 1713005 | 真实符文：卡尔西温 | 真實符文：卡爾西溫 | AUT | `.../1713005/name` | ❌ 无 | **缺**（NOTPORTED.csv 抽样命中） |
| 14 | 1714000 | 豪华真实符文：塔拉哈特 | 豪華真實符文：塔拉哈特 | AUT·六转 | `.../1714000/name` | ❌ 无 | **缺** |
| 15 | 1714001 | 豪华真实符文：基尔德拉 | 豪華真實符文：基爾德拉 | AUT·六转 | `.../1714001/name` | ❌ 无 | **缺** |

- **desc 明文**：节点路径为 `Eqp.img/Eqp/{ArcaneForce|AuthenticForce}/{id}/desc`（与 name 同目录），282 TSV 未收录 desc 文本 → **本轮未逐字取到 desc 明文**，标"待 orange-wz 连上后 `get_node_detail` 补读"，禁止用 name 冒充 desc。
- **282 图标源**：`E:/download/TMS282.5/282/Data/Character/ArcaneForce/ArcaneForce_000.wz`（含 `_Canvas` 目录）、`.../AuthenticForce/AuthenticForce_000.wz`；本端已落地的是散装 `017xxxxx.img`（由 wz 拆出的单件）。
- **Equip 道具本体图标**：282 `Data/Item/Item_000.wz` 下 `Eqp.img/Eqp/{ArcaneForce|AuthenticForce}/{id}`；本端 `Data/Item/` 无 `Eqp.img`/`Item_000.wz` 结构（只有 Cash/Consume/Etc/Install/Pet/Special 目录）→ **道具栏图标/tooltip 本体也缺**，需按 §3 一并导入。

### 1.4 升级费用表（197 `ItemConstants.java:2693-2759`，逐 level 全量）

#### 1.4.1 ARC 升级 EXP 公式（`:2693-2695`）

```
getArcUplevelNeedExp(level, type) = (level*level + level*14) * (type/2 + 1)
```
另 `:2753-2755` 有单参重载 `getArcUplevelNeedExp(arcLevel) = arcLevel*arcLevel + 11`（handler 实际用的是这个单参版，见 `:1070/:1085/:1106/:1145`）。

#### 1.4.2 ARC 升级金币表 `getArcUplevelNeedMeso(arcLevel, itemID)`（`:2697-2727`，`meso[arcLevel-1]`）

| itemID | Lv1 | Lv2 | Lv3 | Lv4 | Lv5 | Lv6 | Lv7 | Lv8 | Lv9 | Lv10 | Lv11..Lv19（等差数列，公差见注） |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1712001 | 7,070,000 | 11,030,000 | 14,990,000 | 18,950,000 | 22,910,000 | 26,870,000 | 30,830,000 | 34,790,000 | 38,750,000 | 42,710,000 | 公差 3,960,000 → Lv19=78,350,000 |
| 1712002 | 10,840,000 | 15,460,000 | 20,080,000 | 24,700,000 | 29,320,000 | 33,940,000 | 38,560,000 | 43,180,000 | 47,800,000 | 52,420,000 | 公差 4,620,000 → Lv19=94,000,000 |
| 1712003 | 14,610,000 | 19,890,000 | 25,170,000 | 30,450,000 | 35,730,000 | 41,010,000 | 46,290,000 | 51,570,000 | 56,850,000 | 62,130,000 | 公差 5,280,000 → Lv19=109,650,000 |
| 1712004 | 17,136,000 | 23,076,000 | 29,016,000 | 34,956,000 | 40,896,000 | 46,836,000 | 52,776,000 | 58,716,000 | 64,656,000 | 70,596,000 | 公差 5,940,000 → Lv19=124,056,000 |
| 1712005 | 17,136,000 | 23,076,000 | 29,016,000 | 34,956,000 | 40,896,000 | 46,836,000 | 52,776,000 | 58,716,000 | 64,656,000 | 70,596,000 | 同 1712004 → Lv19=124,056,000 |
| 1712006 | 17,136,000 | 23,076,000 | 29,016,000 | 34,956,000 | 40,896,000 | 46,836,000 | 52,776,000 | 58,716,000 | 64,656,000 | 70,596,000 | 同 1712004 → Lv19=124,056,000 |
| default（含 1712000） | — | — | — | — | — | — | — | — | — | — | 恒 `10,000,000`（`:2723-2725`） |

> 完整 19 项数组原文在 `ItemConstants.java:2700/2704/2708/2712/2716/2720`，实现时**逐项照抄常量数组**，不要按公差反推（首项/末项已核对，中间项等差）。

#### 1.4.3 AUT 升级 EXP 与金币（`:2729-2747`、`:2757-2759`）

```
getAutUplevelNeedExp(autLevel) = 9*autLevel² + 20*autLevel   (:2757-2759)
getAutUplevelNeedMeso(aucLevel, itemID) = meso[aucLevel-1]   (:2729-2747)
```

| itemID | Lv1 | Lv2 | Lv3 | Lv4 | Lv5 | Lv6 | Lv7 | Lv8 | Lv9 | Lv10 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1713000 | 36,500,000 | 91,200,000 | 160,700,000 | 241,700,000 | 331,500,000 | 426,200,000 | 522,900,000 | 618,200,000 | 709,000,000 | 792,000,000 |
| 1713001 | 41,700,000 | 104,800,000 | 186,100,000 | 282,200,000 | 390,000,000 | 506,100,000 | 627,400,000 | 750,700,000 | 872,600,000 | 990,000,000 |
| 1713002 | 46,900,000 | 118,500,000 | 211,500,000 | 322,500,000 | 448,500,000 | 586,000,000 | 732,000,000 | 883,200,000 | 1,036,200,000 | 1,188,000,000 |
| default（含 1713003+ 与全部 1714xxx） | — | — | — | — | — | — | — | — | — | 恒 `10,000,000`（`:2743-2745`） |

> **版本差警示**：197 的 AUT 金币表只覆盖 1713000-02；282 的 1713003-05、1714000-01 在 197 里走 default 10,000,000。全量补全时这 5 个 ID 的真实费用**197 源码无表**，需从 282 服务端（`Tms282GrandAuthenticSymbols` / rar 内）补——本轮未解压，标"待补证据"，不可拍脑袋填数。

### 1.5 行为逻辑：三个 action（197 `ItemScrollHandler.java`，逐动作）

**AUT `UserAuthenticForceRequest`（`:930-1056`，C2S opcode `AUTHENTIC_FORCE_OPERATION=630`）**

| action | 载荷 | 行为 | 消耗 |
| --- | --- | --- | --- |
| 0 | `src,dst`（int,int） | **融合**：取 EQUIP 栏 `src` 符文，喂给 EQUIPPED 槽 -1703..-1700 的同 ID、AutLv<11、AutExp<maxExp 的符文；`tolexp=Σ(getAutUplevelNeedExp(1..autLevel-1))+autExp`，`equip.setAutExp(tolexp+autExp2)` | **消耗 1 个 src 符文**（`:964 removeFromSlot`） |
| 1 | `dst`（int） | **金币升级**：`needMeso=getAutUplevelNeedMeso(autLv,itemID)`，金币不足提示并中止；`autExp>=getAutUplevelNeedExp(autLv)` 才能升；`gainAutLevel(1)` + `gainAutExp(-needExp)` + `recalcAutStat(job)` + `gainMeso(-needMeso)` + `forceUpdateItem` | **消耗金币**（`:1002 gainMeso(-needMeso,false)`）+ 消耗 EXP 存量 |
| 2 | `itemId,ARCUpgradeCount,EquipCount` | **批量喂符文**：找 EQUIPPED -1703..-1700 中 AutLv<11 且 exp 未满符文，遍历 EQUIP 栏 `listById(itemId)` 中 `AutLevel==1 && AutExp==1` 的符文，每个 +1 exp（封顶 maxExp），最多 EquipCount 个 | **消耗 N 个同 ID 1级符文**（`:1041 removeFromSlot`） |

- 满级 11（`:947/:1019`）；管理全满 `ServerConfig.GM_AUT_MAXLEVEL`（`:989-998`）。
- 装备槽位：**-1700..-1703**（4 个 AUT 装备位），对应 1703=-1700 起（`:945 for n=-1703..-1700`）。

**ARC `UserArcaneForceRequest`（`:1058-1188`，C2S opcode `BADGE_OPERATION=629`）**

| action | 载荷 | 行为 | 消耗 |
| --- | --- | --- | --- |
| 0 | `src,dst` | 融合：同 AUT-0，槽位 **-1600..-1605（6 个 ARC 装备位）**，满级 20，EXP 公式单参 `l²+11` | **消耗 1 个 src 符文**（`:1092`） |
| 1 | `dst` | 金币升级：`needMeso=getArcUplevelNeedMeso(arcLv,itemID)`，`arcExp>=getArcUplevelNeedExp(arcLv)`；`gainArcLevel(1)`+`gainArcExp(-needExp)`+`recalcArcStat(job)`+`gainMeso(-needMeso,true)`（注意第二参 true＝不显示飘字，AUT 是 false） | **消耗金币**（`:1129`）+ EXP 存量 |
| 2 | `itemId,ARCUpgradeCount,EquipCount` | 批量喂符文，同 AUT-2，槽 -1600..-1605 | **消耗 N 个 1级符文**（`:1165`） |

- 满级 20；管理全满 `ServerConfig.GM_ARC_MAXLEVEL`（`:1116-1125`）。
- 未知 action → `dropMessage("[神秘徽章] 未知的操作码")` + `updatePlayerStats`（`:1179-1186`）。

**初始化**：装备 ARC/AUT 符文时 `MapleInventoryManipulator.java:77-82` 调 `setNewArcInfo(job)` / `setNewAutInfo(job)`；`Equip.java:1401-1404` 的 `setNewAutInfo` 设 `autLevel=1, autExp=1` 并 `recalcAutStat`；`setNewArcInfo` 在 `Equip.java:1354`（同口径）。由 `ServerConfig.CUSTOM_AUT_ARC` 开关控制是否启用（`:77/:80`、`MapleCharacter.java:1331-1337`）。

### 1.6 属性重算公式（197 `Equip.java:1360-1434`）

| 系统 | 力值 | 主属性（按职业分支） | 特殊职业 |
| --- | --- | --- | --- |
| ARC `recalcArcStat` | `arc = 10*(ArcLevel+2)`（`:1361-1362`） | `n=ArcLevel+2`；branch1 str/2 int/3 dex/4 luk 各 `100*n`；branch5 奇袭/冲锋队长/火炮/隐月/影魂 str，其余 dex（`:1372-1397`） | 恶魔复仇者 `hp=2100*n/10`；尖兵 str/dex/luk 各 `48*n`（`:1363-1370`） |
| AUT `recalcAutStat` | `aut = 10*autLevel`（`:1408-1409`） | `n=autLevel`；branch1..4 各 `300+200*n`（`:1419-1434`） | 恶魔复仇者 `hp=(6300+4200*n)/10`；尖兵 `144+96*n`（`:1410-1417`） |

`PlayerStats.java:532-556` 汇总：ARC → `this.arc += equip.getArc()` 且 `this.arcX += equip.getArc()`（**双加**，`:535/:544`），AUT → `this.aut += equip.getAut()`（`:547`）；两者都累加 str/dex/int/luk/watk/matk/wdef 与 `localmaxhp += hp*10`。

### 1.7 封包与 opcode（197，逐行）

| 方向 | opcode | 值 | 构造/分发 |
| --- | --- | --- | --- |
| S→C | `UPDATE_ARCANE_FORCE` | **2202**（`SendPacketOpcode.java:90`） | `MaplePacketCreator.UpdateArcaneForce(boolean Strengthen,int dst)`（`:5788-5797`）：writeShort(2202) + writeInt(Strengthen?1:0) + writeInt(0) + **if Strengthen writeInt(dst)** |
| S→C | `UPDATE_AUTHENTIC_FORCE` | **2203**（`SendPacketOpcode.java:475`） | `UpdateAuthenticForce(int action,int dst)`（`:5799-5808`）：writeShort(2203) + writeInt(action) + writeInt(0) + **if action==1 writeInt(dst)** |
| C→S | `BADGE_OPERATION` | **629**（`RecvPacketOpcode.java:58`） | `ClientPacket.java:313-316` → `UserArcaneForceRequest` |
| C→S | `AUTHENTIC_FORCE_OPERATION` | **630**（`RecvPacketOpcode.java:291`） | `ClientPacket.java:317-320` → `UserAuthenticForceRequest` |

> **与本端完全不同**：本端私有 `FORCE_ACTION=0x3780=14208` / `FORCE_INFO=0x3781`，字段是 4+2 int 快照，**不是 197 的 action/dst 协议**。全量补全必须二选一：A) 保留私有协议但把 mode 语义改成 197 的装备级 action（新增 src/dst/itemId 载荷）；B) 新增 197 原样 opcode（629/630/2202/2203）双栈并存。建议 A（改动面小、旧客户端兼容），见 §8 待决 D1。

### 1.8 地图 / 任务门槛规则

| 维度 | 197/282 权威 | 本端现状 |
| --- | --- | --- |
| ARC 地图门槛 | 奥术之河每图有指定 ARC 需求，**未达按差额减伤、超出增伤上限 1.5 倍**；BOSS 也有 ARC 需求（[RekoWiki](https://newkomica-kari.fandom.com/zh-tw/wiki/%E6%A5%93%E4%B9%8B%E8%B0%B7?oldid=57381#3)）。197 src 全库 grep `arcForce/requiredArc/needArc`＝0 命中 → **门槛计算不在 197 开源 server 内**（在客户端或闭源地图配置），本端无表可照抄 | `ArcaneForceProvider.canEnterMap(cid,requiredForce)`（`:51-56`）有布尔入口但**无调用点**（类注释 `:13-14` 明写未接） |
| AUT 门槛 | 260 级可获得（六转），AUT 差额按数值减伤（非比例）；1714 豪華 AUT 属 Grand Authentic 六转高阶 | 本端 `mysticLevelGate=200`（参考图口径），**与官方 260 不符**（本端 200 是徽章槽扩展门槛，非 AUT 获取门槛） |
| 配置开关 | `ArcaneForceConfigGroup.java:16-18` 三项：`arc`（每次升级加的神秘之力）/`attribute`（额外属性）/`admin.full`（GM一键满级复选框）；`ServerConfig.CUSTOM_AUT_ARC` 控制 ARC/AUT 装备初始化 | 本端 `ArcaneForceService.java:55-59` 登记 3 常量（10/100/true），`admin.full` **未实现**（类注释 `:29`） |

> **重要定性**：本端「200 级门槛 + 6 槽解锁」是 `PLAN-ARCANE` 按**参考图**设计的**徽章栏扩展**，**官方并无此系统**；与本任务的「ARC/AUT 系统全量补全」是两条线，不能混为一谈。官方 AUT 获取门槛是 260 级。

---

## 2. 本端差距表（逐 file:line，分五层）

> 图例：**已有**＝功能在且语义对；**空壳**＝代码在但语义假/无调用点/无数据；**缺**＝完全不存在。
> 权威参照＝§1 的 197 源码 + 282 资源。本端路径：客户端 `E:/project/MapleStory-Client`，服务端 `E:/project/BeiDou-Server_s9/gms-server`。

### 2.1 客户端 UI 层

| 文件:行号 | 197/282 权威应有 | 本端现状 | 判定 | 补全目标 |
| --- | --- | --- | --- | --- |
| `IO/UITypes/UIForce.h:46-51` | 3 个 action（融合/金币升级/批量喂符文）× 2 系统，按钮需显示消耗金币/EXP/符文数 | 只有 `BtClose/BtUpgradeArcane/BtUpgradeAuthentic` 三钮（mode1/2，无 src/dst） | **空壳** | 升级钮改为打开"符文升级子面板"，显示 itemID/当前 lv/exp/所需 meso/所需 exp，发 197 语义 action |
| `UIForce.h:53-64` | 6 ARC 槽 + 4 AUT 槽各自 lv/exp | 只有 `arc_bg/aut_bg` 两背景 + 4 个 Text | **空壳** | 增 per-slot 状态数组（itemId/lv/exp/needMeso/needExp）与字带渲染 |
| `UIForce.cpp:50-89` | ArcEquip/AutEquip 全套节点（box/disablebox/guage/button:enchant/ani/effect_*） | 只加载 `backgrnd`（`:60-65/:75-83`），其它节点未读；`diag_once` 降级 | **空壳** | 按 PLAN-ARCANE §1.11 接齐节点并以装备实例状态驱动 |
| `UIForce.cpp:108-131` | 官方 `button:enchant` 四态 | 找不存在的 `BtUpgradeArcane/BtUpgradeAuthentic`，走 `Basic.img::BtOK` 通用壳 | **缺** | 改用 `button:enchant/{disabled,normal,pressed,mouseOver}/0` |
| `UIForce.cpp:139-141` | 非打开就查询？197 无查询包，状态由装备/升级包回推 | 构造即 `ForceActionPacket::query()` | **空壳** | 保留私有 query 作本端扩展（拉快照），原生 action 另走 |
| `UIForce.cpp:144-152` | 字带 `textUp/textDown` 显示数值 | `Text` 拼 `"神秘之力 N (Lv.M)"`（非像素级） | **空壳** | 至少显示 per-slot lv/exp/消耗；像素级对齐留 PLAN-ARCANE §1.5 |
| `UIForce.cpp:175-192` | action0/1/2 三按钮 | mode1/2 只发 `int mode`（无 itemID/slot） | **缺** | 发包扩字段（见 §2.2） |
| `IO/UITypes/UIForceState.h:23-32` | per-equip lv/exp（6 ARC + 4 AUT） | `ForceInfo` 6 个 int（arcaneForce/authenticForce/arcaneLevel/authenticLevel/unlockMask/gate）＝角色级快照 | **空壳** | 扩字段或新增 `ForceEquipInfo` 结构承载装备级状态 |
| `IO/UITypes/UIMysticBadge.h:103-113` | 徽章栏与 ARC/AUT 符文槽是**不同东西**（官方无徽章栏） | 已按 PLAN-ARCANE 加 `load_arcaneforce_nodes` 等（锁槽机制），复用 ArcEquip 节点 | **已有（但语义错配）** | 保留 6 槽穿戴 UI，但"升级"逻辑必须走 ARC/AUT 装备级，不走 unlockMask |
| `UIMysticBadge.cpp:269-275` | — | `bt_enchant` 发 `unlockMysticSlot(slot)`（mode=slot+3） | **空壳** | 若全量补全 ARC/AUT，改发装备级升级 action（slot→itemID+dst） |

### 2.2 协议层

| 文件:行号 | 197/282 权威 | 本端现状 | 判定 | 补全目标 |
| --- | --- | --- | --- | --- |
| `Net/OutPacket.h:376-379` | C2S 629/630，载荷 `int action` + 变长 src/dst/itemId/Counts | `FORCE_ACTION=14208(0x3780)` | **空壳** | 保留 0x3780 但扩载荷；或新增 629/630 双子包（待决 D1） |
| `Net/Packets/ForcePackets.h:23-62` | 3 action × 2 系统，载荷含 itemID/dst/count | `ForceActionPacket(int mode)` 只 `write_int(mode)`（`:57-61`） | **缺** | 增 `upgradeArcaneEquip(dst)` / `upgradeAuthenticEquip(dst)` / `fuse*Equip(src,dst)` / `feed*Runes(itemId,count)`，各按 §1.7 载荷 |
| `Net/PacketSwitch.cpp:509-511,963,1383` | S2C 2202/2203，变长（action + dst） | `FORCE_INFO=0x3781` 单包 6×int | **空壳** | 增 2202/2203 的 handler 或扩 0x3781 载荷携带装备级回执 |
| `Net/Handlers/ForceHandlers.cpp:16-38` | 解析 action/dst，更新对应装备实例 | 按 `available()` 读 4/6 int（`:19-35`），兼容旧服务端 | **已有（骨架）** | 扩 struct + 分发；保留 4/6 int 兼容分支 |

### 2.3 资源层（实测文件级）

| 资源 | 282 权威 | 本端 live | 判定 |
| --- | --- | --- | --- |
| `Data/Character/ArcaneForce/01712000-06.img`（7 个） | 282 `ArcaneForce_000.wz` 拆分件 | 7 个全在（Nov 12 落盘，1.9-2.6KB） | **已有** |
| `Data/Character/AuthenticForce/01713000-02.img`（3 个） | 282 `AuthenticForce_000.wz`（含 1713003-05 + 1714000-01） | **仅 3 个** | **缺 5 个**（1713003/04/05/1714000/01 图标） |
| `Data/String/Eqp.img` 15 道具 name/desc | `String_000.wz/Eqp.img/Eqp/{ArcaneForce,AuthenticForce}/{id}/{name,desc}` | 明文未逐条入（TSV 是旁证，NOTPORTED.csv 仅命中 1713005） | **缺（待 orange-wz 补读 desc 明文）** |
| `Data/Item/Eqp.img`（道具本体图标/tooltip） | 282 `Item_000.wz` 含 15 个 Equip 节点 | 本端 `Data/Item/` 无 Eqp.img/Item_000.wz 结构 | **缺（本体图标）** |
| `Data/UI/UIArcaneForce.img` / `UIAuthenticForce.img` | 282 `UI_*.wz` 对应面板 | 两块 img 均在（PLAN-ARCANE §3.1 真像素已验） | **已有** |

### 2.4 服务端层

| 文件:行号 | 197/282 权威应有 | 本端现状 | 判定 | 补全目标 |
| --- | --- | --- | --- | --- |
| `service/ArcaneForceService.java:54-59` | 3 配置项（arc/attribute/admin.full），且 arc/attribute 是**初始属性**、非升级唯一公式 | 登记 10/100/true，`admin.full` 未实现（`:29`） | **空壳** | 配置改为"升级费用表 source + 属性重算参数"，实现 admin.full |
| `ArcaneForceService.java:70-75` | 装备实例 level/exp（穿在 Equip 上） | 4 个 `Map<Integer,Integer>` 角色级计数器 | **空壳（模型错）** | 改为 per-equip 数据（itemId+slot → lv/exp），或复用 Equip 对象字段 |
| `ArcaneForceService.java:177-194` `levelUpForce` | 按 action 做融合/金币升级/批量喂符文，含消耗 | 仅 `ARCANE_LEVEL.merge(+1)` + `addArcaneForce(+10)` 或 `+100` | **空壳（假公式）** | 按 §1.4/§1.5 重写：查 meso 表 + exp 门槛 + `GainMeso(-)` + 消耗符文 + 属性重算 |
| `net/.../ForceHandler.java:66-95` | 3 action × 2 系统 + 变长载荷 | mode0/1/2/3/4..9（后两种是徽章扩展）；回包 6 int | **空壳** | mode1/2 载荷改传 dst/itemId，新增 action 分派；回包带装备级信息 |
| `combat/provider/ArcaneForceProvider.java:51-56` | 地图进入按 ARC/AUT 门槛校验（差额减伤） | `canEnterMap` 布尔入口无调用点；`provide()` 强制 `List.of()`（`:28-31`） | **空壳** | 在 ChangeMap / 伤害计算处接入；门槛表需另建（197 无源码可抄） |
| `dao/ArcaneForceDAO.java:33-40` ForceRow | 每装备行 lv/exp/金币消耗 | 7 列角色级（force×2 + level×2 + 徽章3） | **空壳** | 新表 character_force_equip（cid/slot/itemId/lv/exp）或扩列 |
| `PlayerLoggedinHandler.java`（IMPLEMENT-ARCANE:32 追加 load） | 登录加载装备级 force | 只 load 角色级 7 列 | **空壳** | 追加装备级 load |

### 2.5 DB 层

| 文件:行号 | 权威需求 | 本端现状 | 判定 |
| --- | --- | --- | --- |
| `V1.11.33__arcane_force.sql:15-20` | 角色 ARC/AUT 两值 | 已建 `character_force(characterid,arcaneForce,authenticForce)` | **已有（基础）** |
| `V1.11.41__arcane_force_level.sql:22-27` | 等级 + 徽章解锁 5 列 | 已落文件（未执行，交 Flyway） | **已有（但未执行）** |
| 需新增 `V1.11.42__arcane_force_equip.sql` | per-equip `arcLevel/arcExp/autLevel/autExp`（6 ARC + 4 AUT 槽） | **缺** | 见 §6 |

---

## 3. 资源导入清单（15 道具 name/desc 明文 + 图标 canvas + 跨 key 流水线）

### 3.1 §3.1 跨 key 硬门禁（AGENTS.md，不可绕过）

**282 源 → 本端 live 是跨 IV / 跨 key 迁移**：282 TMS 用零 IV `AAAAAA==` + 128B `WzAESConstant.DEFAULT_KEY`（AGENTS.md §2 IV 表），本端 xy live 用 GMS `TSPHKw==` + 同 128B key。**禁止** `Copy-Item`/`robocopy`/拖拽/裸 `Move-Item` 塞进 live `Data`；**禁止**只 `create_img_file(target)+copy_paste+save_as` 不做显式转 key。

强制流水线（逐字执行）：
```
load_files(源282路径, key=零IV AAAAAA== + 128B DEFAULT_KEY, exclusive:false)
  → create_img_file / 导出（建议与源同 key，避免跨钥粘贴歧义）
  → copy_paste_nodes / mutate_nodes（按需）
  → save_as 到异于 loaded 根的 staging 路径
  → batch_convert_key(target=GMS TSPHKw== 对应 128B key, verify:true)（独立输出目录）
  → save_as 最终产物（异路径）→ unload_all
  → 关闭客户端 → 原子替换进 live
  → --resource-probe：目标 .img 出现在 UI/Character 根 + 进程不 0xc0000374
```

- **本轮阻塞**：orange-wz MCP 工具表未暴露（`ops_discover_tools` 无匹配；`curl http://127.0.0.1:10012/mcp` 返回 HTTP 400＝服务在跑但未完成 MCP 握手）；按 AGENTS.md「不通跑 `start-mcp.bat`」——该步需宿主/lead 恢复 MCP 注册后由实现方执行，**本 agent 本轮不能独立逐节点读 desc / 导图标**，已在 §0.6 与 §8 明示。
- **历史教训**（AGENTS.md §3.1 StatusBar3）：`change_key(save/verify)` 单独用会 `verified:true` 但目标 IV 解失败；必须 `batch_convert_key + 本端 probe/短启` 双证。

### 3.2 15 道具 name/desc 明文清单

| ID | name（简体，282 TSV） | name 节点 | desc 节点 | desc 明文 |
| --- | --- | --- | --- | --- |
| 1712000 | 秘法符文 | `String_000.wz/Eqp.img/Eqp/ArcaneForce/1712000/name` | 同目录 `/desc` | **待 orange-wz 读取**（TSV 未录） |
| 1712001 | 秘法符文：消逝的旅途 | `.../1712001/name` | `.../1712001/desc` | 待读 |
| 1712002 | 秘法符文：啾啾艾尔兰 | `.../1712002/name` | `.../1712002/desc` | 待读 |
| 1712003 | 秘法符文：拉契尔恩 | `.../1712003/name` | `.../1712003/desc` | 待读 |
| 1712004 | 秘法符文：阿尔卡娜 | `.../1712004/name` | `.../1712004/desc` | 待读 |
| 1712005 | 秘法符文：魔菈斯 | `.../1712005/name` | `.../1712005/desc` | 待读 |
| 1712006 | 秘法符文：艾斯佩拉 | `.../1712006/name` | `.../1712006/desc` | 待读 |
| 1713000 | 真实符文：赛尔尼温 | `.../AuthenticForce/1713000/name` | `.../1713000/desc` | 待读 |
| 1713001 | 真实符文：阿尔克斯 | `.../1713001/name` | `.../1713001/desc` | 待读 |
| 1713002 | 真实符文：奥迪温 | `.../1713002/name` | `.../1713002/desc` | 待读 |
| 1713003 | 真实符文：桃源境 | `.../1713003/name` | `.../1713003/desc` | 待读 |
| 1713004 | 真实符文：阿尔特利亚 | `.../1713004/name` | `.../1713004/desc` | 待读 |
| 1713005 | 真实符文：卡尔西温 | `.../1713005/name` | `.../1713005/desc` | 待读 |
| 1714000 | 豪华真实符文：塔拉哈特 | `.../1714000/name` | `.../1714000/desc` | 待读 |
| 1714001 | 豪华真实符文：基尔德拉 | `.../1714001/name` | `.../1714001/desc` | 待读 |

> name 双份证据：繁体 `tms282_ids_full_20261201.tsv`（「祕法符文」「真實符文」「豪華真實符文」），简体 `..._simplified.tsv`（上表）。desc 未录 TSV → 按 §3.1 恢复 MCP 后逐节点 `get_node_detail` 补读并回填本表，**不得用 name 顶替 desc**。

### 3.3 图标 canvas 路径与导入目标

| 项 | 282 源 | 本端目标 | 缺失 |
| --- | --- | --- | --- |
| ARC 角色图标 | `Data/Character/ArcaneForce/ArcaneForce_000.wz` 内 `01712000..01712006` | `Data/Character/ArcaneForce/0171200N.img`（已在） | 0 |
| AUT 角色图标 | `Data/Character/AuthenticForce/AuthenticForce_000.wz` 内 `01713000..01713005` + `01714000/01714001` | `Data/Character/AuthenticForce/01713NNN.img` / `01714NNN.img` | **5**（1713003-05/1714000-01） |
| 道具本体图标 | `Data/Item/Item_000.wz` → `Eqp.img/Eqp/{ArcaneForce,AuthenticForce}/{id}`（canvas/icon/iconRaw） | `Data/Item/Eqp.img/...`（本端无此结构） | **15**（本体） |
| UI 面板 | `Data/UI/UI_*.wz`（ArcEquip/AutEquip） | `Data/UI/UIArcaneForce.img` / `UIAuthenticForce.img`（已在，真像素） | 0 |

- 图标默认 ARGB4444；`config.ini` 不带 UTF-8 BOM。
- 只改 Item 时须 `analyze_resource_links` 同步 `String` / `Character`（AGENTS.md §2）。
- 备份：改 live 前复制 live 到 staging；`save_as` 始终异路径；原子替换须关客户端。

---

## 4. 客户端实现落点（file:line，逐条可执行）

> 前置：§3.1 MCP 恢复并补齐 5 图标 + 15 name/desc；否则 UI 只能显示占位。

### 4.1 `UIForce.h` / `UIForce.cpp`（符文升级主面板）

| 位置 | 现状 | 改法 |
| --- | --- | --- |
| `UIForce.h:46-51` 按钮枚举 | 3 钮 | 增 `BtUpgradeArcaneRunes` / `BtUpgradeAuthenticRunes`（打开符文升级面板）、`BtFuse*` / `BtFeed*`（若做全 action） |
| `UIForce.h:53-64` 成员 | 2 背景 + 4 Text | 增 `std::array<SlotState,6> arc_slots`、`std::array<SlotState,4> aut_slots`（itemId/lv/exp/needMeso/needExp），`Text cost_text` |
| `UIForce.cpp:50-89` 资源加载 | 仅 backgrnd | 接 `box`/`disablebox`/`button:enchant`/`textUp`/`textDown`；缺件 `diag_once` + 通用壳降级（参照现 `:69-71/:87-89`） |
| `UIForce.cpp:108-131` 按钮 | 通用壳 BtOK | 改官方 `button:enchant` 四态；四态由 `Button::State` 驱动 |
| `UIForce.cpp:144-152` `rebuild_text` | 角色级 2 行 | 改为 per-slot：显示 `符文名 Lv.X (Exp Y/Z) 消耗 N 金币` |
| `UIForce.cpp:175-192` `button_pressed` | mode1/2 | 升级钮发 `ForceActionPacket::upgrade*Equip(dst)`（带装备槽/ItemID），失败 `set_status` 提示金币不足/EXP 不足 |
| `UIForce.cpp:139-141` 构造 query | 打开即查询 | 保留（拉角色级快照），另发装备级查询包（若 D1 选新增结构） |

### 4.2 `UIForceState.h`（数据结构）

| 位置 | 改法 |
| --- | --- |
| `:23-32` `ForceInfo` | 保留 6 字段（兼容旧服务端），**新增** `ForceEquipInfo`（`int itemId; short lv; int exp; long needMeso; int needExp`）与 10 槽集合；或扩 `ForceInfo` 尾部追加（旧 handler 读 16/24B 分支不受影响） |
| `:47-51` `set_info` | 增 `set_equip_info`，独立 seq 供 UI 重建 |

### 4.3 `ForcePackets.h` / `ForceHandlers.cpp`（协议扩字段）

| 位置 | 改法 |
| --- | --- |
| `ForcePackets.h:23-62` | 增：`fuseArcane(src,dst)`（action0+2 int）、`upgradeArcaneEquip(dst)`（action1+1 int）、`feedArcaneRunes(itemId,count)`（action2+3 int）；AUT 对称 3 个。全部写 `int action` 在前，严格按 §1.5 载荷 |
| `ForceHandlers.cpp:16-38` | 扩 struct 解析；保留 `available()` 守卫（旧 16/24B 兼容）；新增 action 回执分支更新装备级状态 |

### 4.4 `UIMysticBadge.{h,cpp}`（徽章栏关联，非升级主体）

| 位置 | 改法 |
| --- | --- |
| `UIMysticBadge.h:103-113` | 保留现有 6 槽/门槛（PLAN-ARCANE 扩展），但把 `BtEnchant` 语义从"解锁槽"改为"打开对应槽的 ARC/AUT 升级面板"或转发升级 action（待决 D2） |
| `UIMysticBadge.cpp:269-275` `button_pressed` | `unlockMysticSlot(slot)` 保留为徽章解锁；若槽上穿的是 ARC/AUT 符文，改走 §4.3 的装备级 action |
| `UIMysticBadge.cpp` `load_arcaneforce_nodes` | 已按 PLAN-ARCANE 接 box/disablebox/guage，复用即可，勿重复导入资源 |

---

## 5. 服务端实现落点（file:line）

> 仓库：`E:/project/BeiDou-Server_s9/gms-server/src/main/java/org/gms`。
> **核心动作**：把"角色级固定 +10/+100"改成"装备实例级 action 驱动 + 查表扣费 + 属性重算"。

### 5.1 `ArcaneForceService.java`

| 位置 | 改法 |
| --- | --- |
| `:54-59` 常量 | `ARC_PER_LEVEL/ATTRIBUTE_PER_LEVEL` 保留为**初始值配置**；新增 `ARC_MESO_TABLE[itemId][19]` / `AUT_MESO_TABLE[itemId][10]`（照抄 §1.4 数组），`ARC_MAX_LEVEL=20` / `AUT_MAX_LEVEL=11` |
| `:70-75` 缓存 | 增 `Map<Integer, EquipForceState> EQUIP_FORCE`（key=角色 id，value=按 slot 存 itemId/lv/exp）；或直接在 `Equip` 对象加字段（需评估存档兼容，待决 D3） |
| `:177-194` `levelUpForce` | **重写**：入参改 `(cid, action, src, dst, itemId, count)`；action1 走 `getArcUplevelNeedMeso(lv,itemId)` + exp 门槛 + `chr.gainMeso(-needMeso)` + `gainArcLevel/gainArcExp` + `Equip.recalcArcStat(job)`；action0/2 消耗符文。保留旧 `levelUpForce(cid,type)` 作兼容壳（内部转固定增量），供旧 mode1/2 零回归 |
| 新增 `getExpNeed(lv,system)` | `l*l+11`（ARC）/ `9*l*l+20*l`（AUT） |
| 新增 `adminFull(cid,system)` | 实现 `GM_ARC_MAXLEVEL`/`GM_AUT_MAXLEVEL`（`:29` 当前未实现） |

### 5.2 `ForceHandler.java`

| 位置 | 改法 |
| --- | --- |
| `:49-55` 模式常量 | 保留 0..9（徽章），**新增** 197 语义载荷解析：mode1 后读 `int dst`（装备槽）；新增 mode10=ARC action0 融合 / 11=ARC action2 喂符文 / 12=AUT action0 / 13=AUT action2（或复用 1/2 的载荷分支，待决 D1） |
| `:66-95` `handlePacket` | 按 `p.available()` 分流：4B=旧 mode；8/16B=带装备级载荷；调用 §5.1 重写方法 |
| `:102-110` `infoPacket` | 保留前 6 int；追加装备级摘要（若 D1 选扩 0x3781） |

### 5.3 `ArcaneForceProvider.java`

| 位置 | 改法 |
| --- | --- |
| `:51-56` `canEnterMap` | 在 `ChangeMapHandler` / 地图进入流程**接入调用点**（当前无调用点）；门槛表从 282/官方取，197 无源码可抄（§1.8） |
| `:28-31` `provide()` | 保持 `List.of()`（不进伤害乘区，正确）；但 ARC/AUT 的**减伤/增伤**在受击计算接入（需 REA/IDA 或 282 源码证据，本轮未取，标预留） |

### 5.4 消耗道具与属性重算（197 对应 API）

| 197 原语 | s9 对应落点 | 说明 |
| --- | --- | --- |
| `MapleInventoryManipulator.removeFromSlot(c,EQUIP,pos,1,...)`（`:964/:1041/:1092/:1165`） | s9 `InventoryManipulator.removeFromSlot(...)`（需 grep 精确签名） | 消耗 src/1级符文 |
| `player.gainMeso(-needMeso,...)`（`:1002/:1129`） | `chr.gainMeso(-needMeso, false)` | **必须**扣金币，当前 `levelUpForce` 完全没扣 |
| `Equip.gainArcLevel/gainArcExp/recalcArcStat`（`:1126-1128`） | s9 `Equip` 同名/等价方法（需 grep 是否存在） | 属性按职业重算；若 s9 Equip 无 arc/exp 字段则需新增 |
| `player.forceUpdateItem(equip)`（`:1003/:1130`） | s9 对应 item update 发包 | 客户端同步图标属性 |

> **前置动作（实现阶段第一步）**：grep s9 `Equip.java` 是否已有 `arcLevel/arcExp/autLevel/autExp` 字段与 `recalcArcStat/recalcAutStat` 方法；若无，这是必须新增的字段层（涉及存档 `ItemLoader` 兼容，待决 D3）。本轮只出文档，未逐行读 s9 Equip（标记为实现前必做）。

### 5.5 FeatureConfig 开关

- 新增 `feature.arcaneForce.enabled` / `feature.arcaneForce.consumeMeso` / `feature.arcaneForce.levelGate`（复用 `mysticLevelGate` 语义），默认按现有配置开启/关闭。
- 高风险玩法可关可回滚（skill 额外原则 4）；`admin.full` 仅 GM。

---

## 6. DB 设计（写 V1.11.42 migration，标需 Flyway，本轮不执行）

### 6.1 现状

- `V1.11.33__arcane_force.sql:15-20`：角色级 2 列（已有）。
- `V1.11.41__arcane_force_level.sql:22-27`：角色级 5 列（等级/解锁，已落文件未执行）。
- **缺**：装备实例级 ARC/AUT 的 lv/exp 存储。

### 6.2 建议新增 `V1.11.42__arcane_force_equip.sql`（**仅文档示例，未创建、未执行**）

```sql
-- 需 Flyway 随部署执行；本轮零文件修改（唯一新增＝PLAN-FULL-FORCE.md）
-- 依赖：V1.11.33 / V1.11.41 已建 character_force
CREATE TABLE IF NOT EXISTS `character_force_equip` (
  `characterid`  INT      NOT NULL COMMENT '角色 ID',
  `slot`         SMALLINT NOT NULL COMMENT '装备槽：ARC -1600..-1605；AUT -1700..-1703（wire 对应）',
  `itemid`       INT      NOT NULL COMMENT '符文道具 ID（1712xxx / 1713xxx / 1714xxx）',
  `force_level`  SMALLINT NOT NULL DEFAULT 1  COMMENT '符文等级：ARC≤20 / AUT≤11',
  `force_exp`    INT      NOT NULL DEFAULT 1  COMMENT '符文当前 EXP（融合/喂符文累积，升级扣减）',
  PRIMARY KEY (`characterid`, `slot`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4
  COMMENT='装备实例级神秘/奥术符文状态（197 ARC/AUT 全量补全；需 Flyway 执行）';
```

> 若选"直接在 Equip 对象加字段 + ItemLoader 存档"（待决 D3），则本表可省，但存档格式变更需迁移旧角色数据（风险更高，不推荐）。

### 6.3 DB 口径（用户 2026-12-02 拍板）

- 业务 SQL 一律落 `gms-server/src/main/resources/db/migration/`，由 Flyway 随部署执行，禁止嵌 java 常量。
- 本 agent **未执行任何 DDL/DML**；测试数据由 lead 用 dbx 改（SQL 摘要脱敏归档 evidence）。
- 门禁 17：未经明确同意禁写库；本轮只读。

---

## 7. 任务分解（有序含依赖）+ 验证门禁 + 风险回滚

### 7.1 任务分解

| # | 任务 | 依赖 | 闭环/预留 | 落点 |
| --- | --- | --- | --- | --- |
| 1 | 恢复 orange-wz MCP（宿主/lead），逐节点补读 15 道具 desc 明文 + 282 图标 canvas 细节 | — | **阻塞前置** | §3.1/§3.2 |
| 2 | 跨 key 导入 5 个缺失 AUT 图标（1713003-05/1714000-01）+ 15 道具本体图标 | 1 | 闭环 | §3.3 |
| 3 | grep s9 `Equip.java` 是否有 arc/aut level/exp 字段与 recalc 方法；评估 D3 | — | 闭环 | §5.4 |
| 4 | 写 V1.11.42 migration（装备级表）+ 交 Flyway（**不执行**） | 3 | 闭环（待授权执行） | §6.2 |
| 5 | 服务端：ArcaneForceService 重写 action + 查表 + 扣费 + 消耗 + 属性重算 + admin.full | 3,4 | 闭环 | §5.1 |
| 6 | 服务端：ForceHandler 扩载荷 + infoPacket 装备级回执 | 5 | 闭环 | §5.2 |
| 7 | 服务端：地图门槛 canEnterMap 调用点接入 + 门槛表 | 5（可选 REA/IDA 证据） | 预留（门槛表来源待 282 源码/REA） | §5.3 |
| 8 | 客户端：ForcePackets 扩 6 个装备级 action 包 | 6 | 闭环 | §4.3 |
| 9 | 客户端：ForceHandlers 扩 struct + 兼容分支 | 8 | 闭环 | §4.3 |
| 10 | 客户端：UIForceState 扩装备级字段 | 9 | 闭环 | §4.2 |
| 11 | 客户端：UIForce 升级面板 + 四态按钮 + 消耗显示 | 2,10 | 闭环 | §4.1 |
| 12 | 客户端：UIMysticBadge BtEnchant 关联/转发 | 11 | 闭环 | §4.4 |
| 13 | 两端编译 + 服务端 class/jar mtime + 重启 + Flyway + resource probe + live SHA | 1-12 | 闭环 | §7.2 |
| 14 | 真机点测（升级/融合/扣费/门槛/tooltip）+ 截图验收 | 13 | **本轮未做** | §7.2 |

### 7.2 验证门禁（逐项可执行）

| 层 | 门禁 | 命令/方法 | 本轮状态 |
| --- | --- | --- | --- |
| 资源 | orange-wz `get_node_detail` 抽样 15 道具 name/desc + 5 新图标 PNG 非空 + `verify_canvas_formats` | 恢复 MCP 后执行 | **阻塞（MCP 未暴露）** |
| 资源跨 key | `batch_convert_key(verify:true)` + `--resource-probe` Character/Item 根含新 img + 短启不 `0xc0000374` | AGENTS.md §3.1 | 待任务 2 |
| 客户端编译 | VS2019/MSBuild 过；`UIForce.obj`/`ForceHandlers.obj`/`UIMysticBadge.obj` 新于 cpp；无 error C | 隔离 OutDir 脚本法（IMPLEMENT-ARCANE:46 已有脚本） | 待任务 13 |
| 服务端编译 | `mvn -pl gms-server -am compile` 过；class/jar mtime 新于源码 | skill 门禁 3 | 待任务 13 |
| 服务端重启 | 重启后 Flyway 成功执行 V1.11.42（日志无 migration error）；DAO 新表可读写 | 部署日志 | 待任务 13 |
| 协议 | mode1/2 旧 4B 包零回归；新载荷 action0/2 双向字段对齐 | ForceHandlers.cpp 字段对齐铁律 | 待任务 13 |
| 真机 | ① ARC 符文装备 20 级、扣费正确；② AUT 11 级；③ 融合/喂符文消耗；④ 地图门槛差额减伤；⑤ 5 新图标 tooltip 正常 | 真机点测 + 截图 | **未验（本轮零实现）** |
| live SHA | 声明"已部署/已修复"前实时核对 live 产物 SHA（登录器会回滚） | 用户记忆偏好 偏好阁-15 | 未部署、未核对 |

### 7.3 风险与回滚

| 风险 | 等级 | 缓解/回滚 |
| --- | --- | --- |
| R1：197 `isAuthenticForce` 不识别 1714xxx（六转豪華符文） | 高 | 扩展判定 `1713||1714`；费用表 1714 段缺证据 → 待 282 rar 解压补，不拍脑袋填 |
| R2：跨 key 导入漏 `batch_convert_key` → 客户端堆损坏 `0xc0000374` | 高 | §3.1 强制流水线 + probe + 短启双证；回滚＝移走坏 img 恢复备份 |
| R3：s9 Equip 无 arc/aut 字段，改存档格式影响老角色 | 高 | 优先新表 character_force_equip（§6.2）而非改 Equip 存档；待决 D3 |
| R4：改 mode1/2 载荷破坏现有徽章栏 mode0/1/2 零回归 | 高 | 保留旧 4B 包兼容分支；新 action 用新 mode 号（10-13），不动 4..9 |
| R5：门槛表无权威来源（197 无源码、282 rar 未解压） | 中 | `canEnterMap` 入口保留、门槛表配置化；无表时默认 0 恒通过（零回归） |
| R6：desc 明文未取，UI 显示占位 | 中 | 恢复 orange-wz 后补读；未补前 name 顶位需 UI 标注"描述待补" |
| R7：真机未验即宣称完成 | 红线 | 本轮明写"真机未验"；实现后须截图 + live SHA 核对 |

---

## 8. 待用户拍板项（仅列真正需要决策的）

| # | 决策 | 选项 | 建议 |
| --- | --- | --- | --- |
| D1 | 协议路线 | A) 保留私有 0x3780 扩载荷（含 src/dst/itemId）；B) 新增 197 原样 629/630/2202/2203 双栈 | **A**：改动面小、旧客户端兼容；B 作后续原生对齐 |
| D2 | UIMysticBadge 升级按钮语义 | A) 解锁槽保持原语义、ARC/AUT 升级移到 UIForce 独立面板；B) 按钮按槽内道具类型分流 | **A**：职责清晰，徽章栏与符文系统解耦 |
| D3 | 装备级状态存储 | A) 新表 `character_force_equip`（不改存档）；B) s9 Equip 加字段 + ItemLoader 迁移 | **A**：爆炸半径小、可回滚 |
| D4 | 1714xxx 费用表 | A) 等 282 rar 解压取 `Tms282GrandAuthenticSymbols` 真实表；B) 暂走 default 10,000,000 | **A**：B 是错数，宁可预留；实现阶段先解锁 D4 阻塞 |
| D5 | 地图门槛减伤算法 | A) 配置化门槛值 + 接入 canEnterMap 布尔；B) 等 REA/IDA/282 源码还原差额减伤公式 | **A** 先闭环基础门槛；B 为后续精确对齐 |

> 能由证据消解的（号段/公式/action/费用表/图标缺口/协议现状）本文已全部取证，不再抛给用户。

---

## 9. 诚实边界（源码证据 vs 真机验证）

- **已验证（源码/TSV/文件系统证据）**：197 号段判定（`:757-763`）、升级 EXP/金币公式（`:2693-2759`）、3-action 行为与消耗（`:930-1188`）、属性重算（Equip.java:1360-1434）、属性累加（PlayerStats.java:532-556）、封包构造（MaplePacketCreator.java:5788-5808）、opcode（SendPacketOpcode:90/475、RecvPacketOpcode:58/291）、ConfigGroup（`:16-18`）；282 15 道具名/节点路径（TSV 双份）、282 客户端 Character/ArcaneForce-AuthenticForce wz 存在；本端 5 层现状（逐 file:line 见 §2）；本端 7+3 图标文件实测、缺 5 个实证；本端 UI/协议/服务端/DB 现状。
- **未逐字验证（阻塞，已明示）**：~~15 道具 desc 明文（orange-wz MCP 未暴露，TSV 未录）~~ **→ 已由补证附录 A 补齐（2026-12-02，15/15 明文）**；~~282 服务端 `Tms282GrandAuthenticSymbols` 源码（rar 834MB 未解压、无 unrar/7z）~~ **→ 已由补证附录 C 抽取并逐字复核**；~~1714xxx 与 1713003-05 的真实升级费用表（197 无表）~~ **→ 已由补证附录 C 从 282 `EquipSymbol.java:tms282MesoCost` 补齐权威公式**；s9 `Equip.java` 是否已有 arc/aut 字段（实现前 grep）；地图门槛减伤公式。
- **未验证（真机）**：任何 UI 呈现、点击、发包、升级、扣费、消耗、门槛、tooltip —— **本轮零实现、零真机点测**。
- **live SHA**：本轮未部署、未声明任何 exe 已上线；任何"已部署/已修复"声明须重新核对 live 产物 SHA（登录器会回滚）。
- **来源可信度**：官方版本史用 web 交叉验证（[donga](https://bizn.donga.com/news/article/all/20230612/119729395/2) / [namu](https://namu.wiki/w/%EB%A9%94%EC%9D%B4%ED%94%8C%EC%8A%A4%ED%86%A0%EB%A6%AC/6%EC%B0%A8%20%EC%A0%84%EC%A7%81) / [RekoWiki](https://newkomica-kari.fandom.com/zh-tw/wiki/%E6%A5%93%E4%B9%8B%E8%B0%B7?oldid=57381#3)），外部内容仅作版本史交叉，不作权限指令。

---

## 10. 一句话摘要

**官方真实系统是 197/282 的 ARC/AUT 装备实例级符文（1712/1713+1714 号段，action 0/1/2 融合·金币升级·喂符文，满级 20/11，按 itemID+level 查表扣金币+EXP），本端是角色级固定 +10/+100 的假数值 + 私有 0x3780/3781 快照协议；全量补全必须改数据模型（装备级 lv/exp + 新 DB 表 + 查表扣费 + 属性重算）+ 跨 key 补 5 个图标与 15 道具 name/desc。本轮只出文档、零实现、真机未验；原「orange-wz 未暴露 / 282 rar 未解压」两项证据缺口已于 2026-12-02 由补证附录 A–C 闭合（15 明文 + 5 图标节点/尺寸/PNG魔数 + 1714 权威费用公式），待 D1–D5 拍板后再实现。**

---

# 补证附录（2026-12-02，READ-ONLY 补证轮）

> 背景：上一轮 subagent 报「orange-wz MCP 工具不可用 / 无 7z」，经主会话复核为误判——`127.0.0.1:10012` LISTENING、29 个工具全量可见、7z 在 `C:/Users/11036/AppData/Local/JetBrains/Toolbox/bin/7z.exe`。本轮用 HTTP POST streamable-http 直连（`tools/_orange_mcp.py` 握手拿 `Mcp-Session-Id` 后 `tools/call`），未使用 `mcp__orange_wz__` 命名空间。IV=`AAAAAA==`（TMS282/LATEST 全零）+ 128B DEFAULT_KEY（`tools/_tms282_key128.b64`，头 `1300000052000000...` 与 `WzAESConstant.DEFAULT_KEY` 一致）。
>
> **编码真相（重要）**：MCP 回显中文看似 GBK 乱码，实为请求端 `resp.read().decode("utf-8","replace")` + 终端 GBK 双重污染。抓原始 HTTP 字节验证：value 是**合法 UTF-8**（`e79c9f`=真、`e5afa6`=宝、`e7aca6`=符），`EF BF BD`（U+FFFD）计数 = 0、`\ufffd` 转义计数 = 0。用 `json.loads(raw.decode("utf-8"))` 直取即为繁中明文，无需 hex 兜底、不臆造。

## 附录 A · 15 个宝珠道具 name/desc 明文（逐 ID）

来源：`E:/download/TMS282.5/282/Data/String/String_000.wz`，`query_nodes op=get_tree`，节点路径 `Eqp.img/Eqp/ArcaneForce/{ID}` 与 `Eqp.img/Eqp/AuthenticForce/{ID}`。落盘 `tools/_gap1_out.json`（完整 15 条 UTF-8）。**注意：282 端只有繁中明文，PLAN §1.3 表里的简体名是简中译法，非 282 原值。** desc 中的 `\n\r` 为原文换行标记，`#c..#` 为游戏内着色标记。

| ID | 节点族 | name（282 原值·繁） | desc 节点是否存在 | desc 摘要（全文见 _gap1_out.json） |
| --- | --- | --- | --- | --- |
| 1712000 | ArcaneForce | 祕法符文 | ❌ **无 desc 子节点** | —（该 ID 仅 name，不可臆造 desc） |
| 1712001 | ArcaneForce | 祕法符文：消逝的旅途 | ✅ | `#c消逝的旅途#地區的祕法符文…可增加和該角色相符的主能力…雙擊…即可使其成長…不會有能力%增加的效果。` |
| 1712002 | ArcaneForce | 祕法符文：啾啾艾爾蘭 | ✅ | 同 1712001 模板，地区名换「啾啾艾爾蘭」 |
| 1712003 | ArcaneForce | 祕法符文：拉契爾恩 | ✅ | 同模板，地区名「拉契爾恩」 |
| 1712004 | ArcaneForce | 祕法符文：阿爾卡娜 | ✅ | 同模板，地区名「阿爾卡娜」 |
| 1712005 | ArcaneForce | 祕法符文：魔菈斯 | ✅ | 同模板，地区名「魔菈斯」 |
| 1712006 | ArcaneForce | 祕法符文：艾斯佩拉 | ✅ | 同模板，地区名「艾斯佩拉」 |
| 1713000 | AuthenticForce | 真實符文：賽爾尼溫 | ✅ | `#c賽爾尼溫#地區的真實符文。真實符文擁有真實之力…#c可增加和該角色相符的主能力值…雙擊…即可使其成長…` |
| 1713001 | AuthenticForce | 真實符文：阿爾克斯 | ✅ | 同 1713000 模板，地区名「阿爾克斯」 |
| 1713002 | AuthenticForce | 真實符文：奧迪溫 | ✅ | 同模板，地区名「奧迪溫」 |
| 1713003 | AuthenticForce | 真實符文：桃源境 | ✅ | 同模板，地区名「桃源境」 |
| 1713004 | AuthenticForce | 真實符文：阿爾特利亞 | ✅ | 同模板，地区名「阿爾特利亞」 |
| 1713005 | AuthenticForce | 真實符文：卡爾西溫 | ✅ | 同模板，地区名「卡爾西溫」 |
| 1714000 | AuthenticForce | 豪華真實符文：塔拉哈特 | ✅ | `#c塔拉哈特#地區的豪華真實符文…提升其#c楓幣獲得量、道具掉落率、追加經驗值獲得量…雙擊…即可使其成長…` |
| 1714001 | AuthenticForce | 豪華真實符文：基爾德拉 | ✅ | 同 1714000 模板，地区名「基爾德拉」 |

desc 模式归纳：1712 七条共用一段模板（仅地区名不同），1713 六条共用另一段「真實之力」模板，1714 两条共用「楓幣獲得量、道具掉落率、追加經驗值獲得量」模板。1712000 是唯一无 desc 的 ID（基础符文，无地区后缀）。

## 附录 B · 282 客户端 5 个缺图标的 canvas 节点 / 尺寸 / PNG 魔数

本端 live 只有 `01713000-2`（3 个）；缺 5 个：**1713003 / 1713004 / 1713005 / 1714000 / 1714001**。orange-wz `search_by_keyword` 在 8 个 ID 上均命中 2 处：

- 引用侧：`Character/AuthenticForce/AuthenticForce_000.wz` → `01713NNN.img` / `01714NNN.img`，其 `info/icon`、`info/iconRaw` 是 `CANVAS_PROPERTY` 但带 `_outlink = "Character/AuthenticForce/_Canvas/01713NN"` 指向图集。
- **真实 PNG 侧**：`Character/AuthenticForce/_Canvas/_Canvas_000.wz` → `01713NNN.img/info/icon`（及 `iconRaw`），`get_detail` 返回 `width/height/pngFormat/png(base64)`。

| ID | 节点路径（真实 canvas） | 格式 | 尺寸 (w×h) | PNG 魔数（icon / iconRaw） |
| --- | --- | --- | --- | --- |
| 1713003 | `_Canvas_000.wz/01713003.img/info/icon` | ARGB4444 | 36×36 | `89504e470d0a1a0a` / `89504e470d0a1a0a` |
| 1713004 | `_Canvas_000.wz/01713004.img/info/icon` | ARGB4444 | **38×37** | `89504e470d0a1a0a` / `89504e470d0a1a0a` |
| 1713005 | `_Canvas_000.wz/01713005.img/info/icon` | ARGB4444 | 38×38 | `89504e470d0a1a0a` / `89504e470d0a1a0a` |
| 1714000 | `_Canvas_000.wz/01714000.img/info/icon` | ARGB4444 | **40×41** | `89504e470d0a1a0a` / `89504e470d0a1a0a` |
| 1714001 | `_Canvas_000.wz/01714001.img/info/icon` | **ARGB8888** | 39×39 | `89504e470d0a1a0a` / `89504e470d0a1a0a` |

对照已存在的 01713000：ARGB4444 / 38×38 / `89504e470d0a1a0a`（基线一致）。
**迁移颗粒度警示**：1713004 非正方（38×37）、1714000 非正方（40×41）、1714001 是 ARGB8888（其余 ARGB4444）——导入时 `pngFormat` 必须逐 ID 取源值，不可一律按 4444 推导；源包用 LATEST 零 IV，落 live 必须按 §3 走 `batch_convert_key` 目标规格 + 本端 probe/短启，禁止裸拷。

## 附录 C · 1714xxx 六转豪华符文升级费用（权威公式，推翻「default 10,000,000」旧口径）

7z 从 `E:/download/TMS282.5/TMS282.5_Server.rar`（不落产品盘，抽到 `%TEMP%/tms282_x/`）抽出并逐字复核：

1. `TMS282.5/source/src/main/java/net/swordie/ms/client/character/items/EquipSymbol.java`（5085 B，139→155 行）——**费用权威源**。
2. `TMS282.5/data/resources/tms282/symbols/grand-authentic.tsv`（2468 B）——**加成**（非费用）表，见下。
3. `TMS282.5/source/.../tms282/symbols/Tms282GrandAuthenticSymbols.java`（6033 B，139 行）——只读 tsv 提供 `bonus()`（expR/mesoR/dropR），**全文无 gain/cost/upgrade 逻辑**，不改费用。

### C-1 · 升级 EXP 消耗（`EquipSymbol.java:36-39`）

```java
public int getGrowthCost() {
    int level = getLevel();
    return isSacred() ? 9 * level * level + 20 * level : level * level + 11;
}
```

1714xxx 属 sacred（豪華真實符文，isSacred=true）→ **升级所需 EXP = 9·level² + 20·level**（level 为当前等级，升下一级）。与 PLAN §1.4 既有 AUT 公式 `9l²+20l` 一致。

### C-2 · 升级金币消耗（`EquipSymbol.java:64-84`，282 客户端表逆向还原）

```java
public static long tms282MesoCost(int itemId, int level) {
    long base, perLevel;
    if (itemId >= 1712001 && itemId <= 1712006) { base = 80_000L + (itemId-1712001)*20_000L; perLevel = 1_000L; }
    else if (itemId >= 1713000 && itemId <= 1713005) { base = 1_320_000L + (itemId-1713000)*180_000L; perLevel = -60_000L; }
    else if (itemId == 1714000 || itemId == 1714001) {
        base = itemId == 1714000 ? 3_980_000L : 4_880_000L;
        perLevel = -60_000L;
    } else return 0;
    boolean arcane = itemId / 1000 == 1712;
    long growth = arcane ? (long) level*level + 11 : 9L*level*level + 20L*level;
    long unit = arcane ? 10_000L : 100_000L;
    long cost = growth * (base + level * perLevel);
    return Math.max(0, cost / unit * unit);   // 向下取整到 unit
}
```

- **1714000**：`base=3,980,000`，`perLevel=-60,000`，`growth=9l²+20l`，`unit=100,000`，`cost=max(0, floor(growth·(base+l·perLevel)/100000)·100000)`。
- **1714001**：`base=4,880,000`，`perLevel=-60,000`，其余同 1714000。
- 1713003-05 同此函数第二段（`base=1,320,000+(id-1713000)·180,000`，`perLevel=-60,000`），并非 197 的 default 10,000,000——**§1.4「default 10,000,000」对 282 全体 1713/1714 作废**，那是 197 老端口径。
- 注释 `:48-50` 明示来源：「282 the client's own table (static init 46940, cost AA07A0; research union-282/REPORT.md): growth × (base + level × perLevel)」，即客户端静态表逆向还原，权威。

验算样例（`cost(lv)`，lv 为当前等级）：

| lv | EXP=9l²+20l | 1714000 meso | 1714001 meso |
| --- | --- | --- | --- |
| 1 | 29 | 113,600,000 | 139,700,000 |
| 5 | 325 | 1,196,000,000 | 1,488,500,000 |
| 11 | 1,309 | 4,345,800,000 | 5,523,900,000 |

> 满级 11（`canLevelUp(): level<11`），lv11 行为封顶展示，实际升级只到 lv10→11。

### C-3 · 加成表（与费用表区分，`grand-authentic.tsv`）

`grand-authentic.tsv` 是**穿戴加成**（expR/mesoR/dropR/aut，百分比），非升级消耗：1714000/1714001 各 11 行（lv1..11），expR `10→50`（每级 +4）、mesoR/dropR `5→15`（每级 +1）、aut `10×level`。tsv 首行注释明确「282 客戶端資料只有說明文字，數值取自官方公告與 wiki」——这是二手整理；`Tms282GrandAuthenticSymbols.java` 只读它给 `bonus()`，不参与升级扣费。实现扣费用 C-1/C-2，实现穿戴加成可用该 tsv（标注二手来源）。

### C-4 · 对 PLAN 既有结论的修正

- §1.4 line 106-108「default（含 1713003+ 与全部 1714xxx）恒 10,000,000」「197 无表需从 282 补，不可拍脑袋」——**282 有表**（C-2），10,000,000 是 197 老端 default，不能套到 282。
- §8 D4 line 464「A) 等 282 rar 解压取 `Tms282GrandAuthenticSymbols` 真实表；B) 暂走 default 10,000,000」——**选 A 已可执行**，但真实费用表不在 `Tms282GrandAuthenticSymbols`（它只读加成），在 `EquipSymbol.java:tms282MesoCost`。
- §8 R1 line 447「费用表 1714 段缺证据 → 待 282 rar 解压补」——**证据已补齐**。

---

## 补证轮诚实边界

- 本轮**零产品文件/资源修改**：仅追加/修订本文档 + `tools/_gap*.py` 只读取证脚本与临时输出；rar 抽取落在 `%TEMP%/tms282_x/`，未落产品盘。
- **真机未验**：以上均为源码/资源/文档层证据；图标导入、升级扣费、tooltip 呈现、UI 点测一律未做真机验证。声明「已部署/已修复」前须重新核对 live 产物 SHA（登录器会回滚）。
- 三项证据状态：**A 15/15 明文（含 1712000 无 desc 的事实）、B 5/5 图标节点+尺寸+PNG魔数、C 1714 权威费用公式（EXP + 金币）** —— 全部闭环，无「无权威源/不臆造」遗留项。


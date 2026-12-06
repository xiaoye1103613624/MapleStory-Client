# UIEnchantUnified 统一强化面板 — 端到端实现文档（2026-12-04）

> 性质：**实现交付文档**。本文是 G1/G2/G3/G4/G5/G7 一次性修复的最终实现逻辑入口，详细取证与方案见 [PLAN-FAMILY-MAP.md](PLAN-FAMILY-MAP.md)（§4 双击入口表、§5 映射表、§6 修改点）与 [FULL-AUDIT.md](FULL-AUDIT.md)（11 缺口）。
> 真机状态：**未验**。本次交付为源码级修改 + 隔离构建编译验证；未做真机双击/发包/点测，所有"修复"结论需真机按 §7 用例验证后方可宣称闭环。

---

## 1. 顶层设计：双字段模型（G2 根因修复）

### 1.1 根因（一句话）

一个 `uint8_t` 被塞进两套坐标系：`EnhanceActionPacket` 第 1 字段在服务端是**操作语义 `action` 1..22**（`BeiDou-Server_s9/EnhanceHandler.java:76-102`），在客户端 UI 却被当作**面板族索引 `family` 1..27**（`UIEnchantUnified.cpp:53-83` FAMILIES[]）。双击入口按 action 语义选号发包（号是对的），但 UI 拿同一个号去索引 27 族面板表 → **发对包、开错窗**。

### 1.2 修复模型（方案 A，纯客户端、零服务端改动）

| 字段 | 类型 | 取值域 | 唯一用途 | 代码位置 |
| --- | --- | --- | --- | --- |
| `action` | `uint8_t` | 1..22 服务端操作号 | **唯一**用于 `EnhanceActionPacket` 第 1 字段 | `UIEnchantUnified.h:85`、`.cpp:send_action()` |
| `family` | `uint8_t` | 1..27 Enchant.img 面板族 | **唯一**用于 `FAMILIES[]` 索引 / 节点解析 / 配色 / 标题 | `UIEnchantUnified.h:86`、`.cpp:meta_for(f)` |
| `node_override` | `std::string` | 节点名或空 | 覆盖族默认节点（192 变体面板） | 构造签名第 3 参数 |

- 构造签名：`UIEnchantUnified(uint8_t action = 1, uint8_t family = 1, const std::string& node_override = "")`。默认值仅为 `FeatureRegistry.cpp:100` 的无参注册保留；17 双击分支全部显式传双号，不走默认值（避免 C2512 回归）。
- 发包：`EnhanceActionPacket(action, cashSlot, cashId, equip_slot, matSlot, 0).dispatch()`（原为 `family`）。
- 幂等判定（G5）：`action + family + node_override` 三元组全等 + `is_active()` 才 `makeactive()` 保留已放装备。
- **撞号纪律**：族 18~22（全屏结果页/特效资源）与 action 18~22（物品罐/铁砧/灵魂/星力/火焰）数字相同但语义无关，代码里用不同变量（`action`/`family`/`enh_action`/`enh_family`），禁止共用。

---

## 2. 27 族 ↔ 22 action 映射（引用 PLAN §5）

| family | 面板语义 | 对应 action | 分类 | 双击入口给的 action |
| --- | --- | --- | --- | --- |
| 1 common | 通用导航 | — | 占位 | — |
| 2 starForce | 星之力 | **21** | 直连 | 4001839 → 21 |
| 3 scroll | 卷轴/痕迹 | —（砸卷走 SCROLL_EQUIP） | 占位/旁路 | — |
| 4 bonusStat | 附加属性 | 4/5/13 | 直连·多选 | 5062500/1→4, 5062503→5, 5530268/9→13 |
| 5 potential | 潜能 | 1/2/3/6/7/8/9/12 | 直连·多选 | 5062006/5→3, 5062010/90→2, 5062xxx→6, 潜能章→12 |
| 6 additionalPotential | 附加潜能 | 4/5/13 | 直连·多选 | 附加魔方/附加印章 |
| 7 exceptional | 非凡 | — | 需新增（服务端无） | — |
| 8 hammer | 锤子 | **10/11** | 直连·多选 | 557 锤子（本次走 G7 独立窗回退） |
| 9 magicEnchant | 魔法强化 | — | 需新增 | — |
| 10 soulWeapon | 灵魂武器 | **20** | 直连 | 2590004~18 / 5062001-3 / 5062101-3 / 4001536 等 → 20 |
| 11/12/17~21/27 | 全屏结果页 | — | 占位 | — |
| 13 none | 无/空态 | — | 占位 | 无专属面板的 action 14/16/17/18/19/22 落此族空态 |
| 14 traceTransfer | 痕迹转移 | — | 需新增 | — |
| 15 accessoryAugment | 饰物强化 | — | 需新增 | — |
| 16 augmentInterchange | 强化互换 | —（服务端 16 是协同机，勿混用） | 需新增·勿混用 | 2048403→17 / 20484xx→16 |
| 22 effect | 特效资源 | — | 占位 | 火焰 22 撞号，落 13 空态 |
| 23~26 | 粒子/音效/消耗配置/卷轴说明 | — | 占位 | — |

> action 全集权威：`EnhanceHandler.java:76-102`（1 红魔方…21 星力、22 火焰）。族清单权威：`UIEnchantUnified.cpp:53-83`（源自 TMS280 Enchant.json dump）。orange-wz 实测 live `Enchant.img` 顶层 14 节点（PLAN §3.2），其余族打开走可见空态。

---

## 3. 双击分派表（17 分支 action/family 双号，引用 PLAN §4）

| 双击分支（`UIItemInventory.cpp`） | 道具 | 传入 `(action, family[, node])` | action 语义 | family 面板 | 判定 |
| --- | --- | --- | --- | --- | --- |
| :997 | 2590004~2590018 灵魂附魔石 | `(20, 10, "")` | 灵魂收集 | 灵魂武器 | 修复：原 `(20)` 开全屏潜能结果页 |
| :1012 | 2048403 卷轴协同 / 20484xx 协同机 | `(act, 13, "")`（act=17/16） | 卷轴协同/协同 | none 空态 | 修复：原开星力/强化互换错窗 |
| :1093 | 5820000/1 药水罐 | `(18, 13, "")` | 物品罐 | none 空态 | 修复：原开返回卷轴结果页 |
| :1098 | 5821000 罐子扩充器 | `(18, 13, "PotEmbiggener")` | 物品罐 | node 覆盖 | 修复：族归 13 + 保留原生节点覆盖 |
| :1114 | 5062001/2/3, 5062101/2/3 灵魂 | `(20, 10, "")` | 灵魂收集 | 灵魂武器 | 修复 |
| :1130 | 5062006/5 白金/惊人魔方 | `enh_action=3 → enh_family=5` | 白金魔方 | 潜能 | 修复：原开卷轴窗 |
| :1131 | 5062010/90 黑/记忆魔方 | `2 → 5` | 黑魔方 | 潜能 | 修复：原开星力窗 |
| :1132 | 5062503 白附加魔方 | `5 → 6` | 白附加 | 附加潜能 | 修复：原开潜能窗 |
| :1133 | 5062500/1 附加魔方 | `4 → 6` | 附加魔方 | 附加潜能 | 修复 |
| :1134 | 5530111/124/341 潜能印章 | `12 → 5` | 潜能印章 | 潜能 | 修复：原开 HEXA 结果页 |
| :1135 | 5530268/269/342 附加印章 | `13 → 6` | 附加印章 | 附加潜能 | 修复：原开 none |
| :1136 | 5062400 神奇铁砧 | `19 → 13` | 大师作品 | none 空态 | 修复：原开附加属性结果页 |
| :1137 | 5060023 混沌净化石 | `14 → 13` | 石净化 | none 空态 | 修复：原开痕迹转移 |
| :1138 | 5064501/2 涅槃火焰 | `22 → 13` | 火焰 | none 空态 | 修复：原开 effect 资源族 |
| :1139 | 其余 5062xxx | `6 → 5` | 通用神奇魔方 | 潜能 | 修复：原开附加潜能 |
| :1266 | 4001536/4036444/4001603~12 灵魂碎片 | `(20, 10, "")` | 灵魂收集 | 灵魂武器 | 修复：原开全屏潜能结果页 |
| :1328 | 4001839 星星 | `(21, 2, "")` | 星之力 | 星之力 | 修复：原开全屏附加潜能页（截图错窗根因） |

> 分派表行号为 PLAN §4 / 补丁前原文件行号；补丁后最终行号见 §4（7 处幂等块 :998/:1021/:1110/:1123/:1147/:1312/:1382，emplace :1005/:1028/:1117/:1130/:1154/:1192/:1214/:1319/:1389）。
> 发包号全部保持 PLAN §4 原选号不变（服务端零改动）；仅 family 面板索引按上表纠正。

---

## 4. 六项修复逐条落点（file:line）

| 缺口 | 修复文件与行号（实测最终行号） | 实现要点 |
| --- | --- | --- |
| G2 (P0) | `UIEnchantUnified.h:50-57, 69-72, 89-90`；`.cpp:165-166, 456-464`；`UIItemInventory.cpp:1005,1028,1117,1130,1154,1192,1214,1319,1389` | 拆 `action`/`family` 双字段；`send_action` 发 action；面板族索引用 family；17 分支双号传值 |
| G1 (P0) | `UIEnchantUnified.h:62`；`.cpp:350-374` | 新增 `doubleclick(Point<int16_t>) override`；命中 `drop_area()` 从背包 EQUIP 选中槽放入 equip_slot，清 cash/mat 槽防串料；走 `UIStateGame::doubleclick → get_front → front->doubleclick` 链路 |
| G3 (P1) | `IO/UI.cpp:549-552`（ENCHANTUNIFIED 在 :551） | Esc 白名单 switch 增加 `ENCHANTUNIFIED` → `send_key(escape)` 内 `deactivate()` |
| G4 (P1) | `UIEnchantUnified.cpp:229-245, 258-268, 275-278`；`.h:112-113` | confirm fallback 链改为「本族 button:confirm → starForce/button:confirm → AreaButton + "确认"文字覆盖层」；orange-wz 实测 common 无 confirm 帧、`common/commonButton` 是按钮集合无 normal/0 → 不再造裸空长条 |
| G5 (P1) | `UIItemInventory.cpp` 7 处幂等三元组 `:998,1021,1110,1123,1147,1312,1382` + 通用块 `:1159-1192` | 所有 `remove+emplace` 改「三元组全等则 makeactive 保留 equip_slot」；非 ASCII 字节 12779 个逐字节校验未变 |
| G7 (P0) | `UIItemInventory.cpp:1211-1215`（原 :1170）+ `Util/UiWindowOpen.h:21-27`（未改） | 557 锤子 `open_window_gated` 返回 false 不再直接跳过；回退 `emplace<UIEnchantUnified>(10, 8)` 锤子族可见空态 |

---

## 5. 零回归边界

- **普通装备穿戴**：未改 `UIItemInventory` 的装备 tab 逻辑、未改 `Inventory` / 穿戴协议。
- **其它强化路径**：`UIEnhance` / `UIEnchantSkill` / `UIViciousHammer` 独立窗本身未改（G7 仅在其门控失败时增加统一面板回退）；服务端 `EnhanceHandler.java` 零改动。
- **协议**：`EnhanceActionPacket` 结构零改动；发包号保持原选号，仅字段来源从 family 改为 action。
- **GBK 编码**：UIItemInventory.cpp 全文件非 ASCII 字节补丁前后逐字节相等（验证脚本 `_xy_test_temp/ench-fullfix/verify_uiitem.py`）。

---

## 6. 构建与验证

- 隔离构建脚本：`build-ench-fullfix-20261204.bat`（独立 `OutDir=build-ench-fullfix-20261204`、`IntDir=build-ench-fullfix-20261204-obj`、`log=build_ench_fullfix_20261204.log`，防并发偷 obj）。
- 静态门禁：`grep "EnhanceActionPacket("` 第一参数==服务端 action；17 分支双号对照表（§3）逐条核对；GBK 字节保真校验通过。
- orange-wz 只读取证：`load_files → list_children/search_node → unload_all`，key=`tools/_gms_key_128.b64`（128B DEFAULT_KEY）、IV=`TSPHKw==`（GMS）、`exclusive:false`；实测 `common` 无 `button:confirm`、各族有 `normal/0` 帧；全程未 mutate/save，收口 `rootCount=0`。

---

## 7. 真机测试用例（未验，交付后由用户执行）

| # | 用例 | 期望 | 状态 |
| --- | --- | --- | --- |
| 1 | §3 全部 17 分支逐个双击 | 发包号不变 + 打开族与表一致 | 未验 |
| 2 | 面板内双击装备槽（G1） | 装备入槽、旧材料槽清空 | 未验 |
| 3 | 重复双击同道具（G5） | 不重建实例、已放装备保留 | 未验 |
| 4 | Esc 关闭（G3） | 面板关闭、不开目录 | 未验 |
| 5 | 确认按钮（G4） | common 等族按钮可见贴图或"确认"文字、非空长条 | 未验 |
| 6 | 双击 557 锤子（G7） | 锤子窗打开或统一面板锤子族空态可见 | 未验 |
| 7 | 普通装备穿戴 / 其它强化路径 | 行为不变 | 未验 |

---

## 8. 产物与回滚

- 源码：`IO/UITypes/UIEnchantUnified.h/.cpp`、`IO/UITypes/UIItemInventory.cpp`、`IO/UI.cpp`。
- `Util/UiWindowOpen.h` 未改（G7 在调用侧回退，门控模板保持通用语义）。
- 临时产物：`_xy_test_temp/ench-fullfix/`（取证脚本、GBK 备份、验证脚本）；构建目录 `build-ench-fullfix-20261204*`；不入库。
- 回滚：本轮纯客户端改动，`git revert` 对应改动即恢复；服务端零改动，无服务端回滚风险。

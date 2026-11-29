# 更正：192 侧证据缺失与 tooltip 口径错误（2026-11-25）

> 用户当面指出 4 点，本文件逐条记录核查结果与更正。此前 `analysis-report.md` / `README.md` 中关于「192 侧」的表述以本文件为准。

## 1. 我的错误

| # | 我此前的说法 | 实际 |
|---|---|---|
| 1 | 装备 tooltip 突破行按当前端 hammers/potlines 样式绘制（EquipTooltip.cpp:1293-1299, 1954-1957） | **不是 192 原生绘制**。192 原生装备 tooltip 是 WZ canvas 驱动 `UI_003.wz/UIToolTip.img/Item/Equip`（Can/reqLEV、reqSTR、reqDEX、reqINT、reqLUK… 均为 CANVAS_PROPERTY + origin），我没有对照它，属门禁 18 违规。 |
| 2 | 「197 没有的 192 也没有」（依据仅 197 `Item.wz` XML + s9 WZ） | **错误推断**，我没查 192 自己的资源就下结论。 |
| 3 | 「192 二进制加壳、IDA 无逻辑可用」（依据 `ida-192.md` 用 `冒险岛online192/MapleStory.exe.i64`） | **漏看** `E:/MXD/反编译IDA/MapleStoryT.i64`：583MB、`.nam` 3.5MB、`.id1` 150MB、`.id0` 668MB、配套 200MB `.pdb`/`.map`/`.lib`，port 13339 IDA MCP 实测 **192,570 函数 / 153,858 已命名 / 14,409 字符串 / HexRays ready**。 |
| 4 | 未区分 192 的两种「突破」 | 192 确实支持突破，但是**角色级破功值**（CNlimitBreak / CN_Limitbreakthrough），不是截图里的**武器级突破上限**。 |

## 2. 实测证据（本轮只读）

### 2.1 192 原生资源（orange-wz MCP，128B key + 零 IV `AAAAAA==`）
- `UI_003.wz/UIToolTip.img/Item/Equip`：`Can/reqLEV, reqSTR, reqDEX, reqINT, reqLUK…` 全是 **CANVAS_PROPERTY**（width/height/pngFormat ARGB4444/origin），即 192 装备 tooltip 是 WZ 位图节点驱动；`UIToolTip.img/Item` 子节点 = Frame / ItemIcon / Equip / Frame2 / FarmFrame / GrowthInfoGauge——**没有突破专属绘制节点**。
- `UI_006.wz/UIWindowCN.img/CN_Limitbreakthrough`：192 的突破石窗口（我移植的那个）。
- `UI_007.wz/UIWindowWz2.img/CNlimitBreak`、`CNlimitBreak_rankingBoard`：192 的**角色破功值/排行榜** UI。
- `UI_007.wz/UIWindowPL2.img/Familiar/@InfoWnd/LimitBreak`：TextBlock，`lt=(46,183)`、`rb=(244,202)`、`font ms gothic size 10`、`color FF947048`。
- **192 `Item.wz`**：`search_node` 关键词 `limitBreak / LimitBreak / incALB / 突破` 全部 **0 命中** ——192 装备数据本身没有武器突破字段（「武器级突破上限」是 197/TMS 的）。

### 2.2 符号 IDB（port 13339, MapleStoryT.i64）
- `server_health`：`idb_path=E:/MXD/反编译IDA/MapleStoryT.i64`，`module=MapleStoryT.exe`，`input_path=.../ms-autopatcher/.../MapleStoryT.exe`，HexRays ready。
- `survey_binary`：total_functions **192,570** / named **153,858** / strings **14,409**，4 段 .text/.idata/.rdata/.data。
- 版本串：`tmsclient.exe` / `TMS Client` → 这是 **TMS 客户端 IDB**，不是 CN192；`find_regex CN_Limitbreakthrough / limitBreak / incALB` 全 0；Big5/GBK「突破/破功/上限」全 0。
- 相关符号：`?GetMaxDamage@CalcDamage@@...` @ `0xfef080`、`?GetIncMaxDamage@SecondaryStat@@QBEJXZ` @ `0xfe8490`、`_ZtlSecureGet_nIncMaxDamage@...` ——TMS 的 `incMaxDamage` 是属性，对应 197 服务端 `PlayerStats.incMaxDamage`。
- 结论：**MapleStoryT 是带符号的 TMS IDB，与 CN192 的 CN_ 资源不配套**；CN192 那套 IDB（`冒险岛online192/MapleStory.exe.i64`）确实是加壳的（ida-192.md 证据成立）。用户若指另一个未加壳 CN192 IDB，请提供路径。

## 3. 对已实现功能的影响（如实）
- 服务端武器级突破链路（DB 三列 / Equip 字段 / 装备包尾 / 0x3730 汇总 / 脚本 API）**逻辑本身不受影响**：这是 197/TMS 武器级体系，192 角色级破功值继续叠加，二者共存。
- **tooltip 显示行是我按当前端文本样式写的，不是 192 原生 WZ 位图样式**；192 原生 tooltip 没有突破专属节点，截图里的「突破上限武器」是 197/TMS 的 tooltip 文案。若要严格还原 197 tooltip，需另取 197 客户端 `UIToolTip.img` 节点并导入（本轮未做）。
- 本轮只做只读取证脚本（`tools/_ida_13339_*.py`、`tools/_owz_192_*.py`）与本更正文档，**未改业务代码**；live exe 仍是上一轮 17:12 产物 SHA `2514950e52b5031d7d6a9d7f…`。

## 4. 待用户确认
1. tooltip 是否要改为**严格 197/TMS 原生 tooltip**（需导入 197 `UIToolTip.img` 资源 + 按 WZ canvas 绘制），还是保留当前文本行方案。
2. 用户所指「192 的 IDA 和客户端资源配套」是否另有未加壳 CN192 IDB 路径（本轮找到的 MapleStoryT 是 TMS，不配套；CN192 本体 IDB 加壳）。

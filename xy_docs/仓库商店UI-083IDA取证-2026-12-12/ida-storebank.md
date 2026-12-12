# IDA 取证 — StoreBank（个人商店寄存仓库）— beidou083

- 基准库：`E:\project\_ida_beidou\BeiDou.exe.i64`（hexrays ready，`server_health`=ok）。
- 节点：`UIWindow.img/StoreBank`（orange-wz 导出：backgrnd 232×318、en 199×35；按钮 BtExit/BtGetAll 各 4 态）。
- 本端参考：`IO/UITypes/UIStoreBank.cpp`（Fredrick 商店寄存）、`Net/Packets/FredrickPackets.h`（opcode FREDRICK_ACTION=64；GetAll=0x1A(26)、Exit=0x1C(28)）。
- 取证方式：只读 IDA MCP；**真机未验**。本轮结论：**OnCreate 与控件坐标未取到**，下文给出完整已尝试方法与缩小范围后的下一步。

## 1. 结论状态

| 项 | 状态 |
| --- | --- |
| OnCreate / 构造函数地址 | **IDA 未取到** |
| 逐控件 id + 坐标 | **IDA 未取到** |
| OnButtonClicked case 映射 | **IDA 未取到** |
| OnPacket 字段 | **IDA 未取到** |

> 未按窗口索引反查到该窗，因 IDB 内无任何 "StoreBank"/"Fredrick" 字面串，且尺寸立即数路线全部证伪。以下给出穷尽的已尝试方法与证据。

## 2. 已尝试方法（逐条带证据）

| # | 方法 | 结果/证据 |
| --- | --- | --- |
| 1 | `find(type=string, ["Trunk","StoreBank","BtGetAll","BtExit","BtGetAll"])` | 全部 0 命中（`ida_dlg_probe1_out.json`）。lead 独立复测 `find_regex(?i)trunk\|storebank\|fredrick` 亦 0 命中 |
| 2 | `find_regex("(智能存入\|智能取出\|退出仓库\|寄存\|仓库\|Storage\|Warehouse\|Bank\|Deposit\|CashBank)")` | 0 命中（`ida_dlg_probe1/2_out.json`） |
| 3 | `find(immediate, [232])` | 80+ 处命中（`ida_dlg_probe3_out.json`）；`insn_query(op_any=232, 0x810000~0x8c0000)` 仅 1 处 `sub esp,0E8h`（栈分配伪命中 @0x834525, sub_83451B）。232 是背景宽但非硬编码坐标 |
| 4 | `insn_query(op_any=318/199/35/162)` 窗口区间 | 318 命中 sub_8505E2/sub_87796A 的 `push 13Eh`（通用控件工厂参数，反编译 0x8505E2 为 id1005 列表 (9,207)，三态布局窗口，非 StoreBank）；162 命中均为算法函数（如 sub_86E047: 13*(v+14)；sub_88CC7E 快速排序）；199/35 无窗口区间命中 |
| 5 | 源码坐标反查 `insn_query(op_any=211,278, 0x780000~0x8c0000)` | 211 仅 `add eax,0D3h` 算法；278(0x116) 命中 sub_7D1FC5(0x7d41f6/0x7d434e) 与 sub_87796A。`decompile(0x7D1FC5)` → size 0x2bff 巨型函数、278 为其内部常量，反证非 StoreBank OnCreate（OnCreate 典型 size 0x500~0xa65） |
| 6 | 包子码反查 `insn_query(mnemonic=push, op_any=[26,28,64])` 窗口区间 | 26/28/64 散落 20+ 处（如 sub_79B21A/sub_797538 等），无"同函数 opcode64+子码 26/28 共存"的 UI 构造证据；这些多为 NPC 脚本/其它窗口常量，无法收敛 |
| 7 | vtable 枚举：解析 Trunk vtable `0xb37518`（OnCreate@0xb37524=0x7c618e）与相邻 vtable `0xb37560` | 相邻 vtable 候选方法 0x7CF084/0x7D0022/0x7CFF51/0x7CF0B0/0x7CF0D0/0x7CF109/`0x7CFFA4` 全部无资源加载调用（`sub_406276/406292/406455` 计数=0），非目标窗口 OnCreate |
| 8 | 字符串缓存整体规模 | `server_health`: strings_cache_size=2040；`find_regex(UIWindow)` 命中 30 条全是 PartyRace/Maker/ToolTip 等，无 Trunk/StoreBank 路径 |

## 3. 缩小范围与下一步（证据化交接）

- StoreBank 确认是"按窗口索引加载"：IMG 节点名未进字符串缓存，背景 232×318 也不硬编码。其与 Trunk 同属仓库/NPC 业务族（Trunk OnCreate@0x7c618e 落在 0x7c 段），但 vtable 不在 0xb37518 相邻区。
- 可行的后续抓手（本轮因 lead 收敛要求未展开）：
  1. 定位 UI_Open 大型 switch：从 Trunk 构造函数 0x7C8CD7 的调用者或全局窗口注册表（`sub_801D41(dword_BE7918+…)` 写入点）枚举全部窗口构造地址，再逐个反编译筛"仅 2 按钮 + backgrnd + en"的 OnCreate。
  2. 从 Fredrick NPC 对话脚本（`find(type=string, "Fredrick")` 在脚本/Quest 段）或 opcode64 发包函数 `sub_6EC9CE(opcode=64)` 的调用者反查 OnButtonClicked。
  3. 用本端坐标 (211,5)=BtExit、(70,278)=BtGetAll（`UIStoreBank.cpp:56-58`）在**全地址空间**（不限 0x780000~0x8c0000）做 `find(immediate)` + 组合筛选，两个坐标必须同函数共现。

## 4. 本端已知（非 IDA，供交叉参考，勿当 IDA 证据）

- `UIStoreBank.cpp:26-28`：position(300,100)、dimension(232,318)、dragarea(232,20)。
- `UIStoreBank.cpp:56`：BtExit @ (dimension.x()-21, 5) = (211,5)。
- `UIStoreBank.cpp:58`：BtGetAll @ (70, dimension.y()-40) = (70,278)。
- `UIStoreBank.cpp:155-170`：按钮 case：BtExit→FredrickExitPacket(opcode64, mode0x1C)、BtGetAll→FredrickGetAllPacket(opcode64, mode0x1A)。
- `UIStoreBank.cpp:67-74`：`load(mesos, list)` 读字段 mesos + items(itemid,quantity)；`draw` 用 4 列×32px 网格。

*本记录全程只读；OnCreate/坐标/case/字段均未从 IDA 取得，不做推断充当结论。*

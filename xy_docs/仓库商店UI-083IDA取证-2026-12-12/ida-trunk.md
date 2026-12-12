# IDA 取证 — Trunk（仓库）— beidou083

- 基准库：`E:\project\_ida_beidou\BeiDou.exe.i64`（imagebase 0x400000，hexrays ready，`server_health` 实测 status=ok）。
- 节点：`UIWindow.img/Trunk`（orange-wz 导出：backgrnd 463×318、select 162×35、en 199×35；按钮 BtGet/BtPut/BtExit/BtGetAll/BtCoin/BtSort/BtInCoin/BtOutCoin）。
- 取证方式：只读 IDA MCP（`ida_batch.py` / `mcp_call.py`），未改任何代码，真机未验。
- 关键方法：字面串搜 "Trunk"/"Bt*" 全部 0 命中 → 按窗口索引加载；改从本端源码沉淀的 IDA 地址线索 `CTrunkDlg::OnCreate@0x7c618e` 反查 vtable，命中并闭环。

## 1. 函数地址（全部带地址证据）

| 项 | 地址 | 证据 |
| --- | --- | --- |
| OnCreate | **0x7C618E**（sub_7C618E, size 0xa65） | `lookup_funcs(0x7c618e)` 返回 size 0xa65；反编译函数体含连续 `sub_406276/406292(SP idx)` 资源加载 + 9 个 COM Invoke 控件创建；由 vtable 数据 `0xb37524` 引用（xrefs_to 0x7c618e → 1 条 data xref @0xb37524） |
| 构造函数 | **0x7C8CD7**（sub_7C8CD7, size 0xf2） | `*this = &off_B37518` 设置 vtable 指针（0x7c8d7c）；xrefs：`0x7c8d7c`/`0x7c8e2d` 引用 `off_B37518` |
| OnButtonClicked | **0x7C6C84**（sub_7C6C84） | vtable 槽 `0xb3753c=0x7c6c84`；函数体 `switch(a2)` case 1000/1001/1002/1003/1004 + case 1/2 |
| OnPacket/数据更新 | **0x7C6C2D**（sub_7C6C2D） | vtable 槽 `0xb37534=0x7c6c2d`；`if(a2==1006||a2==1007)`、`else if(a2==1005 && a3==500)` |
| 关闭/发关闭包 | **0x7C6108**（sub_7C6108） | vtable 槽 `0xb3754c=0x7c6108`；`sub_6EC9CE(opcode=62)` + `sub_406549(mode=8)` = StorageClosePacket |
| OnCreate 附属初始化 | 0x7C6164 | vtable 槽 `0xb37550`；调 0x7c7073/0x7c70c8 初始化 |
| 列表/弹出体 | 0x7C76FD | vtable 槽 `0xb37544`（size 0x1687 反编译，待细分） |

## 2. 控件创建 id + 坐标（从 OnCreate 的 COM Invoke 立即数提取）

COM Invoke 签名：`(this, id=a3, ?, x=a4, y=a5, ...)`；资源由 StringPool 索引 `sub_406276/406292(idx)` 加载。

| id | (x,y) | Invoke 地址 | SP 索引 | 语义判定（+证据） |
| --- | --- | --- | --- | --- |
| 2 | (154,15) | 0x7C63DB | 2854 | tab/背景类控件（id 为小常量 2，非 1000 段） |
| 1000 | (154,35) | 0x7C6455 | 1823 | select/背景类按钮（对应 case1000=取出） |
| 1001 | (384,15) | 0x7C64CF | 1824 | 按钮/标签（对应 case1001=存入） |
| 1002 | **(154,55)** | 0x7C6549 | 1825 | **BtSort 整理** — 与本端 UIStorage.cpp:52 注释 `BtSort(154,55)` 精确吻合 |
| 1003 | **(5,294)** | 0x7C65C3 | 2856 | **BtOutCoin 取钱** — 与 UIStorage.cpp:54 `BtOutCoin(5,294)` 吻合；case1003 发 mode7 正值 |
| 1004 | **(236,294)** | 0x7C6641 | 2857 | **BtInCoin 存钱** — 与 UIStorage.cpp:53 `BtInCoin(236,294)` 吻合；case1004 发 mode7 负值 |
| 1005 | (2,235,92,222) | 0x7C6690 | 2859 | 列表控件（四边形参数，非按钮） |
| 1006 | (1,3,210,88) | 0x7C69F2 | 2860 | 滚动条/列表区（case1006 数据更新） |
| 1007 | (1,3,441,127) | 0x7C6A50 | 1253 | 滚动条/列表区（case1007 数据更新） |

- 背景 backgrnd 463×318、en 199×35：IDA 无硬编码尺寸（insn_query 在窗口区间 0x810000~0x8c0000 搜 463/232/318 均无背景尺寸命中；463 的两处 hit 0x52315c/0x6e8c0a 反编译后配 498/用作 StringPool 索引，已排除），说明尺寸由 IMG 资源决定，符合"按索引加载"。这是**已尝试并证伪**的维度，不是未取到坐标本身。
- 资源名映射（SP idx → 具体 Bt 名）：IDA 字符串缓存无明文 "BtSort" 等，StringPool 内容无法通过 find/strings 取到；id↔功能通过"坐标三方吻合（IDA 立即数 = 本端源码注释 = orange-wz IMG）+ case 发包子码语义"闭环确认。

## 3. OnButtonClicked case id → 功能映射（地址：0x7C6C84）

| case id | 目标函数 | 发包构造（地址） | 子操作码 | 语义（对照本端 StoragePackets.h 与 UIStorage.cpp:145） |
| --- | --- | --- | --- | --- |
| 1000 | sub_7C83AF @0x7c6cd0 | `sub_6EC9CE(op=62)`, `sub_406549(4)` @0x7c84f7/0x7c8505 | 4 | **取出道具**（StorageTakePacket mode4） |
| 1001 | sub_7C858C @0x7c6cc9 | `sub_406549(5)` @0x7c87ad | 5 | **存入道具**（StorageStorePacket mode5） |
| 1002 | sub_7C8824 @0x7c6cc2 | `sub_406549(6)` @0x7c8850 | 6 | **整理**（StorageArrangePacket mode6）＝BtSort(154,55) |
| 1003 | sub_7C8887 @0x7c6cbb | `sub_406549(7)` + `sub_4065A6(+v)` @0x7c8900/0x7c8909 | 7 正 | **取钱**（StorageMesoPacket 正数）＝BtOutCoin(5,294) |
| 1004 | sub_7C893E @0x7c6cb4 | `sub_406549(7)` + `sub_4065A6(-v)` @0x7c8a09/0x7c8a14 | 7 负 | **存钱**（StorageMesoPacket 负数）＝BtInCoin(236,294) |
| 1 / 2 | vtable+52 通用回调 @0x7c6ca5/0x7c6cb2 | — | — | 双击/选中列表项通用处理 |
| （关闭，另） | sub_7C6108 | `sub_406549(8)` @0x7c612b | 8 | **关闭仓库**（StorageClosePacket mode8） |

> 字节级证据：所有按钮 case 函数均以 `sub_6EC9CE(&buf, a2: 62)` 构造同一个 OutPacket（opcode 62 为该 IDA 库实测值），再 `sub_406549(&buf, a2: mode)` 写子操作码。本端 StoragePackets.h 记 opcode=STORAGE(309)，两端 opcode 数值不同但**子码 4/5/6/7/8 语义完全一致**（源码注释声明与 s9 对齐）。BtGet/BtPut/BtGetAll/BtExit 四态贴图在 IMG 里存在，但 IDA case 里未见独立 case 分支（可能复用双击/关闭或走通用 vtable 回调），标注为"IDA 未取到独立 case"。

## 4. OnPacket / 数据更新读取字段（地址：0x7C6C2D）

| 条件 | 地址 | 判定 |
| --- | --- | --- |
| `a2 == 1006 \|\| a2 == 1007` | 0x7c6c41 | 列表控件更新（滚动/重绘），与 OnCreate 的 id1006/1007 对应 |
| `a2 == 1005 && a3 == 500` | 0x7c6c50 | 列表数据装载（a3==500 为数量/标志），与 id1005 列表对应 |

- 本端 UIStorage.cpp:166-185 对应字段：`set_storage(slots, meso, items)` / `update_items(slots, items)` / `set_meso(slots, meso)` → 字段 = **slots(容量) / meso(金币) / items(slot+itemid+quantity)**。
- IDA 侧细粒度字段偏移（meso 具体读 self+offset、槽位数组 struct）未取到：反编译 0x7c6c2d 只暴露上述 case 条件，未追到字段级读取；已尝试方法 = decompile(0x7c6c2d) 全文 + vtable 相邻 0x7c76fd（0x1687 字节主体，未细分）。按 lead 收敛要求不再深挖，标注未取到。

## 5. 未取到项 + 已尝试方法（诚实清单）

| 未取到 | 已尝试方法 |
| --- | --- |
| StringPool 索引 → 明文资源名（SP 2854/1822/1823/1824/1825/2856/2857/2859/2860/1253） | `find(type=string, Bt*/Trunk)` 0 命中；`find_regex(Bt..., UIWindow, 中文文案)` 0 命中；`analyze_batch(0x81c6c9, include_strings)` n=0 |
| 背景/按钮尺寸硬编码 | `find(immediate, 463/318/232/199/35/162)` + `insn_query(op_any, start=0x810000,end=0x8c0000)`；463 命中 sub_52313A(配498)/sub_6E8BC2(索引用) 均证伪；窗口区间 463=0、232=1(栈分配)、318=2(控件工厂参数) |
| OnPacket 字段级偏移 | decompile 0x7c6c2d 全文 + 0x7c76fd（未细分） |
| BtGet/BtPut/BtExit/BtGetAll/BtCoin 的独立 id | OnCreate 仅 9 个 Invoke，未覆盖全部 8 按钮名；本端源码只落地 3 按钮(BtSort/BtInCoin/BtOutCoin)+系统 X 关闭，其余为原生 IMG 有素材但本端未建 |

## 6. 交叉验证来源

- 本端源码 `IO/UITypes/UIStorage.cpp:43-59`：注释含 `CTrunkDlg::OnCreate@0x7c618e` 与 BtSort(154,55)/BtInCoin(236,294)/BtOutCoin(5,294) —— 这是本轮定位的起点，且与 IDA 实测三方吻合。
- 本端 `Net/Packets/StoragePackets.h:37-82`：mode 4=取/5=存/6=整理/7=金币(正取负存)/8=关闭 —— 与 IDA case 子码逐条吻合。
- IDA MCP 原始输出落盘：`_xy_test_temp/ida_dlg_probe{1..19}_out.json`、`ida_schema_083.txt`。

*本记录全程只读；真机行为未验证。*

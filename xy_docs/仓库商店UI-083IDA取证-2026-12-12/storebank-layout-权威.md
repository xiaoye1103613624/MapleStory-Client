# CStoreBankDlg 原生布局 — 083 IDA 权威取证

> 日期 2026-12-12。任务：只读深挖 beidou083 IDA + port-095 完整反编译，还原个人商店仓库（StoreBank/Fredrick 寄存）原生布局。
> 证据源：`E:\project\_ida_beidou\BeiDou.exe.i64`（IDA MCP 13337，hexrays ready，imagebase 0x400000）+ `docs/features/port-095/evidence/opcode-v95/dec/_OnPacket_CStoreBankDlg...c` + orange-wz(10012, 128B/GMS/TSPHKw==) IMG + 本端源码。
> **全程只读；真机未验。凡是 IDA 未取到的条目一律标"未取到 + 已尝试"，不猜。**

---

## 0. 本轮突破：上一轮为什么全军覆没（RCA 根因）

上一轮 `ida-storebank.md` 8 类方法全 0 命中，根因是**搜错维度**：
- 083 IDB 是 **stripped** 客户端，类名/资源名/控件名不进字符串缓存。本轮用 IDAPython 直接遍历全部 2040 条字符串，`storebank|fredrick|getall|bank|storage|warehouse|mesos|寄存|仓库|金币|个人商店` 全部 **HITS=0**（`_xy_test_temp/sb_py_strings.py`）。搜字面串从根上不可能命中。
- 尺寸立即数（232/318/199/35）由 IMG 资源决定，IDA 不硬编码（上一轮已证伪，正确）。
- **正确抓手 = opcode64 发包链 + vtable 反查**：本端 `FredrickPackets.h` 的 GetAll=0x1A(26)/Exit=0x1C(28) 是唯一跨版本稳定的锚点。本轮用 IDAPython 枚举全部 `sub_6EC9CE(opcode)` 调用，精确定位到 3 个 opcode=64 发包函数，再由其 xref 找到 vtable，dump 出 OnCreate。**上一轮 `ida-storebank.md:28` 只列了 push 26/28/64 的散落点，没有追 `sub_6EC9CE(&buf,64)` 的 callee 链 = 真正的漏网之鱼。**

---

## 1. CStoreBankDlg 函数族（全部带 IDA 地址）

VTable 基址 `off_B001B0`（`0xb001b0`），由构造函数 `sub_79B877@0x79B877` 写入（`*this = &off_B001B0` @0x79b8dd；同族 Trunk 构造写 `off_B37518` @0x7c8d7c）。

| 项 | 地址 | 证据（IDA 逐行） |
| --- | --- | --- |
| 构造函数 | **0x79B877**（sub_79B877, size 0xc8） | `sub_4EDDB3(this)` + `*this=&off_B001B0`@0x79b8dd + `sub_406276(idx=1829)`@0x79b902（加载窗口标题资源），同构 Trunk 构造 0x7C8CD7 |
| 析构函数 | 0x79B975（sub_79B975） | `*(this-2)=&off_B001B0`@0x79b983，逐个 Release this+40/41/42/46/47 控件 |
| **OnCreate** | **0x79A0FF**（sub_79A0FF, size 1178=0x49a） | vtable 槽 `0xb001bc=0x79a0ff`；函数体含 SP idx 1827/1828/2861/1253/2360 + 3 次 COM Invoke（见 §2） |
| OnButtonClicked | **0x79A601**（sub_79A601, size 49） | vtable 槽 `0xb001d0=0x79a601`；`if(a2==1000) sub_79B21A()`@0x79a60f；`a2==1/2`→vtable+52 通用回调 |
| OnPacket/数据更新 | 0x79A5C8（sub_79A5C8, size 57） | vtable 槽 `0xb001cc`：`a2==1001 && a3∈[300,304]`→sub_9E04C9(0)；`a3==100`→vtable+32 回调 |
| 列表项选中/双击 | 0x79A599（sub_79A599, size 47） | vtable 槽 `0xb001d4`：`sub_9E01E7` 后 `(a2>=64)+1` 分支 |
| **Exit 发包（关窗）** | **0x79A090**（sub_79A090, size 92） | `sub_6EC9CE(&v3, 64)`@0x79a0a5 + `sub_406549(&v3, 28)`@0x79a0b3（mode=28=0x1C）→ 本端 FredrickExitPacket |
| **GetAll 发包** | **0x79B21A**（sub_79B21A, size 508） | `sub_6EC9CE(&v2,64)`@0x79b238 + `sub_406549(&v2,26)`@0x79b246（mode=26=0x1A）+ `*(this+47)=1`@0x79b261（防重复）；由 OnButtonClicked case1000 调用 |
| 计算手续费确认（mode27） | 0x79B27D（sub_79B27D, size 2129） | `sub_6EC9CE(&v16,64)`@0x79b338 + `sub_406549(&v16,27)`@0x79b346；由 0x79B382 调用（`@0x79b643`），后者再由 0x531325（`@0x5316c0`）调用 |
| OnCreate 附属初始化 | 0x79A0EC（sub_79A0EC） | vtable 槽 `0xb001e8`：`sub_79A632(this)`@0x79a0ef |

> vtable 全槽 dump 存证：`_xy_test_temp/sb_probe_h_out.json`（0xb00180~0xb001e8 每 4B 一槽，含签名/大小/反编译首行）。

---

## 2. 逐控件表（OnCreate `sub_79A0FF@0x79A0FF` 权威，坐标来自 COM Invoke 立即数）

COM Invoke 签名（与 `ida-trunk.md:22` 同构）：`vtable+32(this, a2=this, a3=ctrl_id, a4=x, a5=y, ...)`；资源来自 `sub_406292/406276(SP idx)`。

| ctrl_id | (x, y[, w, h]) | Invoke 地址 | SP idx | 语义（证据） |
| --- | --- | --- | --- | --- |
| 2 | (154, 15) | **0x79A27D** | 1827 | 顶部控件（小 id 常量，非 1000 段）；与 Trunk id=2@(154,15) SP2854 位置一致但 SP 不同（083 资源索引差异） |
| 1000 | (154, 35) | **0x79A306** | 1828 | **GetAll 按钮** — OnButtonClicked `case1000→sub_79B21A`（GetAll mode26）；本端 IMG 节点 `BtGetAll`（70×19 4态）。坐标 (154,35) 与 Trunk id1000(select 取出)@(154,35) 相同 |
| 1001 | (1, 3, 210, 88) + 二次参数 197 | **0x79A35A** | 1253 | **列表/滚动区控件**（四参数矩形 + `*(this+148)+52=180`@0x79a363 设行高/上限）；非按钮。**这是寄存道具的列表容器**，其内部 5 行由控件自身按 `en`(199×35) 绘制，不在 OnCreate 逐个 CreateCtrl |

- OnCreate 内 `sub_406276` 调用序列：`1827`(id=2) → `1828`(id=1000) → `2861`（`v50=2861`@0x79a1f6 → sub_406276@0x79a20a，配 `sub_41CF93` 写宽字符串，疑似标题/文本） → `1253`(id=1001) → `2360`（`sub_406292@0x79a4da`，配 `sub_41E527(this+196)`，末尾注释控件/文本）。
- **OnCreate 只有 3 次 COM Invoke**（id=2/1000/1001），**没有 BtExit 按钮的 CreateCtrl**。IMG `StoreBank/BtExit`（70×19 4态）有素材但原生不创建可见按钮——关窗走系统 X / vtable `0xb001e4` 的 ExitReq(0x79A090)。这解释了为何 IMG 有 BtExit 而 IDA case 里无对应按钮 case。
- 背景 backgrnd 232×318、en 199×35 由 IMG 资源决定，IDA 无硬编码（上一轮 `ida-storebank.md:25-26` 已证伪立即数路线，本轮不重复）。

---

## 3. 寄存道具显示 / en 行框（问题 2）

- **en(199×35) 是列表条目框**，非每行一个 CreateCtrl：`id=1001` 控件是矩形 `(1,3,210,88)`（OnCreate @0x79A35A），矩形宽 210 ≈ en 宽 199 + 边距，高 88 ≈ **2 行 ×35 + 余量**（不是 5 行）。
- 行数：`ida-trunk.md:78-81` 的 Trunk OnPacket case9 用 `m_nCurPos+4`（滚动条 5 项窗口），但 StoreBank 的 `id=1001` 矩形高 88，**按 35px 行框算约 2 行可见**；更精确的可见行数由控件内部绘制逻辑决定，**IDA OnCreate 未暴露行数常量 → 标"未取到 + 已尝试"**（已尝试：dump OnCreate 全部 Invoke、反编译 OnPacket 0x79B382 前 200 行、扫 35/40/88 立即数；无行循环常量）。
- 图标绘制坐标公式：**IDA 未取到**（绘制在列表控件 `sub_9DEB57@0x9DEB57` size 45631 巨型虚函数内部，未细分到逐图标 draw 调用）。已尝试：反编译 0x9DEB57（45631 字节，变量名 v4..v214 无图标 draw 语义）；img 侧只有 en origin（r24 记录的 `(877087568,43859)` 为解析错位值，不可信）。**本端 `UIStoreBank.cpp:109-116` 的 `ROW_Y0=88/ROW_STEP=40/5行` 是上一轮像素猜测，无 IDA 证据，不得当作权威。**

---

## 4. BtExit / BtGetAll 真实坐标（问题 3）

| 按钮 | 本端源码值 | 083 IDA 权威值 | 判定 |
| --- | --- | --- | --- |
| BtGetAll | (70, 278)（`UIStoreBank.cpp:58`） | **(154, 35)**（OnCreate id1000 @0x79A306） | ❌ **本端错了**。真实 GetAll 按钮在 (154,35)，不是右下角 (70,278) |
| BtExit | (211, 5)（`UIStoreBank.cpp:56`） | **原生无此按钮控件**（OnCreate 无第 4 个 Invoke；关窗走 vtable ExitReq 0x79A090） | ❌ 本端自建了原生没有的按钮；原生 IMG 有 BtExit 素材但不 CreateCtrl |

> 上一轮 `(211,5)/(70,278)` 的来源：`UIStoreBank.cpp:56/58` 本端硬编码，**从未通过 IDA 校准**（`缺口分析-初始.md:44` 已如实标注"未经 IDA 校准"）。本轮 IDA 证明这两个坐标在 083 无 UI 构造语境：`211` 仅命中 `add eax,0D3h` 算法、`278` 命中 `sub_7D1FC5` 巨型函数内部常量（`ida-storebank.md:27` 已证伪）。**上一轮把它当权威是错误根源。**

---

## 5. 顶部 "Mesos: 0" 输入框 / 底部金币条（问题 4）

- **背景烘焙**：`缺口分析-初始.md:9` 用 orange-wz 从 live `UIWindow.img/StoreBank/backgrnd`(232×318) 导出 PNG，与用户截图逐像素一致——"米色顶栏 + 浅蓝列表 + 底部金币条"全在 backgrnd 位图里，**不是控件**。
- **Mesos 数字**：本端 `UIStoreBank.cpp:60/104` 用 `mesolabel`(A12M 白字) 在 `position+(20,48)` 绘制文本；原生侧 OnCreate 无独立 mesos 输入框 CreateCtrl（3 个 Invoke 已列全），数值由列表控件/文本控件更新。**"Mesos: 0" 的框是背景贴图，数字是动态文本** —— 此判定基于"背景逐像素一致 + OnCreate 无第 4/5 个输入框 Invoke"，非直接看到 IDA 画字调用（画字在 0x9DEB57 巨型虚函数内，未细分）。
- **Search 输入框**：**原生无**。OnCreate 无搜索框 Invoke；IMG `StoreBank` 节点树只有 `BtExit/BtGetAll/backgrnd/en`（r24 证据 16 行），无 search/edit 节点。**未取到 + 已尝试**：orange-wz `get_node_tree_json(StoreBank)` 报 `Index 48 out of bounds for length 45`（解析异常，AGENTS.md §2 已备案），改用 r24 节点树 + `缺口分析-初始.md:27-32` 的完整 IMG 清单交叉确认。
- **金币输入框**：原生 StoreBank 无金币输入（Trunk 才有 BtCoin/BtInCoin/BtOutCoin）；底部金币条是背景贴图。

---

## 6. 095 vs 083 版本差异（问题 5）

| 维度 | 095（GMS v95，带符号） | 083（BeiDou v83，stripped） | 影响 |
| --- | --- | --- | --- |
| opcode 映射 | 收包 369/370（`dec...c:62/165`），发送 69=FREDRICK_ACTION（opcode-map-v95-vs-s9.md:109） | 发包 opcode 64（IDA `sub_6EC9CE(...,64)` ×3），收发子码 mode 26/27/28 | **数值完全不同**，但子码 0x1A/0x1B/0x1C 语义一致 |
| 控件成员名 | `m_pBtGet`（`dec...c:88`）、`RemoveAll`/`SendGetAllRequest`/`SetStoreBankDlg`/`SendCalculateFeeRequest` | 无符号；按钮 id=1000/1001/2 | 095 的 `m_pBtGet` ≠ IMG `BtGetAll`；095 多出 `m_pBtGet`（取单个）控件，083 OnCreate 仅 3 Invoke → **095 比 083 多一个"取单个"按钮**，布局不同 |
| 095 反编译的列表 | `RemoveAll()` + `InvalidateRect()` + `m_pBtGet.p->SetEnable(0)`（case30 取完禁用取按钮） | 083 case1000→GetAll mode26 + `*(this+47)=1` 防重复 | 095 有独立"取单个"按钮状态管理，083 用标志位；**不能直接把 095 布局套到 083** |
| 窗口标题/资源 | StringPool SP_3521~3530（消息串） | SP idx 1827/1828/2861/1253/2360/1829（资源/标题） | 索引体系不同，不可跨版本引用 |

**结论**：095 反编译只能用来确认"控件成员语义/业务子码"，**不能用来推 083 布局坐标**；本轮 083 布局全部取自 083 IDA 实测。

---

## 7. 上一轮错误点 + 本轮修正

| # | 上一轮做法 | 错误性质 | 本轮修正（带证据） |
| --- | --- | --- | --- |
| 1 | 用 4 列×32px 网格画道具 | 像素猜测，无 IDA | 改按 id1001 列表控件 `(1,3,210,88)` 的原生容器；不自建网格 |
| 2 | 改成 5 行×40px / ROW_Y0=88（`UIStoreBank.cpp:109-113`） | 仍是像素猜测 | 行数/图标公式 IDA 未取到，标诚实缺口（§3） |
| 3 | BtGetAll@(70,278) 当权威 | 本端硬编码未校准 | IDA 权威 (154,35)（§4） |
| 4 | 自建 BtExit@(211,5) | 原生无此控件 | 原生无 BtExit CreateCtrl，关窗走 vtable ExitReq（§4） |
| 5 | 只搜字面串/尺寸反查 OnCreate | 维度错误（stripped 客户端） | opcode64 发包链 → vtable → OnCreate（§0/§1） |
| 6 | 拿 095 控件成员推 083 布局 | 版本差异未识别 | 095 仅作语义参考，布局取 083 实测（§6） |

---

## 8. 诚实缺口清单（未取到 + 已尝试）

| 未取到 | 已尝试方法 |
| --- | --- |
| en 行框精确行数 + 图标 draw 坐标公式 | dump OnCreate 3 个 Invoke；反编译列表绘制虚函数 `sub_9DEB57@0x9DEB57`（45631B，未细分）；扫 35/40/88 立即数；orange-wz en origin 解析错位（r24 `(877087568,43859)`） |
| StringPool idx→明文资源名（1827/1828/1829/2861/1253/2360） | IDAPython 全字符串遍历 2040 条 HITS=0；`find(type=string)` 0；stripped 客户端资源名不落盘 |
| OnPacket 逐字段偏移（mesos/items 读 self+offset） | 反编译 0x79B382（11264B）+ 0x9DEB57（45631B，未细分） |
| orange-wz StoreBank IMG 完整 tree | `get_node_tree_json` / `get_node_detail` 均报 `Index 48 out of bounds for length 45`（解析异常），改用 r24 节点树 + 缺口分析文档已导出的 PNG/尺寸交叉确认 |

---

## 9. 证据文件索引

- IDA 原始输出：`_xy_test_temp/sb_probe_{a,b,d,e,f,g,h,i,j,k,l}_out.json`；OnCreate 可读反编译 `sb_probe_i_readable.txt`；vtable dump `sb_probe_h_out.json`；构造/发包 `sb_probe_k_out.json`/`sb_probe_f_readable.txt`。
- IDAPython 脚本：`sb_py_strings.py`（全字符串=0）、`sb_py_op64.py`（opcode64 发包链）、`sb_py_vt2.py`（vtable 反查）、`sb_py_vtdump.py`（全槽）、`sb_py_final.py`（构造/调用者）、`sb_py_oncreate_table.py`（控件表）。
- orange-wz：`_xy_test_temp/owz_sb_query.py` / `owz_sb_query_out.json`（解析异常原始文本）。
- 交叉文档：`ida-trunk.md`（同族 Trunk 完整逆向）、`缺口分析-初始.md`（IMG 逐像素比对）、`r24/storebank_wz_nodes.txt`（IMG 节点树）、port-095 `dec/_OnPacket_CStoreBankDlg...c`（095 语义）。
- **真机未验**：以上均为静态取证；任何"已修复/已对齐"结论须以真机截图与 live 产物 SHA 复核后才成立。

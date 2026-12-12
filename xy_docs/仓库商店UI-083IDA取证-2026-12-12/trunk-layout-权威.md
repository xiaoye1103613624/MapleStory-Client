# CTrunkDlg 原生布局与控件语义（083 / beidou083）— 权威取证

> 2026-12-12。基准：083/v83（**禁止引 095 符号/IDB 作依据**，095 仅作逻辑印证）。
> IDB：`E:\project\_ida_beidou\BeiDou.exe.i64`（imagebase 0x400000，hexrays ready；server_health status=ok, idb_path 实测）。
> 全程只读 IDA MCP + orange-wz MCP；**真机未验**，如实声明。
> 目的：纠正上一轮「凭 IMG 有素材臆造按钮 + Tab 坐标靠猜」的错误，作为重写的唯一依据。

---

## 0. 一句话结论（顶层设计）

原生 CTrunkDlg::OnCreate **只创建 9 个控件 = 6 按钮 + 1 个 CCtrlTab(5 页签) + 2 个 CCtrlScrollBar**。
IMG 里 8 个 Bt* 按钮素材 ≠ 8 个原生按钮：原生只有 6 个按钮控件，BtGetAll/BtCoin/BtExit 无独立 Invoke。
上一轮把 id=2 按钮坐标 (154,15) 误当页签起点做 `154+i*28` 横排 = 臆造，盖住米色头像框。

---

## 1. 证据来源（地址级）

| 证据 | 地址 / 文件 | 关键内容 |
| --- | --- | --- |
| OnCreate 全文 | **0x7C618E**（sub_7C618E，size 0xa65） | 9 次控件创建 Invoke + 5 项 Tab 循环（`for Value=0; Value<5`） |
| 构造函数 | 0x7C8CD7 | `*this=&off_B37518`（vtable），SP1826 设标题 |
| OnButtonClicked | 0x7C6C84 | case 1000/1001/1002/1003/1004 + case 1/2 |
| OnPacket | 0x7C6C2D | case 1005(Tab 切换) / 1006/1007(ScrollBar) / case1005&&a3==500 |
| 鼠标按下/抬起 | 0x7C6CE0 | WM_LBUTTONDOWN=513 / UP=515，写 this+59/+60 两区选中项 |
| 绘制区 A | sub_7C77EE（0x468 bytes） | 存入区道具绘制，Y 从 107 起 |
| 绘制区 B | sub_7C7C56（0x40e bytes） | 取出区道具绘制，Y 从 147 起 |
| 绘制调度 | sub_7C76FD | 依次调 7C77EE / 7C7C56 / 7C8064，含数值 190/418 |
| vtable | 0xB37518 | +0xc=OnCreate(0x7c618e)，+0x1c=OnPacket(0x7c6c2d)，+0x20=OnClick(0x7c6c84)，+0x34=Close(0x7c6108) |
| 控件工厂 | 0x4258E4(按钮/off_AF0C10)、0x4DD4FF(Tab/off_AF2FF8)、0x4D6CD3(ScrollBar/off_AF2E94) | 工厂 vtable 定性 |
| 095 逻辑印证 | `docs/features/port-095/evidence/opcode-v95/dec/_OnPacket_CTrunkDlg__SAXAAVCInPacket___Z.c` | m_pTab(CCtrlTab)、m_pSBPut/m_pSBGet(CCtrlScrollBar)、`get_tab_from_item_typeindex<=4`、每屏 `nCurPos+4` |

落盘原始输出：`_xy_test_temp/oncreate_code.txt`、`onclick_code.txt`、`ctor_code.txt`、`onpacket_083.txt`、`draw_0.txt`、`draw2_0.txt`、`draw2_1.txt`、`out_trunk_oncreate.json`、`out_trunk_sig*.json`、`out_owz_trunk2_ascii.json`。

---

## 2. COM Invoke 签名核对（回答"a3/a4/a5 误读"）

上一轮疑惑：把 COM Invoke 的 a3/a4/a5 当 id/x/y 是否正确？

**结论：正确，但上一轮把「id=2 的坐标 (154,15)」误当成了页签起点，且控件类型定性全错。**

反汇编实证（@0x7c63db，id=2 按钮调用现场，stdcall 从右往左 push）：

```asm
7c63ce push edx        ; a7 = 控件配置/bytecode
7c63cf push 0          ; a6 = 0
7c63d1 push 0Fh        ; a5 = 15  (Y)
7c63d3 push 9Ah        ; a4 = 154 (X)
7c63d8 push 2          ; a3 = 2   (控件 id)
7c63da push esi        ; a2 = this
7c63db call dword ptr [eax+20h]   ; 虚函数槽 +0x20 = 按钮 Create
```

即 `Invoke(a1=控件对象, a2=窗口this, a3=id, a4=X, a5=Y, a6=flag, a7=cfg)`。
- 按钮/ScrollBar 走虚函数槽 **`+0x20`**（HexRays 显示 `+32` 是十进制，=0x20）。
- id=1005(Tab) 与 id=1006/1007(ScrollBar) 的 create 调用参数个数更多（矩形四元组），但 a3=id 仍成立。

坐标三方交叉验证（IDA 立即数 == 本端源码注释 == case 发包语义）：
- (154,55)=BtSort → case1002 mode6 整理；UIStorage.cpp:52 注释吻合。
- (5,294)=取钱 → case1003 mode7 正值；UIStorage.cpp:54 吻合。
- (236,294)=存钱 → case1004 mode7 负值；UIStorage.cpp:53 吻合。

---

## 3. 完整控件表（OnCreate 逐控件，权威）

控件工厂类型判定依据：
- **按钮** = `sub_403065(dword_BF0B00, 0x5A4)` 分配 + `sub_4258E4` 构造（vtable `off_AF0C10`）+ Invoke 槽 `+0x20`。
- **CCtrlTab** = `sub_403065(..., 0x68)` 分配 + `sub_4DD4FF` 构造（vtable `off_AF2FF8`）+ Invoke @0x7c6690（槽 `+8`）+ 紧接 `for(Value=0;Value<5)` AddTab。
- **CCtrlScrollBar** = `sub_403065(..., 0x74)` 分配 + `sub_4D6CD3` 构造（vtable `off_AF2E94`）+ Invoke @0x7c69f2/@0x7c6a50 + 直接写 `*(ctrl+52)=CurPos`。

| # | id | 类型 | 坐标 / 参数（IDA 立即数） | 资源加载(SP 索引) | 功能（case 交叉验证） | Invoke 地址 | 原生建 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 2 | 按钮 | **(154,15)** | SP2855(`sub_406276`) | 通用回调 `vtable+52(2)`；疑切换窗口/其他（SP 名未取到明文） | 0x7C63DB | ✅ |
| 2 | 1000 | 按钮 | **(154,35)** | SP1823 | case1000→sub_7C83AF→mode4 **取出道具**（功能对应 BtGet） | 0x7C6455 | ✅ |
| 3 | 1001 | 按钮 | **(384,15)** | SP1824 | case1001→sub_7C858C→mode5 **存入道具**（功能对应 BtPut） | 0x7C64CF | ✅ |
| 4 | 1002 | 按钮 | **(154,55)** | SP1825 | case1002→sub_7C8824→mode6 **整理**＝BtSort | 0x7C6549 | ✅ |
| 5 | 1003 | 按钮 | **(5,294)** | SP2856 | case1003→sub_7C8887→mode7 正 **取钱**＝BtOutCoin | 0x7C65C3 | ✅ |
| 6 | 1004 | 按钮 | **(236,294)** | SP2857 | case1004→sub_7C893E→mode7 负 **存钱**＝BtInCoin | 0x7C6641 | ✅ |
| 7 | 1005 | **CCtrlTab**（5 页签） | 创建参数 `(2,235,92,222,0)`（见 §4 解读） | SP2859 / SP2860(5 项) | Tab 分类切换；case1005&&a3==500→sub_7C6CD8 | 0x7C6690 | ✅ |
| 8 | 1006 | **CCtrlScrollBar** | 汇编 push 逆序 `(1,3,210,88,197,1006,this)` | —（sub_4D6CD3/SP116） | 存入区滚动条；case1006 数据更新 | 0x7C69F2 | ✅ |
| 9 | 1007 | **CCtrlScrollBar** | `(1,3,441,127,158,1007,this)` | —（sub_4D6CD3/SP116） | 取出区滚动条；case1007 数据更新 | 0x7C6A50 | ✅ |

补充成员（非 Invoke 控件，随窗口加载）：
- OnCreate 起始：`sub_406292(2854)`→`sub_41E527(this+232)`、`sub_406292(1822)`→`sub_41E527(this+236)`（背景/图片类资源，非按钮）。
- `sub_406292(1253)`→`this+228`（文本/sprite 资源）。
- `sub_98A707(18)`→`this+224`。
- this+240/244 = -1，this+260 = 0（状态初始化，0x7c6b9d/0x7c6ba4/0x7c6bad）。

> **资源名 ↔ SP 索引明文未取到**：IDA 字符串缓存无 "BtSort/BtGet" 等明文（已尝试 `find(type=string)` / `find_regex` / `analyze_batch(0x81c6c9, include_strings)` 全部 0 命中）。id↔功能靠「坐标三方吻合 + case 发包子码语义」闭环，**不是靠读取资源名**。

---

## 4. Tab 页签：数量 / 位置 / 横竖排（回答"是否横排盖住头像框"）

### 4.1 数量 = 5（已证实）
OnCreate 的 `for ( Value = 0; Value < 5; ++Value )`（0x7c6888）用 `sub_4286A2(Value)`＝`_itoa(Value,10)`（0x4286A2）生成 "0".."4"，通过 `sub_4DE0E2` 加 5 个页签项（0x7c694f）。
095 逻辑印证：`tab_from_item_typeindex <= 4`（OnPacket.c:68）、`m_nSnapshotTI>0 && <=5`（:65）→ **5 分类**（装备/消耗/设置/其它/特殊，与 IMG Tab/enabled 5 帧一致）。

### 4.2 是真正的页签控件，不是"列表项分类图标"
- 工厂 `sub_4DD4FF`（0x68 类型，vtable off_AF2FF8，内部 `sub_406276(1410)`）与按钮工厂（0x5A4）**不同**。
- 095 反编译明确 `CCtrlTab *p = v5->m_pTab.p; CCtrlTab::SetTab(p, tab)`（OnPacket.c:70-72）——原生把它当 Tab 控件且会 SetTab。
- IMG：`Trunk/Tab/enabled[0..4]` = 27×16/15，`disabled[0..4]` = 26×14（orange-wz `get_node_tree_json` 实测，ARGB8888，origin (0,0)）。

### 4.3 位置 / 横竖排（诚实标注证据边界）
- Tab 控件 id=1005 的 create 参数（反汇编 @0x7c6661 逆序）：`(this, 1005, 2, 235, 92, 222, 0)`。
- **逐页签的屏幕坐标 IDA OnCreate 未给出**：CCtrlTab 内部自绘页签，OnCreate 只建一个容器控件 + 5 个 AddTab 项；没有 `154+i*28` 这类逐项坐标写入。
- 从素材尺寸反推（**推断，非 IDA 实证**）：单页签 27×16，5 帧；容器参数高(222)>宽(92)，若按容器竖排 5×(27 宽) 与 92 宽相近、5×16=80 远小于 222——**更可能是竖排或靠左分类列**，但容器矩形与页签像素并不严格自洽，**无法从 IDA 钉死横/竖排与逐项 (x,y)**。
- **上一轮错误定性**：`(154+i*28, 15)` 的 154/15 实际是 **id=2 按钮**的坐标（0x7c63db），把它当页签起点横排是张冠李戴；28 这个步长来自绘制函数 `v53=28*CurPos`（数据行步进），与页签无关。米色头像框被盖就是这么来的。

> 未取到项：Tab 逐页签精确 (x,y) 与横/竖排定论。已尝试：OnCreate 全文反编译（0x7C618E）、id1005 调用现场 disasm（0x7c6661）、for 循环 AddTab（0x7c6888）、095 OnPacket SetTab、IMG Tab 树 origin(0,0)。结论：原生由 CCtrlTab 内部绘制，IDA 无逐项坐标，禁止编造；重写时应复用原生 CCtrlTab 行为，不要手写 154+i*28。

---

## 5. 按钮逐个：原生建 / 不建（回答"IMG 8 按钮但只建一部分"）

IMG `Trunk` 实际节点（orange-wz `list_children` 实测）：backgrnd, select, en, **BtGet, BtPut, BtExit, Tab, BtOutCoin, BtInCoin, BtGetAll, BtCoin, BtSort**（CANVAS/LIST_PROPERTY）。

| IMG 按钮素材 | 尺寸 | 原生是否建独立按钮控件 | 依据 |
| --- | --- | --- | --- |
| BtSort | 71×18 | ✅ 建（id1002, 154,55） | SP1825 + case1002 mode6 整理 |
| BtInCoin | 36×18 | ✅ 建（id1004, 236,294） | SP2857 + case1004 mode7 负 |
| BtOutCoin | 36×18 | ✅ 建（id1003, 5,294） | SP2856 + case1003 mode7 正 |
| BtGet（掏出道具） | 70×19 | ⚠️ 功能上存在（id1000, 154,35 → mode4 取出），但**资源名↔SP1823 明文未取到**，不能断定用的就是 BtGet 贴图 | case1000 + 坐标 |
| BtPut（道具保管） | 70×19 | ⚠️ 功能上存在（id1001, 384,15 → mode5 存入），SP1824 明文未取到 | case1001 + 坐标 |
| （id2, 154,15） | — | ✅ 建了一个按钮，SP2855，**功能/资源名未取到明文**；疑切换窗口 | 0x7c63db case2 通用回调 |
| BtGetAll | 70×19 | ❌ 原生不建（OnCreate 6 个按钮 case 无对应；关闭/全取走别的路径） | OnClick case 仅 1000-1004 |
| BtCoin | 36×18 | ❌ 原生不建独立按钮（金币用 sub_7C8064/190/418 文本绘制） | 无 Invoke；draw 调度 @0x7c77aa |
| BtExit（退出仓库） | 70×19 | ❌ 不作为窗口按钮建；关闭走 `sub_7C6108`(vtable+0x34) 发 mode8 关闭包 | 0x7c6108 |

**核心**：8 个 IMG 按钮素材 ≠ 8 个原生按钮；原生 Invoke 只建 6 个按钮（含 1 个功能未明 id2）。BtGetAll/BtCoin/BtExit 无独立 Invoke，属"IMG 有素材但原生不建"，**禁止臆造**。

---

## 6. 两个列表区绘制公式（回答"select/en 怎么用、公式是什么"）

### 6.1 双列表区（已证实）
- 存入区绘制：`sub_7C77EE`（被 sub_7C76FD @0x7c7765 调用）。
- 取出区绘制：`sub_7C7C56`（@0x7c7784 调用）。
- 鼠标交互 0x7C6CE0：WM_LBUTTONDOWN(513)/UP(515) 写 `this+59`(存入选中)/`this+60`(取出选中)，双击调 `sub_7C83AF`(取)/`sub_7C858C`(存)。

### 6.2 行坐标公式（IDA 立即数实证）

| 区 | 起始 Y | 步进 | 终止 | 行 Y 序列 | 证据 |
| --- | --- | --- | --- | --- | --- |
| 存入区(sub_7C77EE) | **107** | +40 | `<307` | 107,147,187,227,267 | `v59=107`(0x7c781d)、`v59+=40`(0x7c7c20)、`while(v59<307)`(0x7c7c2e) |
| 取出区(sub_7C7C56) | **147** | +40 | `<307` | 147,187,227,267 | `v60=147`(0x7c7c82)、`v60+=40`(0x7c802e)、`while(v60<307)`(0x7c803c) |

- 数据行索引：`v53 = 28 * ScrollBarCurPos`（0x7c781a / 0x7c7c7f），每行 `v53 += 28`（0x7c7c1c / 0x7c802a）→ **每个道具 slot 数据步长 28 字节**。
- ScrollBar CurPos 来源：`*(ctrl+56)`；存入区 ctrl=`*(this+47)`→this+188(id1006)，取出区 ctrl=`*(this+49)`→this+196(id1007)。
- 每屏 5 行，与 095 `nCurPos+4`（OnPacket.c:80）一致。

### 6.3 选中框 / 条目框 / 文本坐标
- 选中框/图标绘制基准 Y = `行Y - 20`（0x7c7874 `v42=v59-20`；0x7c7d02 `v42=v60-20`）。
- 数量文本：存入区 `x=9, y=行Y+14`（v40=9 @0x7c7991，v41=v59+14 @0x7c7990）；取出区 `x=238, y=行Y+14`（v40=238 @0x7c7d8a）。
- 金币/数值绘制：sub_7C8064 用 190 / 418（0x7c7789/0x7c77aa）。
- select(162×35)、en(199×35) 素材经控件 sprite 接口（ComPtr `+0x80` 槽，如 v3+128 @0x7c787d）绘制；**IDA 无硬编码 162/199/35**（insn_query 搜 463/199/162/35 均证伪），尺寸由 IMG 资源决定，符合"按 SP 索引加载"。选中行画 select、普通条目画 en（尺寸/语义吻合，但具体 sprite↔节点绑定无明文，标注为推断）。

---

## 7. 中文文案：烘焙贴图 or StringPool（回答第 5 问）

- **页签/按钮上的中文（如"道具排列/掏出道具/道具保管/退出仓库"）= 烘焙在贴图里**。证据：`原生按钮功能映射.md:3-4` 用 orange-wz 导出 normal 帧放大 4x 目视转录；C++/locale 搜不到属正常。IMG Tab/enabled[0..4]、Bt* 均是含中文字的 CANVAS。
- **运行时提示/错误消息 = StringPool 动态绘制**。证据：095 OnPacket.c:94/104/113/129/160/187/201 全部 `StringPool::GetString(SP_xxx)` + `CUtilDlg::Notice`；083 构造 SP1826 设标题、OnCreate SP2855/1253。
- 结论：**按钮/页签文字烘焙贴图，气泡/通知文字走 StringPool**；两者不要混。重写时按钮/页签直接贴 IMG，不要动态 drawString。

---

## 8. 上一轮错在哪（明确清单，按 skill「误判反模式」归档）

| # | 上一轮错误 | 真相（本报告证据） | 命中的反模式 |
| --- | --- | --- | --- |
| 1 | 凭 IMG 有 BtGet/BtPut 等素材就"加原生不建的按钮"，写成 8 按钮全套 | 原生 OnCreate 仅 6 个按钮 Invoke；BtGetAll/BtCoin/BtExit 无独立 Invoke；"IMG 有素材≠原生建"（门禁：IDA 无 CreateCtrl = 原生不建） | 反模式「不发明客户端能力」+「人为补充」 |
| 2 | Tab 页签坐标猜 `(154+i*28, 15)` 横排，盖住米色头像框 | (154,15) 是 id=2 **按钮**坐标(0x7c63db)；Tab 是独立 CCtrlTab(id1005)，逐项坐标 IDA 未给出，禁止手写 | 反模式 5（凭表象猜）+ 门禁 5（禁想象） |
| 3 | 把 id2 判成"tab/背景类"、id1005 判成"列表控件"、id1006/1007 含糊"滚动条/列表区" | id2=按钮；id1005=CCtrlTab；id1006/1007=CCtrlScrollBar（工厂 vtable 实证 §3） | 反模式「代码存在≠闭环」，类型未定性 |
| 4 | 把 `开发详细文档.md:9` 的"9 控件+全套按钮+5页签"当权威落实现 | 9 控件对，但"全套按钮/5页签横排"是错误衍生；应只用 IDA 实证的 6 按钮+1Tab+2ScrollBar | 反模式 1（旧结论当真理） |
| 5 | 绘制用"8列×38px 单面板网格" | 原生双列表区，行 Y=107/147 起 +40 步进、数据 28B 行距、select(162×35)/en(199×35) 行框 | 反模式 3（节点语义/坐标系错） |

---

## 9. 未取到项 + 已尝试方法（诚实清单）

| 未取到 | 已尝试方法 |
| --- | --- |
| SP 索引 → 明文资源名（2854/2855/2856/2857/2859/2860/1822/1823/1824/1825/1253/1410） | IDA `find(type=string)` / `find_regex(Bt*,UIWindow,中文)` / `analyze_batch(0x81c6c9, include_strings)` 全 0 命中；字符串缓存仅 2040 条无明文 |
| Tab 逐页签 (x,y) 与横/竖排定论 | OnCreate 全文(0x7C618E)、id1005 disasm(0x7c6661)、AddTab 循环(0x7c6888)、095 SetTab、IMG Tab origin(0,0)；原生 CCtrlTab 内部自绘，无逐项坐标 |
| select/en ↔ 具体 sprite 绑定 | 绘制函数 ComPtr `+0x80` 槽调用 + IMG 尺寸(162×35/199×35)语义吻合；IDA 无 sprite 名明文 |
| OnPacket 字段级偏移(meso/slot struct) | decompile(0x7c6c2d) 全文 + 0x7c76fd；仅暴露 case 条件，未追字段级 |
| 真机行为 | 全程只读 IDA/IMG，未启动客户端、未发包点测 |

---

## 10. 重写指引（给 lead）

1. 控件集：6 按钮(id2/1000/1001/1002/1003/1004) + 1 CCtrlTab(5 项) + 2 CCtrlScrollBar；**不要加 BtGetAll/BtCoin/BtExit 独立按钮**。
2. 按钮坐标严格用 §3 表（154,15 / 154,35 / 384,15 / 154,55 / 5,294 / 236,294）；**不要 154+i*28**。
3. Tab 用原生 CCtrlTab 语义（5 项、SetTab），不要手写页签坐标；页签文字贴 IMG，不动态绘制。
4. 双列表区行 Y=107/147 起 +40 步进，数据行 28B，选中框 select(162×35)、条目框 en(199×35)。
5. 按钮/页签文字烘焙贴图；气泡/通知走 StringPool。
6. 所有坐标以本报告 IDA 地址为据；未取到项按 §9 显式预留，禁止脑补。

*本报告全程只读；真机行为未验证。*

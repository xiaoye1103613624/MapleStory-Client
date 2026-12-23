# Fredrick / StoreBank 业务链路取证（083 IDA + s9 服务端 + 本端源码）

> 日期 2026-12-18。任务：只读取证，回答 4 个业务问题，不改任何源码。
> 证据源：
> - 083 IDA MCP 13337 = `E:\project\_ida_beidou\BeiDou.exe.i64`（BeiDou.exe，imagebase 0x400000，hexrays ready），通过 `_xy_test_temp/ida_probe_new.py` 批量调用；输出存 `_xy_test_temp/fred_batch{1..13}_out.json`。
> - 服务端 `E:\project\BeiDou-Server_s9\gms-server\...`（s9）
> - 本端 `E:\project\MapleStory-Client`（Net/Handlers、IO/UITypes）
> - 历史取证 `xy_docs/仓库商店UI-083IDA取证-2026-12-12/storebank-layout-权威.md`（下称「权威布局文档」）
>
> **全程只读；真机未验。凡 IDA 未取到的条目标「未取到 + 已尝试方法」，禁止编造。**
> **结论先行：本端 FredrickHandler 不是根因；真正的"有/无寄存物分流"在服务端，且 s9 当前存在 handler 优先拦截导致脚本分流失效的冲突。**

---

## 0. NPC id 正名（重要，任务书表述有混淆）

| 来源 | 证据 | 结论 |
| --- | --- | --- |
| s9 `NpcId.java:13-14` | `FREDRICK = 9030000; TRUNK = 9030100; // 仓库(trunk) NPC：点击开仓库` | **9030100 是普通仓库 NPC，不是 Fredrick 商店银行家**。Fredrick = 9030000。 |
| s9 `NPC.java:58-83` | `hasStoreBank()` 读 `info/storebank==1`（注释举 9030000）；`hasTrunk()` 读 `info/trunkGet/trunkPut`（注释举 9030100） | 两类 NPC 在 WZ 层已区分。 |
| 083 IDA `find type=immediate` | 9030100 **零引用**；9030000 唯一命中 `0xA1E077`，实为 `loc_89C96C+4`（字符串数据地址，非 NPC id 立即数）——`sub_A1DD99` 反编译中 `sub_9AC552(... a3:(int)&loc_89C96C + 4 ...)` @0xA1E08B | **083 客户端不硬编码 Fredrick NPC id**；交互完全由服务端包 opcode 驱动，客户端没有"双击 9030000 时判断 id 决定开窗/对话"的分支。 |

> 下文统一称 **Fredrick = 9030000（商店仓库）**；9030100 走普通仓库 `getStorage().sendStorage()`，与 Fredrick 业务无关。

---

## 1. 问题 1：双击 Fredrick NPC 后先弹对话还是直接开 StoreBank？

### 1.1 083 客户端（IDA 权威）

- 包分发总入口 `sub_531325`（IDA `0x531325`）：`switch(opcode)` 中 **opcode 310/311 → `sub_79B382`**（`@0x5316C0`，判定 `if (opcode <310 || opcode>311)` else 调用）。s9 `SendOpcode.java:316-317`：310=0x136=`FREDRICK_MESSAGE`、311=0x137=`FREDRICK`。
- `sub_79B382`（IDA `0x79B382`）是 Fredrick 收包处理器：
  - `a1==310`（FREDRICK_MESSAGE）：按 `sub_4065F3(packet)-30` 分支到不同字符串提示（`SP 3492~3496`，`@0x79b823/7cf/7a4/776/748`），走 `sub_9929DD` 提示框 → **这是"提示框"路径**。
  - `a1==311`（FREDRICK）：`v3 = byte - 35`；`v3==0`（**byte==35=0x23**）走 else 分支 `@0x79b653`：`sub_403065(dword_BF0B00, 0xC8)` → `sub_79B877()` 构造 CStoreBankDlg → `sub_799D69(this, a2)` 装载包数据 → **直接开窗，无 UINpcTalk 路径、无对话提示**。
- **结论（IDA）**：083 客户端收到 `0x23` 就开窗；收到 `FREDRICK_MESSAGE` 才出提示框。"开窗 or 对话"**不是客户端双击逻辑决定的，是服务端选择发哪个包决定的**。

### 1.2 服务端（s9 权威）

- `NPCTalkHandler.java:90-97`：
  - `if (npc.getId() == NpcId.FREDRICK || npc.hasStoreBank()) { c.sendPacket(PacketCreator.getFredrick(...)); return; }` —— **无条件发 0x23，直接开窗**；
  - `if (npc.hasTrunk() || npc.getId()==NpcId.TRUNK) { sendStorage(...); return; }` —— 9030100 走普通仓库；
  - 其他 NPC 才走脚本 `NPCScriptManager.start(...)` / `sendDefaultTalk(...)`（对话）。
- 脚本 `scripts-zh-CN/npc/9030000.js:40-53`（本应实现"有/无分流"）：
  ```
  if (!cm.hasMerchant() && cm.hasMerchantItems()) { cm.showFredrick(); }   // 有寄存物 → 开窗
  else if (cm.hasMerchant()) { cm.sendOk("你雇佣的商店已开设..."); }        // 开店中 → 对话提示
  else { cm.sendOk("你没有任何物品或金币可以取回。"); }                     // 无寄存物 → 对话提示
  cm.dispose();
  ```
- `NPCConversationManager.java:552-566`：`hasMerchantItems()` = `MERCHANT.loadItems() 非空 || getMerchantMeso()!=0`；`showFredrick()` = 无条件 `sendPacket(getFredrick(chr))`。

### 1.3 ⚠️ 服务端自身冲突（本轮最重要发现）

`NPCTalkHandler.java:90` 对 NPC id **9030000 硬匹配 + return**，导致 9030000.js 脚本的"有/无寄存物分流"**永远不会执行**。实际运行链是：双击 9030000 → handler 第 90 行直接发 0x23 → 客户端开窗（空也开）。

> **这是"用户反馈逻辑不完整"的根因候选**：脚本写了分流但 handler 抢先拦截。修本端 FredrickHandler 无法解决；应在 s9 `NPCTalkHandler` 把 9030000 从硬匹配里移出（改由脚本 `hasMerchantItems()` 分流），或删除 handler 内 `NpcId.FREDRICK` 硬编码让 `hasStoreBank()` 也失效并走脚本。

### 1.4 本端应实现的完整链路（对齐 083）

| 场景 | 服务端应发 | 083 客户端行为 | 本端现状 | 本端应做 |
| --- | --- | --- | --- | --- |
| 有寄存物且未开店 | `0x23`（含 items） | `sub_79B382` 开窗 | `FredrickHandler.cpp:78-107` mode 0x23 `ensure_ui()+load()` | ✅ 已对齐（开窗+刷列表） |
| 无寄存物 | 应走脚本 `sendOk("你没有任何物品或金币可以取回。")` → `NpcDialogueHandler` | `UINpcTalk` 对话 | `NpcInteractionHandlers.cpp:42-418` 已完整实现 msgtype=0 Say → UINpcTalk | ✅ 客户端已有对话能力；**服务端需按 §1.3 修正** |
| 自己店开着 | 脚本 `sendOk("你雇佣的商店已开设...")` | UINpcTalk | 同上 | ✅ 客户端已有能力 |
| 取回成功 | `FREDRICK_MESSAGE 0x1E` | `sub_79B382` a1==310 提示分支 | `FredrickMessageHandler.cpp:146/158-159`：`Retrieved!` + `clear_and_close()` | ⚠️ 提示文本为英文硬编码，未走 StringPool；非阻断 |

---

## 2. 问题 2：0x23 是否带"空态标志"？本端有/无取回商品两条路径

### 2.1 服务端发包（s9 权威）

`PacketCreator.java:5768-5788 getFredrick(Character chr)`：
```java
p.writeByte(0x23);
p.writeInt(NpcId.FREDRICK);      // 9030000
p.writeInt(32272);
p.skip(5);
p.writeLong(chr.getMerchantNetMeso());
p.writeByte(0);
items = ItemFactory.MERCHANT.loadItems(chr.getId(), false);
p.writeByte(items.size());        // ← 唯一"数量"字段
for (item : items) addItemInfo(p, item, true);
p.skip(3);
```
**`items.size()==0` 时仍发完整 0x23 包，count=0，没有空态标志位**。

### 2.2 083 客户端 OnPacket（IDA 权威）

`sub_79B382` 的 `a1==311 / v3==0`（mode 0x23）分支（`@0x79b653~0x79b6a0`）：
- 唯一前置检查：`if (dword_BE7910 != 0 && 取 v28[+47] == 0) throw AVCDisconnectException`（`@0x79b6de`）——这是窗口单例/句柄校验，**不是 item count 判断**；
- 直接 `sub_79B877()` 构造 + `sub_799D69()` 装载 → 开窗；
- `sub_799D69`（IDA `0x799D69`）：`this[40]=sub_406629(packet)`（读包字段）、`sub_799DA1`、`sub_79A632`（列表行数=`this[180]`，`<=5` 则 0）、`sub_79A651`——**不检查 count 决定是否开窗**。

> **结论：083 OnPacket 无"item count 判断→开窗 or 对话"逻辑**。空态分流完全依赖服务端脚本（§1.2）。

### 2.3 本端 FredrickHandler 应如何改（有/无取回商品两条路径）

**本端不需要改 `FredrickHandler.cpp` 来分空态**——只要服务端按 §1.3 修正，无寄存物时客户端根本收不到 0x23，而是收到 NPC 对话包走 `NpcDialogueHandler`。本端现状已完备：
- `FredrickHandler.cpp:85-100`：解析 count，count=0 时 items 空，`ensure_ui()->load()` 打开空列表窗口（与 083 一致，若服务端误发空包，本端表现为"空窗口"，与 083 相同，不算本端 bug）。
- `FredrickMessageHandler.cpp:139-163`：0x1E 成功提示 + 关窗，0x1F/0x20/0x21/0x22 错误提示。

**若要防御性增强（可选，非 083 行为，需 lead 决策）**：在 `FredrickHandler.cpp:97` 的 `ensure_ui()` 前加 `if (count == 0 && mesos == 0)` → 改为 `fr_sm(YELLOW, "你没有任何物品或金币可以取回。")` 且不开窗。**但这偏离 083 原生（原生空包也开窗），不建议默认启用**，除非产品明确要求本端兜底。

---

## 3. 问题 3：083 CStoreBankDlg 是否画角色立绘（CharLook）？

### 3.1 IDA 取证

| 检查点 | 地址 | 证据 | 结论 |
| --- | --- | --- | --- |
| vtable 全槽 | `0xb00180~0xb001e8` | `py_eval` dump：`0xb001b8=sub_9DE7FB`、`0xb001bc=sub_79A0FF`(OnCreate)、`0xb001c4=sub_9DEB57`、`0xb001c8=sub_9E00A6`、`0xb001cc=sub_79A5C8`、`0xb001d0=sub_79A601`、`0xb001d4=sub_79A599`、`0xb001dc=sub_79ABA0`、`0xb001e4=sub_79A090`(ExitReq) | 完整槽位已取 |
| OnCreate | `0x79A0FF` | 权威布局文档 §2 + 本次复核 `sb_probe_i_readable.txt:64-258`：只 3 次 COM Invoke（id2@154,15 / id1000@154,35 / id1001@1,3,210,88），SP2861/1253/2360 只写字符串资源名，**无 CreateCtrl 创建 CharLook/Npc 控件** | 无立绘控件 |
| 专属列表绘制 | `sub_79ABA0` → `sub_79AC4A`（`0x79ac04` 唯一调用者） | `sub_79AC4A` 反编译：绘制列表项图标/数量/文字（`sub_4277AD`/`sub_427138`/`sub_988345`），坐标 `v56=88` 起、`v56+=40`、`while(v56<288)`，**无任何 CharLook/Npc draw 调用** | 无立绘绘制 |
| 文本绘制 | `sub_79B034`（`0x79b034`） | 反编译：字符串格式化 + `sub_4277AD(...a3=295...)`；无 CharLook | 无立绘 |
| 通用绘制槽 | `sub_9DEB57`（`0xb001c4`）、`sub_9DE7FB`（`0xb001b8`） | `sub_9DEB57` size 5455，`analyze_function` 显示 15 个调用者（通用 UI 控件方法），callees 为 COM/VARIANT 操作；`sub_9DE7FB` 是通用 UI 基类方法 | 通用 UI 基础设施，非 StoreBank 专属立绘 |
| 全字符串搜索 | `find_regex(fredrick|storebank|bank)` | 0 命中；历史文档 §0：stripped 客户端，资源名不落盘 | 无法从字符串定位立绘 |

### 3.2 结论

**083 IDA 未取到 CStoreBankDlg 主动绘制 CharLook/Npc 立绘的任何调用**（OnCreate 无控件、专属绘制函数无 draw）。历史 IMG 比对（权威布局文档 §5）证明 `backgrnd` 232×318 逐像素含"米色顶栏 + 浅蓝列表 + 底部金币条"，但**未证明含角色立绘**。

本端 `UIStoreBank.cpp:116-121` 主动画 `npc.draw(position+(8,60))` + `look.draw(...(120,60))`，是照参考端截图实现的。

- **可确认**：083 源码级**没有**"CStoreBankDlg 画 CharLook"的证据。
- **不可确认**：截图中的角色是"背景贴图烘焙"还是"父窗口/引擎层绘制"——**未取到 + 已尝试**：IDA OnCreate 全 Invoke、vtable 全槽、sub_79AC4A/sub_79B034/sub_9DEB57/sub_9DE7FB 反编译、全字符串搜索；本 agent scope 无 orange-wz MCP（已尝试 `list_mcp_resources("orange_wz")` 报 unavailable），无法现场解析 IMG。
- **给 lead 的建议**：不要把"本端画了立绘"当成已对齐 083；也不要因为截图有立绘就删本端绘制。标注为"参考端视觉目标，083 静态取证未证实"，真机对比后再定。

---

## 4. 问题 4：金币显示位置——白框坐标与本端修正值

### 4.1 IDA 侧

- OnCreate（`sub_79A0FF` @`0x79A0FF`，权威布局文档 §2）**只有 3 次 COM Invoke**：id=2@(154,15)、id=1000@(154,35)、id=1001@(1,3,210,88)。SP idx 1827/1828/2861/1253/2360/1829 中，**2861**（`@0x79a20a`）和 **2360**（`@0x79a4da`）只经 `sub_41CF93`/`sub_41E527` 写字符串到控件（`this+176` / `this+196`），**没有 Invoke 坐标参数**，即 meso 文本控件位置不由 OnCreate 传入，绘制在通用列表控件 `sub_9DEB57`/`sub_9DE7FB` 内部。

### 4.2 IMG 像素取证（权威布局文档 §5 已导出 PNG）

`xy_docs/仓库商店UI-083IDA取证-2026-12-12/evidence/StoreBank_backgrnd_native.png`（232×318，orange-wz 从 live `UIWindow.img/StoreBank/backgrnd` 导出，sha256 `e6aba951...`）。本轮用 PIL 逐像素量取：

| 区域 | 坐标（客户端窗口本地） | 像素证据 |
| --- | --- | --- |
| **底部金币白框外沿** | x=42..197, y=294..311 | `y=294` 最长白段 (42,197)；`y=311` 同；`y=295/310` 边框 |
| **底部白框内白区** | **x=43..196, y=296..309** | y=296..309 连续白段 (43,196) |
| 金币图标 | 白框左侧 x<42（约 x=27..40, y≈298..310） | 图中黄色硬币图案 |
| "金币"标签 | 白框右侧 x>197（约 x=198..225, y≈300） | 图中右侧文字 |
| 顶部米色标题区 | y=5..83，文字痕迹 y≈56/74/77 | 逐行深色像素扫描：y=56 n=10、y=74 n=36、y=77 n=28 |

> **结论**：用户问的"金币显示位置是不是应该在白色矩形区域"——**是**。金币数字应画在**底部白框内 x=43..196, y=296..309**（推荐绘制起点 `(43,296)`，字体 A11M/A12M 高约 12px 正好落框内）。顶部 (20,48) 是"Mesos: 0"标题区，不是金币数字应处位置。

### 4.3 本端 mesolabel.draw 精确修正值

`IO/UITypes/UIStoreBank.cpp:124` 当前：
```cpp
mesolabel.draw(position + Point<int16_t>(20, 48));
```
应改为：
```cpp
mesolabel.draw(position + Point<int16_t>(43, 296));
```
- `(43,296)` = 底部白框内白区左上角，数字从此处起画，落在 x=43..196 / y=296..309 安全区内；
- 颜色 `Color::Name::WHITE` 在白底上不可见 → **必须同时改为深色**（如 `Color::Name::BLACK` 或深色灰）+ 考虑字体大小（A11M）；来源：`UIStoreBank.cpp:124` 当前白字；权威布局文档 §5 说"数字是动态文本"但颜色由本端定，截图白框内数字为深色。
- ⚠️ **真机未验**：以上坐标来自 IMG 像素量取，非 IDA 直接给出文本控件坐标（IDA 未取到，已尝试：dump OnCreate 全部 Invoke 无坐标、反编译 sub_9DEB57/9DE7FB 未细分到画字调用）。上线前须真机截图复核。

---

## 4. 问题 3 补充：本端立绘现状判定

`IO/UITypes/UIStoreBank.cpp:116-121` 主动绘制：
```cpp
if (has_npc) npc.draw(DrawArgument(position + Point<int16_t>(8, 60)));
look.draw(position+Point<int16_t>(120,60), false, STAND1, DEFAULT);
```
- **083 IDA 证据**：CStoreBankDlg 的 OnCreate（`0x79A0FF`，3 次 COM Invoke）未创建 CharLook/Npc draw 控件；专属绘制路径 `sub_79AC4A`（列表项）只画图标/数量/文字，`sub_79B034`（文本）只画字符串，`sub_799D69`（数据装载）无立绘调用。**IDA 未取到 CStoreBankDlg 主动画 CharLook/Npc 的调用**。
- 参考端截图（用户提供了截图，但按记忆纪律：**参考端截图只作目标基准，非本端验收证据**）显示有角色站在上方；可能是背景贴图烘焙或父容器绘制——**未取到 083 主动绘制证据**。
- **结论**：本端主动画立绘**不是 083 原生行为**，但视觉上对齐参考端截图。**不建议删除**（删除后本端视觉会缺角色）；标注为"参考端截图驱动的对齐增强，非 IDA 实证"。若要严格对齐 083，需真机对比截图后再定。

---

## 5. 问题 3 附加：列表行坐标新证据（本轮 IDA 突破）

`sub_79AC4A`（IDA `0x79AC4A`，被 CStoreBankDlg vtable 槽 `0xb001dc` = `sub_79ABA0` @`0x79ac04` 调用）逐行绘制列表项：
```c
v56 = 88;                      // @0x79ac75 初始 y
v53 = 28 * count;              // @0x79ac72 初始 x 步进
do {
    // 画背景条：vtable+128(a2, 7, v56, v52, ...)  @0x79acd1
    // 画图标：sub_4277AD(..., a3=295, ...)         @0x79b17d
    v53 += 28;                 // @0x79affa
    v56 += 40;                 // @0x79affe 每行高 40
} while (v56 < 288);           // @0x79b00c → y=88,128,168,208,248 共 5 行
```
**推翻权威布局文档 §3 的"2 行可见"猜测**，证明原生列表 **5 行、行高 40、y 起点 88**。本端 `UIStoreBank.cpp:130-133` 当前 `LIST_Y=3 / ROW_H=35 / VISIBLE=2` 与 083 原生不符（注意坐标基准不同：IDA 88 是对话框本地 y，本端 position+3 是窗口基准偏移；需按背景图重新校准）。**给 lead 的修正建议**：本端列表绘制应改为 5 行×40、y 从 88 起（相对窗口），图标 x 步进 28。**此项超出用户 4 问范围，作为 Owner 主动发现的同类缺口上报**（🔴 华为味：冰山下面还有冰山）。

---

## 6. 诚实缺口清单（未取到 + 已尝试）

| 未取到 | 已尝试方法 |
| --- | --- |
| 083 CStoreBankDlg 主动画 CharLook/Npc 的 draw 调用 | 反编译 OnCreate `0x79A0FF`（仅 3 Invoke）、vtable 全槽 dump（`0xB00180~0xB001E8`）、专属绘制 `sub_79AC4A`/`sub_79B034`/`sub_799D69`；全无立绘调用。若立绘存在于截图，来源未定位（疑背景烘焙）。 |
| meso 文本控件的 IDA 精确坐标 | dump OnCreate 全部 COM Invoke 参数（SP2861/2360 只写字符串无坐标）；反编译通用绘制 `sub_9DEB57`(size 5455)/`sub_9DE7FB` 未细分到画字调用；改用 IMG PNG 像素量取。 |
| 083 中"双击 NPC 决定是否开窗"的客户端逻辑 | `find immediate 9030100`=0 命中；`9030000` 唯一命中为字符串数据 `loc_89C96C+4`；包分发 `sub_531325` 直接按 opcode 转发，无 NPC id 分支。 |
| orange-wz MCP 二次核对 IMG 节点 | 当前子代理 scope 无 `mcp__orange_wz__*` 工具（`list_mcp_resources` 报 "server orange_wz unavailable in this agent's scope"）；沿用历史文档已导出 PNG + 像素量取。 |

---

## 7. 证据文件索引

- IDA 批量输出：`_xy_test_temp/fred_batch1_out.json` ~ `fred_batch13_out.json`（本轮新增）。
- 工具脚本：`_xy_test_temp/ida_probe_new.py`、`fred_list_tools.py`、`fred_schema.py`、`fred_png_probe.py`（只读脚本）。
- 关键 IDA 地址：`0x79B382`（Fredrick 包处理器）、`0x5316C0`（分发 switch）、`0x79B877`（CStoreBankDlg 构造）、`0x79A0FF`（OnCreate）、`0x799D69`（开窗数据装载）、`0x79AC4A`（列表项绘制，5行×40）、`0x79A090`（Exit 发包）、`0x79B21A`（GetAll 发包）。
- 服务端：`NPCTalkHandler.java:90-97`、`scripts-zh-CN/npc/9030000.js:40-53`、`NPCConversationManager.java:552-566`、`PacketCreator.java:5768-5788`、`FredrickProcessor.java:275-330`。
- 本端：`Net/Handlers/FredrickHandlers.cpp:71-164`、`IO/UITypes/UIStoreBank.cpp:109-154`、`Net/Handlers/NpcInteractionHandlers.cpp:42-418`。
- **真机未验**：以上均为静态取证；任何"已修复/已对齐"结论须以真机截图与 live 产物 SHA 复核后才成立。

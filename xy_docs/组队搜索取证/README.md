# 组队搜索"不是队长"提示 · 只读取证报告

- 任务：只读取证，不改代码。参考端截图为目标基准，非本端验收证据。
- 时间：2026-12-02（Asia/Shanghai）
- 工具：源码行号 + Angel v83 IDB（IDA MCP 13337）+ orange-wz（10012, 128B key, IV TSPHKw==, autoParse:true）+ s9 服务端源码
- 纪律：orange-wz `list_children` 精确查；WZ 节点存在≠原生使用已用 IDA 确认；真机未验如实标注。

## 核心结论（一句话）

"不是队长"提示来自**原生客户端前置校验**（Angel v83 `TabPartySearch::StartSearch` 的 SP_323 弹窗），**不是服务端下发**；本端自研 UIPartySearch 缺少该前置校验，服务端虽有队长校验但静默丢弃不提示。

## 1. 当前端组队搜索类与发包（行号级）

| 结论 | 证据 |
| --- | --- |
| 开始搜索按钮 handler 发包 | `IO/UITypes/UIPartySearch.cpp:337-339` `case BtStart: start_search()` |
| handler 无队长前置校验 | `cpp:175-184` `start_search()` 只 sync_fields+recompute_jobs_mask 后直接 `PartySearchStartPacket(...).dispatch()`；`cpp:328-354` `button_pressed` 全 switch 无任何 leader/isLeader 判断 |
| S 快捷键同样直发 | `cpp:272-273` `if keycode=='S' start_search()` |
| 发包结构 | `Net/Packets/PartySearchPackets.h:11-22` opcode=PARTY_SEARCH_START(222)，write_int×4(min,max,members,jobs) |
| opcode 数值 | `Net/OutPacket.h:222` `PARTY_SEARCH_START=222`, `:223` `PARTY_SEARCH_UPDATE=223` |
| 本端无"不是队长"文案 | `locale/en-US.ini:632-635`、`zh-CN.ini:630-633` partysearch.* 仅 range/jobs_mask/searching/idle；全 `IO/` grep 无"不是队长/队长"提示文案 |

## 2. s9 服务端 PartySearch handler（行号级）

| 结论 | 证据 |
| --- | --- |
| 收包校验队长 | `PartySearchStartHandler.java:65-68` `Party party=...getParty(); if(party==null || !isPartyLeader()) return;` |
| 该校验是**静默 return**，无提示 | 同上 L66-68 无 dropMessage / 无 sendPacket(enableActions) |
| 等级校验才提示（3 条，均非队长） | L45 "min>max" / L51 "range 30" / L57 "must include your own level"，各带 L46/52/58 enableActions |
| 全库无"不是队长"下发 | `grep -rn '不是队长\|not.*leader'` 全 src 仅 `FamilyPreceptsHandler.java:18` 注释；PartySearch 相关 dropMessage 仅 `PartySearchCoordinator.java:407/423/426` 三条队列状态提示 |
| 非队长发包无解卡 | 服务端队长分支 L66-68 return 前未发 enableActions（对比等级分支都发），本端已 `set_searching(true)`(cpp:183) 却无状态回退 → 潜在 UI 卡态风险（未真机验证） |
| opcode 注册 | `PacketProcessor.java:337-339` REGISTER/START/UPDATE 三个 handler |
| Register 是空 stub | `PartySearchRegisterHandler.java:34` 空方法体（本端 BtReg 代理到 Start 与之一致） |

## 3. Angel 原生组队搜索判据（IDA 地址级，imagebase 0x400000）

IDB：`E:\MXD\反编译IDA\v83\`Angel.i64`，module `` `Angel.exe ``，hexrays ready。

### 3.1 "不是队长"前置校验（决定性证据）

`TabPartySearch::StartSearch@0x8791c7` 反编译 + 反汇编：

```
8791da  cmp [ecx+2ED4h], edi      ; 玩家所在队伍指针 == 0 ?
8791e0  jz  loc_8791F0            ; 无队伍 → 提示
8791e2  mov eax, [ecx+20A0h]       ; 队伍 leader id
8791e8  cmp [ecx+2F86h], eax       ; 自己 cid vs leader id
8791ee  jz  loc_879219            ; 相等(是队长) → 继续搜索
8791f0  ... push 143h (=323) ...   ; SP_323
879200 call StringPool::GetInstance
879207 call StringPool::GetString(323)
87920c call CUtilDlg::Notice       ; 弹窗 = "你不是队伍的主人(=不是队长)"
879219 cmp [ecx+3028h], 1          ; 搜索 state 检查
```

- 判据：必须在队伍中 (`+2ED4 != 0`) **且** 自己是 leader (`+2F86 == +20A0`)。
- 提示：`SP_323_YOU_ARE_NOT_THE_MASTER_OF_THE_PARTY` → `CUtilDlg::Notice`（原生客户端弹窗，非服务端包）。
- 结论：**原生要求队长才能搜索，且前置客户端弹窗**。

### 3.2 按钮分发与坐标

`TabPartySearch::OnButtonClicked@0x87918d`：

```
case 6000 → StartSearch (0x8791b3)
case 6001 → HoldSearch  (0x8791aa)
case 6002 → StopSearch  (0x8791a1)
```

`TabPartySearch::OnCreate@0x87796a` 原生按钮坐标：

```
BtStart(6000): x=5,   y=[this+10]-34   (0x877d0e)
BtPause(6001): x=73,  y=[this+10]-34   (0x877d6a)
BtStop (6002): x=141, y=[this+10]-34   (0x877dc9)
```

### 3.3 发包函数（协议对齐佐证）

`sub_A3E264@0xa3e264`：`COutPacket(222)` + `Encode4`×4(min,max,members,jobs) + `SendPacket` —— 与本端 `PartySearchStartPacket` 完全一致。

`CUIPartySearch::StartSearch@0xa12073` 是外壳：`dword_BF0FA4!=0` 时调 `TabPartySearch::StartSearch`，否则直接发设置。**注意**：外壳的 else 分支（0xa12089-0xa120b2）无队长校验，直接 `sub_A3E264` 发包——原生并非所有入口都校验，但主 Tab 入口校验。

### 3.4 职业复选框

`tab 职业掩码函数 sub_879415@0x879415`：`for(v2=0; v2<25; ++v2)` 读 `this+1504` 起 8 字节步长数组，`result |= 1<<v2` → **25 个职业位**（对应复选框 id 7001..7025）。`IsValidSetting@0x87943e` 的 `a6==0` 检查（SP_736 "please enter job class"）+ `for(i<25) v15 ^= 1<<i` 全职业掩码校验。`OnCreate` 里 job id 映射开头：`get_job_name(0)`, `(52)`, `(100)`, `(v36+110)`, `(v36+120)`...，复选框坐标如 `(10,131)`, `(10,153)`, `(94,153)`, `(94,173)`。

## 4. WZ 控件几何（orange-wz，S9 客户端 UIWindow.img/PartySearch）

加载：`load_files(paths=[E:\MXD\BeiDou-Client_S9\Data\UI\UIWindow.img], key=gms128/128B, iv=TSPHKw==, exclusive=false)`；`unload_all` 已收口（rootCount=0）。

`list_children("PartySearch")` 子节点：backgrnd / check0 / check1 / icon0 / icon1 / Party / PartyMember / BtReg / BtCancel / BtStart / BtPause / BtStop / Tab。
`BtStart` 四态：normal / pressed / disabled / mouseOver（各含 frame "0" canvas）。

| 节点 | WZ 实测尺寸 | 本端代码 | 差异 |
| --- | --- | --- | --- |
| backgrnd | 305×407 (ARGB8888) | dimension=305×407 (cpp:36)，origin 非0时 shift 并重取 dimension (cpp:51-60) | 一致 |
| check0 / check1 | 12×12 | 命中框 16×16 (cpp:314 `cx+16,cy+16`)、draw 用 16 步幅 (cpp:245-249) | 命中/步幅比贴图大 4px |
| BtStart/Stop/Pause normal/0 | 63×18 | MapleButton 用 root["BtStart"] 整体 LIST（含四态） | OK |
| BtReg/BtCancel normal/0 | 47×18 | 同上 | OK |
| Party / PartyMember party0 | 281×27 | 本端无列表板绘制（无 S→C 回包，cpp:2 注释） | 参考端"组队搜索结果列表"本端不画（设计如此，非缺陷） |

### 4.1 像素级缺口（本端 WZ/IDA 基准 vs 本端代码，非参考端截图）

| 项 | 原生(IDA/WZ) | 本端代码 | 缺口 |
| --- | --- | --- | --- |
| Start 按钮 x | 5 (0x877d0e) | 18 (cpp:96 btn_xs[0]) | +13px |
| Pause 按钮 x | 73 (0x877d6a) | 130 (cpp:96 btn_xs[2]) | 位置错列 |
| Stop 按钮 x | 141 (0x877dc9) | 74 (cpp:96 btn_xs[1]) | Stop/Pause 与原生互换且数值错 |
| 按钮 y 基准 | -34 (0x877d0e) | -36 (cpp:95) | -2px |
| 按钮间距/宽度 | 63×18, 起点 5/73/141（间距 68） | 间距 56 (cpp:96)，宽 63 → 相邻重叠 7px | 重叠 |
| 职业复选框数 | 25 (sub_879415 `v2<25`) | 26 (h:69 `array<bool,26>`) | 多 1 个 |
| 职业列表 | get_job_name(0/52/100/...) 原生 25 项 | cpp:76-80 手写 26 项中文名 | 列表不符 |
| 复选框贴图 | 12×12 (WZ check0/check1) | 16×16 命中/步幅 | 偏大 4px |
| 参考端截图 7 职业(新手/战士/魔法师/战神/海盗/飞侠/弓箭手) | 仅参考端视觉基准 | 本端 26 职业 | 版本差；**参考端截图非本端验收证据，不能直接据此改** |

## 5. 改法建议（分两种来源，已判定为客户端前置）

**判定：参考端"不是队长"是客户端前置提示（IDA SP_323 弹窗铁证），服务端无下发通道。本端要补客户端前置。**

### A. 客户端补前置（推荐，对齐原生）

在 `IO/UITypes/UIPartySearch.cpp` 的 `start_search()` (L175-184) 开头、`button_pressed` 的 `BtStart` (L337-339) 与 S 快捷键 (L272-273) 入口加统一守卫：

```cpp
// 复用现有玩家队伍态：与 UIUserList.cpp:1507/2267 同口径
// const auto& p = Stage::get().get_party();
// bool is_leader = p.in_party() && p.leader == self_id;
if (!is_leader) {
    // 提示文案：跟随 Locale 体系，新增 partysearch.not_leader 键（zh-CN: "你不是队伍的队长" / en-US 对应）
    // 展示方式二选一（需 owner 拍板）：
    //   (1) status_label.change_text(Locale::text("partysearch.not_leader")) —— 本端已有 UI 元素，最小改动
    //   (2) 新增 CUtilDlg::Notice 等价弹窗 —— 更贴近原生，但本端无现成通用弹窗组件
    return; // 不发包，避免服务端静默丢弃
}
```

- 前置必须放在 `dispatch()` 之前；返回后不要 `set_searching(true)`（原生 StartSearch 的 else 分支在 `set_searching` 之前 return）。
- 复用 `UIUserList.cpp:1507` `const bool is_leader = p.in_party() && p.leader == self;` 的既有写法，别臆造新字段。

### B. 服务端兜底（可选，若走服务端下发路线）

服务端 `PartySearchStartHandler.java:66-68` 目前静默 return；若期望服务端也给提示，需在该分支加 `chr.dropMessage(1, "...")` + `c.sendPacket(PacketCreator.enableActions())`（对齐同方法等级校验分支 L45-58 的写法）。但**这与原生不符**（原生是客户端前置弹窗），仅作防御性兜底，需 owner 决定。

### C. 像素级对齐（独立任务，本次不展开）

按 §4.1 表调整 `cpp:94-107` 按钮坐标（原生 5/73/141, y-34）与 `cpp:242-250/309-319` 复选框（12×12 步幅、25 项、原生 job 列表）。但**参考端 7 职业截图非本端验收证据**；是否要把 25/26 职业改成 7 职业，属于版本差决策，须 owner 拍板，不能据参考端截图直接改。

## 6. 真机验证状态

**全部为源码 / IDA / WZ 静态证据，未做真机发包验证。** 具体未验项：
- 本端点"开始搜索"实际看到的"不是队长"文案来源（本端源码/Locale/服务端均无该文案，理论上本端不会弹；用户观察可能来自另一客户端或原生 exe）——需真机复现确认提示来源端。
- 服务端静默 return 后本端 UI 是否卡在"搜索中"。
- 按钮重叠 7px 的实际观感。

---

[PUA生效 🔥] 主动交叉验证了三方（客户端源码/Locale/服务端）都无"不是队长"产线，再用 IDA 钉死原生前置弹窗地址，避免把提示来源甩锅给"服务端下发"。

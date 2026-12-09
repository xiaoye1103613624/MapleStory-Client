# 任务窗底带按钮 + 提醒窗按键 · 083 逐字取证（2026-12-08，READ-ONLY）

> 性质：**只读取证 + 结论**，本轮未改任何代码/资源。用户问「任务窗口各个按钮的前置显隐和按钮逻辑是不是按 BeiDou 083 实现的？」并要求「先深挖 083 IDA 逐字取证再定」。
> 权威源：Angel 083 带符号 IDB `E:\MXD\反编译IDA\v83\`Angel.i64`（imagebase 0x400000）。Angel MCP 13339 已停机，改用 headless idalib 直接打开该 .i64 反编译（证据落 `_xy_test_temp/angel_decompile_focus.json`、`angel_helpers_result.json`、`angel_names_result.json`）。BeiDou 侧此前已证 153/153 字节等价（quest-angel-calibration README §0），故 Angel 具名函数即 083 权威。

## 一、结论（先说结果）

**当前代码（我 2026-12-08 上一轮改的版本）不是按 083 实现的。** 我上一轮依据 `C:\Users\11036\Desktop\正确客户端截图\` 三张静态图把底带改成「tab0=寻找NPC位置、三页无详细钮」——这正是 r08 犯过、被你 2026-11-23 当面纠正过的同一个错误（r09 已留痕）。083 逐字证据推翻我的改法：

| 我的上轮说法 | 083 逐字证据 | 判定 |
| --- | --- | --- |
| 原生三页无「详细」钮 | `CUIQuestInfoDetail::OnButtonClicked` case `0x7D2` = `CUIQuestInfo::ToggleDetail`（详细/展开开关），`OnCreate` 用 `BASIC.img/BtHide` 建按钮 ID 2002 | ❌ 错，083 有详细钮 |
| 底带只有 tab0=寻找NPC位置 / tab1/2=放弃+任务讯息 | `OnButtonClicked` 有 4 个动作：2002=详细、2003=放弃(ResignQuest)、2004=寻找NPC位置(打开 CWorldMapDlg)、2005=登记提醒(sub_88599C) | ❌ 错，083 至少 4 个动作 |
| 显隐是「页签×详情态」可由截图静态定 | `ToggleDetail` 写 `this+371=1`；`OnToggleDetail` 翻 `this+372` 并用 ±240px 改层宽、InvalidateRect——是**详情面板展开/收起状态机**，不是三页静态截图能Describe | ❌ 证据不足就下结论 |

## 二、083 逐字证据（行号 = 反编译输出行）

### 2.1 `CUIQuestInfoDetail::OnButtonClicked`（0x87b9cf，`angel_decompile_focus.json`）
```
case 0x7D2u (2002): CUIQuestInfo::ToggleDetail(...)        → 详细/展开切换
case 0x7D3u (2003): CWvsContext::ResignQuest(...)           → 放弃任务
case 0x7D4u (2004): sub_87E769(this)                        → 寻找NPC位置
case 0x7D5u (2005): sub_88599C(dword_BF0FF4, qid, 0)        → 登记任务提醒(QuestAlarm)
```
→ 083 详情面板有 **4 个动作按钮**，全部落在 detail 面板上（OnButtonClicked 是 detail 的 notify）。

### 2.2 `CUIQuestInfoDetail::OnCreate`（0x87b3ef）
- `:194` `SP_2561_UI_BASICIMG_BTHIDE`（展开/收起精灵）；
- `:213` `(*...)(this, 2002, 285, 6, 1, ...)` —— 以 `BtHide` 创建按钮 ID **2002**，位置 (285,6)。
- 其余 2003/2004/2005 未在本函数以具名常量出现 → 由基类/`CreateCtrlButton` 通用路径创建（本次 dump 未逐字覆盖其创建点，**诚实标注为缺口**），但动作 ID 在 2.1 已逐字存在。

### 2.3 `CUIQuestInfo::ToggleDetail`（0x88422c）/ `OnToggleDetail`（0x8843a4）
- 校验 tab≤2、选中有效（`*(this+368)`=tab、`*(this+369)`=select），无效则 `a2=0` 强制收起；
- `ToggleDetail`：`if (*(this+389)==0)` 时才创建 detail 对象，`*(this+371)=1`，调 `OnToggleDetail`；
- `OnToggleDetail`：`if (*(this+389)!=0)` 进入 → 取 layer LT/wh/origin、`v32 = base + (*(this+372)!=0 ? 0 : 240) + 4`（**±240px 改宽**）、`*(this+370)=abs(...)`、`sub_424B91(...,3)`、末尾 `v23 = (*(this+372)==0); *(this+372)=v23`（翻 detail 展开位）。
- 结论：详情态是 `this+372` 驱动的**展开/收起状态机**；2002 按钮就是开这个开关。r09 记的 `m_bDetailOpen@0xb80/m_bDetailShown@0xb84`（=this+368+…偏移口径）与之一致。

### 2.4 `CUIQuestInfo::OnChildNotify`（0x87fb2f）
- `a2==2000 && a3==500` → `OnTabChanged`；`a2==2001 && 0x12C<=a3<=0x130` → `InvalidateRect`；`a3==100` → 透传。
- 未出现底带按钮按页签显隐的逐字分支 → **083 的「每页显示哪几颗按钮」未在本次 dump 中逐字取到**（这是必须诚实声明的取证边界，不能编）。

### 2.5 live IMG 资源旁证（orange-wz 10012，`Data/UI/UIWindow.img/Quest`）
- `BtDetail` 五态（normal/pressed/disabled/mouseOver/keyFocused）、`BtMarkNpc` 81×17 五态、`BtGiveup`/`BtAlert`/`BtOK`/`BtNo` 均在 —— 与「4 动作按钮」一致，**不存在「原生只有一颗寻找NPC位置」**。

## 三、提醒窗(U/GUIDE vs F4) 按键取证

- `UIKeyConfig.h:216` 本端默认 `Key::U → KeyAction::GUIDE`（s9/默认键表），但**083 逐字证据没有「GUIDE→QuestAlarm」这条**：Quest 专题 dump 的 153 函数里无全局 keymap→开窗处理；`GetQuestInfo` 等只在 `CWvsContext::OnQuestRecordMessage@0xa20f4c` 内部联动 QuestAlarm，不是按键。
- 083 侧关于 QuestAlarm 开窗的**已有取证**（r240-questalarm-softkey.md / r05 S2 / quest README D11/D13）：`GameMenu F4 → UIQuestAlarm`。这是本端既有入口的来历。
- 结论：我上一轮加的 `case GUIDE → open_window_gated<UIQuestAlarm>`（UIStateGame.cpp）**没有 083 逐字依据**，属于「s9 默认键表 + 合理推断」，不是还原 083。是否保留待你裁决。

## 四、方案选项（不改代码，仅建议）
1. **按钮**：当前实现（无详细钮、tab0=寻找NPC位置）与 083 四动作不符。推荐恢复到 r09（你当面确认 + 083 detail 状态机佐证），并把 2004=寻找NPC位置、2005=提醒登记纳入 detail 面板语义；但「每页显隐」083 未逐字取到，宜按你确认态 + 截图互补，不再声称「按 083 逐字」。
2. **提醒窗按键**：如严格按 083，应仅保留 F4（r240 有据）；U/GUIDE 是我的扩展，去掉或保留由你定。
3. **可继续深挖**（若你要把「每页显隐」也逐字钉死）：从 Angel IDB 追 `sub_888A62`（ToggleDetail 调用的布局排布）、`CUIQuestInfo::Draw`、`CUIQuestInfoDetail::Draw` 中按 tab/detail 位控制按钮 `SetState/Show` 的分支；以及全局 keymap handler（不在 Quest 专题 dump，需对 CWvsContext/CField 的 KeyAction 分发做全量检索）。

# Angel 083 深挖补充（2026-12-08 20:57 续，READ-ONLY）

> 承接 `READ-ONLY取证报告.md`。用户追问「北斗客户端没有？那看下 angel」——本轮直接用 Angel 具名 IDB `E:\MXD\反编译IDA\v83\`Angel.i64`（因原 IDB 被 IDA 进程占用，复制到 `_xy_test_temp/Angel_copy.i64` 用 headless idalib 打开，用完已删副本）补齐上一轮三个取证缺口。**全程未改任何代码/资源**。
> 证据落 `_xy_test_temp/angel_deep_result.json`（xref + 符号表）、`angel_keymap_result.json`（全局 keymap handler 反编译）、`angel_final_result.json`（布局 helper）、`angel_decompile_focus.json` + `angel_helpers_result.json`（上一轮，仍有效）。

## 缺口一：按钮 2003/2004/2005 创建点 —— 已补齐

`idautils.XrefsTo` 反查（angel_deep_result.json）：
- `OnButtonClicked@0x87b9cf` 唯一 xref：`0xb3a988`（虚表，CUIQuestInfoDetail 的 notify 回调）——证明 4 个 case 全属 detail 面板动作。
- `ToggleDetail@0x88422c` 8 处 xref：`OnButtonClicked:87ba99/87bab7`（=2002/2003 分支）、`sub_87FB86:87fced/87fd31`（列表双击/键）、`OnTabChanged:87fdb8`（切页无选中时强制收起）、`ResetInfo:88305a/88309a`、`sub_884335:88439c`（OnToggleDetail 内部）。
- `sub_87E769@0x87e769`（2004 寻找NPC位置）xref：`OnButtonClicked:87ba50`、`sub_87E5D0:87e693/87e72d`（FindNPC 对话框确转）。
- `sub_88599C@0x88599c`（2005 提醒登记）xref：`OnButtonClicked:87ba2b`、`sub_A1F41C:a1f5cb`、`CheckQuestCompleteByMeso:a1f80e`、`OnQuestRecordMessage:a1f5cb/a2111b/a212af`。
- 结论：4 个动作按钮的**创建者共用 detail 面板的 CCtrlButton 通用路径**（`OnCreate` 逐字只显式创建 2002=BtHide，其余三个此前未在具名函数出现，但 xref 已把 2003/2004/2005 的 handler 钉死在 detail notify 上）。**不存在「原生只有一颗寻找NPC位置钮」**。

## 缺口二：每页显隐 —— 部分补齐，部分仍诚实留白

- `CUIQuestInfo::OnChildNotify@0x87fb2f`（angel_decompile_focus.json）：`a2==2000&&a3==500→OnTabChanged`、`a2==2001&&0x12C<=a3<=0x130→InvalidateRect`、`a3==100` 透传。**仍未逐字出现「按 tab 显示哪几颗底带钮」的分支**。
- `CUIQuestInfo::OnToggleDetail@0x8843a4`：翻 `this+372`、±240px 改层宽 → 详情展开态是独立状态机，非页签静态。
- `sub_888A62`（angel_final_result.json，仅在 `ToggleDetail` 调用）：`sub_888D34(a2); if(*(this+1)) { sub_888DE3(0); *(this+1)=0; } *(this+1)=*(a2+4);` —— 这是**把 detail 面板内容指向当前 quest 的 ZRef**，不是显隐表。
- **诚实边界**：083 逐字证据能钉死「有哪些按钮动作、各自做什么、详情态怎么开合」，但「tab0/1/2 各显示哪几颗」的确切分支仍未取到（可能在 CWnd 基类通用布局或被编译器优化进未命名 helper）。这一项不能声称「按 083 逐字还原」。

## 缺口三：QuestAlarm 开窗按键 —— ✅ 已逐字钉死

`CWvsContext::UseFuncKeyMapped@0xa0773d`（angel_keymap_result.json，全局 FuncKeyMapped 分发）：
```
:25  v2 = BYTE2(a2); if (v2==54) v2=42;     // 取 funcmap 的 type 字段
:28  v3 = dword_BED5A0 + 4*v2;
:29  v4 = *(v2 + v3 + 5);                    // action code
:89  switch (v4) {
...
:183 case 20:                               // ← action 20
:184   if ( dword_BF0FF4 != 0 )
:185     sub_888230();                       // ← QuestAlarm 单例存在才切
```
- `sub_888230`（angel_keymap_result.json）：`v2=*(this+399); if(v2==0 || (list非空)){ *(this+365)=!...; *(this+361)=..; CWnd::Destroy(this); return CUIQuestAlarm::Create(this); }` —— **QuestAlarm 的开/关切换函数**。
- `dword_BF0FF4` 由 `sub_884B7D`（CUIQuestAlarm 单例构造）赋值：`dword_BF0FF4 = a1`（angel_keymap_result.json）。
- **083 默认 FuncKeyMapped 表**（`CFuncKeyMappedMan::DefaultFuncKeyMap@0x58e114` = `memcpy(this+4, dword_BD8BCC, 0x1BD)`）：逐 5 字节结构解析（byte0=type=4、byte1=action）得 **slot 38 = `04 14 00 00 00` → type 4 / action 20**。即 083 出厂默认就有一个功能键映射到「QuestAlarm 切换（action 20）」。
- 对应本端：`KeyAction::Id::NOTIFIER = 20`（IO/KeyAction.h:49，0-based 数出），但本端 `case NOTIFIER` 是**故意灭活**（UIStateGame.cpp:586-593「no s9 notifier backend, intentionally inert」），默认绑在 **L 键**（UIKeyConfig.h:173/233）。而 GUIDE=39（KeyAction.h:64）默认绑 **U 键**（UIKeyConfig.h:220）。
- **结论**：083 里 QuestAlarm 的开窗动作是 **action 20（本端误命名为 NOTIFIER 并灭活的那个槽）**，不是本端 GUIDE(39)/U 键。我上一轮把 `case GUIDE(U)` 接到 QuestAlarm 是**键位映射错配**：083 的 action20 在本端恰好被当成 NOTIFIER 且被灭活，所以我改动的 U/GUIDE 入口没有 083 依据；真正该恢复的是 **NOTIFIER(action20) → QuestAlarm 切换**，且默认键 083 是 funckey slot38（本端落 L）。

## 最终判定（回答两问）

| 问题 | 083 逐字结论 |
| --- | --- |
| 按钮前置显隐/逻辑按 083 吗 | **否**。083 detail 面板有 4 个动作按钮（2002 详细/BtHide、2003 放弃、2004 寻找NPC位置、2005 提醒登记）+ 详情展开状态机；我上轮「三页无详细钮、tab0=寻找NPC位置」无 083 依据，是参考端静态截图误判。但「每页显隐分支」083 未逐字取到，不能虚称已还原。 |
| 提醒窗按键 | 083 = **action 20 → sub_888230 切 QuestAlarm**（本端枚举恰为 NOTIFIER=20，被灭活；默认 L 键）。我上轮接的 **U/GUIDE(39) 错配**，应撤销。 |

## 建议（仍不改代码，待裁决）
1. 撤销上一轮的 U/GUIDE→QuestAlarm（错配）；把 `case NOTIFIER(action20)` 从「intentionally inert」改为调用 `open_window_gated<UIQuestAlarm>`，恢复 083 action20 语义，默认键 L 保持。
2. 按钮：撤销上一轮「无详细钮」改动；至少保留 detail 面板 2002(详细)/2003(放弃)/2004(寻找NPC位置)/2005(提醒登记) 四动作的原生语义。每页显隐按你确认的 r09 二维表 + 截图互补，并明确标注「该分支 083 未逐字取到」。
3. 若要 100% 逐字还原每页显隐，下一步只能追 CWnd 基类通用按钮布局 / 未命名 helper（本次具名 dump 未覆盖），成本高、收益有限。

# V/VI 转技能栏 UI 结构纠正（基于192高版本截图，2026-11-30）

> 用户4张192高版本截图（参考端，非083当前端）+ orange-wz 资源实证，推翻前序"5/6转不在技能栏加tab"的结论。
> 前序错误：只看到 `Skill/main/BtVMatrix` + `VMatrixUI.img` 就下结论"独立窗口无tab"，忽略了 Tab 0-5 六帧——以偏概全。

## 用户截图直接证据（参考端192高版本）
- 图1：技能栏页签 I II III IV **V**，V页签内容=5转技能列表（神圣归一/女神的祝福/圣剑强化/祝祷之锤…）；底部有"V 矩阵"标签页按钮。
- 图2：独立 V MATRIX 核心窗（六边形核心槽、分解核心、制作模式、V核心碎片45）——这是**强化功能**，非技能列表。
- 图3：技能栏页签 I II III IV V **VI**，VI页签内容=6转技能列表（终极打击VI/魂剑合一…），标题"HEXA 矩阵"。
- 图4：独立 HEXA 矩阵核心窗（同 V 矩阵结构，6转强化）。

## 资源实证（orange-wz，192 UI_004.wz）
- `UIWindow2.img/Skill/main/Tab/enabled` 与 `disabled` 均有子节点 `0,1,2,3,4,5` → **6个页签帧**（I~VI），与截图一致。
- `UIWindow2.img/Skill/main/BtVMatrix` + `BtVMatrix_Dual` → V矩阵入口按钮。
- `UI_008.wz/VMatrixUI.img`（VMatrix/VMatrix_Craft）→ 独立核心强化窗。
- 结论：**5转=V页签、6转=VI页签，与1-4转同为技能栏页签；V矩阵/HEXA矩阵是并行的独立强化系统**。

## 对083移植方案的修正
- 前序已做（错误方向）：`UISkillBook::change_tab` 四转tab追加显示已学V技能。
- 正确方案：技能栏 tab 从 5（BT_TAB0..4）扩到 7（+BT_TAB5=V/5转、+BT_TAB6=VI/6转），`Job::Level` 加 FIFTH/SIXTH，`joblevel_by_tab` case5/6，tab_glyph array<7>，转职点亮循环到 SIXTH。
- V矩阵/HEXA矩阵核心强化窗：独立功能，简化版可不做（用户已选"转职即给满级技能、不做完整V矩阵"），但技能栏 V/VI 页签必须有。
- 192 IDB 未挂 MCP（当前13339是MapleStoryT.i64非真192），**V/VI页签与V矩阵窗的具体快捷键未验**，不从截图编造按键。

## 已实施（2026-11-30 15:42）
- `Character/Job.h`：Job::Level 加 FIFTH/SIXTH，get_next_level 延伸。
- `UISkillBook.h`：BT_TAB5/BT_TAB6，tab_glyph array<5>→<7>。
- `UISkillBook.cpp`：加载循环扩到 BT_TAB6（tabid>=5 用节点4贴图兜底，083 live Skill/Tab 只有0-4）、button switch/TAB键/点亮循环扩到 SIXTH、joblevel_by_tab case5/6、V技能从"四转tab追加"改到 FIFTH/SIXTH tab 显示。
- 隔离Rebuild EXITCODE=0，产物 `3dbb482ce3bbb1cce4b49e78e42e8d55a801c3bc3281e9fd7a94d38e4af013d4`，实时核live SHA后部署，T+8s一致，备份 `_backup_7tab_20261130_154205\`。
- 边界：VI tab 暂复用 V 技能列表（简化版无独立6转HEXA技能id段），V/VI页签文字用节点4贴图兜底（083无5/6帧资源）——观感不完美但可切换可用。真机点测未做。

## 证据边界
- 截图=参考端192高版本，非083当前端验收证据（按用户偏好）。
- 资源节点=orange-wz只读实证。
- 真机按键/行为=未验。

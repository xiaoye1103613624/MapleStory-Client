# 套装缩进 / 装备对比 / 神秘面板 / 装备栏 tab 调查与修复（2026-11-25）

分支 `feature/dev_0.0.1`。**已修复并构建，未部署 live，未真机验收。**

## 1. 套装属性缩进 bug —— 已修

- 根因：服务端下发文案（0x176 `SET_ITEM_SKILL_BONUS`）的属性追加行走 `SetTooltip.cpp:510-531`，`Line` 未设 `indent`，默认 0（`:h41`），而本地 tier 属性行设了 `ATTR_INDENT=11`（`:498`）。绘制统一 `line_x = ICON_TEXT_X + line.indent`（`:590`），故红框内 `STR/HP/攻击力` 与「8件套效果」标题左缘齐平。
- 像素实测（511×695 预览）：5/6/7件套标题左缘 x≈316、属性 x≈328（缩进 12px ✓）；8件套属性 x≈317（缩进 ≈1px ✗）。
- 修复：`IO/Components/SetTooltip.cpp:527` 段加 `line.indent = header ? 0 : ATTR_INDENT;`。标题不缩进，属性后退一个汉字，与本地 tier 同口径。

## 2. 装备对比「左右都有」—— 已改为只在悬停窗加差值

- 原行为：`ui.equip_compare`（`Configuration.h:567` 默认 true）同时驱动 ① 主窗差值 `statdeltas`（`:1444-1470` / draw `:2014-2028`）与 ② 右侧整块「已装备对比窗」（`set_equip` 内 `:668-1103` / `draw_preview:2182`）。
- 修复（`IO/Components/EquipTooltip.cpp`）：
  - 新增 `constexpr bool BUILD_COMPARE_WINDOW = false`（:278 段）；
  - 右窗构建块 `:676` 加 `BUILD_COMPARE_WINDOW &&` 前置 → `invpos_preview` 恒 0，`draw_preview` 早退 no-op；
  - 主窗差值块 `:1407` 由 `show_compare && invpos_preview == 1` 改为 `show_compare`，差值计算不再依赖右窗；
  - 布局 `:1810` 不再为右窗扩宽；`draw():1830` 调用保留为安全 no-op。
- 结果：只在鼠标悬浮的装备属性行右侧叠加绿色 `(+N)` / 红色 `(-N)`（+192 Summary 箭头），不再出现左右两窗。开关语义不变：`ui.equip_compare=false` 时差值也不画。

## 3. 构建 / 产物（可复核）

- 脚本 `tools/_build_setindent_compare_20261125.bat`（隔离 OutDir/IntDir，`/m:1`，避免与并发会话争 PDB）。
- `MSBUILD_EXIT=0`/`error C=0`；`SetTooltip.obj`(22:51:44) 与 `EquipTooltip.obj`(22:51:17) 均新于各自 cpp。
- 产物 `build-setindent-compare-out/MapleStory.exe`，5,929,984 B，SHA256 `83ea11cfa651ce1f3cb6fdf849eb84ae4ca49a23cb475944085357a9f0ab4c5e`。
- **未部署 live**。构建时 live SHA=`d4904da3…`（登录器可能回滚，任何"已上线"声明须重新实测）。**未做真机截图验收**。

## 4. 神秘面板 / 神秘装备同步（调查，静态证据，未改代码）

用户图2（「神秘之力 V12200 力量 +1220」「未来机器人(女)」）在客户端源码零命中，**推测为参考端截图**，按规矩未当本端验收证据。

- UI 归属：`UIForce`（`IO/UITypes/UIForce.cpp:41-192`）+ `UIForceState`（`Net/Handlers/ForceHandlers.cpp:15-35`）+ 六格侧栏 `UIMysticBadge`（`cpp:22-103`, `h:53-70`）。
- 缺失组件（源码 vs orange-wz live 资源对照）：标题栏数值字带 `ArcEquip/textUp|textDown`（资源有、代码只画两条 Text）、槽位框/锁 `box|disablebox|base|base2`、解锁进度 `guage|addLine`、升级按钮原生四态+`ani`（现兜底 `Basic.img/BtOK`）。锁/「200级可解锁」是 `UIMysticBadge.h:13-14` 明确决定不画。
- 资源有：live `Character/ArcaneForce/01712000-06.img`、`AuthenticForce/01713000-02.img`、`UI/UIArcaneForce.img`（ArcEquip 17 节点）齐；但 `info` 无 `islot`（原生数据缺口，靠号段兜底）。
- 代码有：客户端 `EquipData.cpp:192-193`（1712/1713→MYSTIC）；服务端 s9 `ItemInformationProvider.java:628-632`（→"Mb"）、`EquipSlot.java:66`（Mb -70..-75）、`ForceHandler.java:77-84`（4×int 与客户端对齐）。
- 未闭环：`ArcaneForceService.java:20-25` DB load/save 仍 TODO、地图门槛未接；实际运行服务端仓库未确认；真机发包未做。

## 5. 192 装备栏 tab（待用户拍板，未实现）

- 现状：`UIEquipInventory.h:116-127` 无职业/机器人 tab，`cpp:232-236` 只有 3 个宠物页签，主面板走 classic `UIWindow.img/Equip`；机器人/神秘/图腾是独立横排侧栏（`cpp:614-709`）。
- 资源实测：live `UIWindow4.img/Equip/Tab/enabled|disabled` 各 8 帧（42×19），`tabbar` 218×4，`Equip/Equip|Cash|Pet|Dragon|Mechanic|Zero_Cash|Angel_Cash|Haku|Android|totem` 各版式根齐全。
- 方案 A（保守，推荐）：保留横排侧栏。理由：native 8 tab 需 8 套 iconpositions，与当前已验收的 classic 175×304 版式不同源，强切推翻既有坐标体系。
- 方案 B（完整 tab）：8 帧状态机 + 多套坐标 + 5+ 子窗，须先 REA/IDA 校准原生 tab 逻辑（skill 门禁 18），数人日级。
- **需用户选 A/B 再决定是否进入 Plan 与实现。**

## 来源路径
`IO/Components/SetTooltip.cpp`、`IO/Components/EquipTooltip.cpp/.h`、`IO/UITypes/UIForce.cpp`、`IO/UITypes/UIMysticBadge.cpp/.h`、`IO/UITypes/UIEquipInventory.cpp/.h`、`Configuration.h/.cpp`、`tools/_build_setindent_compare_20261125.bat`。

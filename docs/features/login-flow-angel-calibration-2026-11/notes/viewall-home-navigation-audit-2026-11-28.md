# 登录链路「回到首页」/「查看所有角色」导航审计（2026-11-28 只读）

> 证据口径：源码/配置静态证据，逐条行号；**本轮未做真机点测**。
> 当前配置 `ui.login_skin=083` / `ui.create_char=classic`（可达路径以此为准）。

## 1. 「回到首页」逐页逻辑
| 页面 | 位置 | 行为 | 目标页 | 复位 |
|---|---|---|---|---|
| 世界页 | UIWorldSelect.cpp:1529-1541 BtStart | reconnect + set_step(0) + remove(WORLDSELECT/LOGINWAIT/LOGINNOTICE) + emplace UILogin | 登录页 | 实例重建天然复位 |
| 选角页 | UICharSelect.cpp:1434-1446 BtHome | 同上 reconnect+step0+remove(CHARSELECT/...)+emplace UILogin | 登录页 | 同上 |
| 职业选择页 | UIRaceSelect.cpp:875-879 → show_worldselect() :1061-1077 | set_step(1)+remove_selected()+remove(RACESELECT/CHARSELECT)+activate_after_transition(WORLDSELECT) | 世界列表页 | remove_selected 复位展开/卷轴态 |
| 创角页 | UICommonCreation.cpp:1468-1490 BtStart | reset_creation_scene()+remove(CLASSCREATION/RACESELECT/CHARSELECT)+remove_selected()+makeactive(WORLDSELECT) | 世界列表页 | **问题 C1：全场唯一不调 set_step() 的回首页路径** |

- 语义分两类：世界/选角页回首页 = 断会话回登录页；职业/创角页回首页 = 退回世界列表页（不断会话）。这是原生分工，非 bug。
- **C1（代码确认）**：创角页 step=3/4（LoginBackground.cpp:96-104 step4 相机额外偏移），BtStart 只 makeactive 世界页不 `set_step(1)`，背景可能停在创角场景 → 「世界页窗口 + 创角背景」错配。需真机确认补间终态。

## 2. 「查看所有角色」逐页逻辑
- 发包点齐全：UIWorldSelect.cpp:1543-1546、UICharSelect.cpp:1450-1454(BtCharacter)、UICommonCreation.cpp:1452-1457(BtViewAll)、UIRaceSelect.cpp:868-873(classic 分支 BtPreview)。均 `ViewAllCharPacket().dispatch()` 后 return，不切页。
- Handler：LoginHandlers.cpp:551-596。header0=世界详情(push viewall_worlds:574，收齐 expected_worlds → emplace UIViewAllChar:581)；非0=概览(clear 缓冲:591, ready=false:592)。
- 弹窗路由：UIStateLogin.cpp:252-277 post_add 遇 VIEWALLCHAR → 失活所有 active 元素记入 viewall_hidden；update():100-117 检测 VAC deactivate 后 makeactive 全部恢复。
- **B1**：`viewall_ready` 是死变量（全仓仅声明/写，无读取）；且每个详情包收齐都 emplace，服务端多发会重复 emplace。
- **B2**：失活集合含 UILoginNotice/UILoginWait 等弹窗，恢复时一律 makeactive、无类型区分 → 并发弹窗可能被无条件重新弹起。
- **V3（功能缺陷，代码确认）**：VIEWALLCHAR 的 TYPE=VIEWALLCHAR 但 FOCUSED=false（UIViewAllChar.h:23-25）；UIStateLogin::send_key(:161-176) 只发 focused（登录态恒 NONE）→ VIEWALLCHAR::send_key(:151-169) 的 ESC/Enter/E/V 全部收不到。ESC 兜底 UI.cpp:581-593 走 state->send_key 仍被 NONE 吞。**键盘无法关闭 VAC，只能鼠标点 BtVAC**（:175-178）。

## 3. VIEWALLCHAR 窗口本身
- 来源/渲染：UIViewAllChar.cpp:20 ctor(0,0)+800x600；22 Login.img/ViewAllChar；26-30 backgrnd/BtVAC/BtEnter；44-82 遍历 viewall_worlds 建列表。
- **V1**：职业图标固定取 `Job/0`（:75-76），所有职业共用 beginner 图标，跨职业显示错误。
- **V2**：dimension 800×600、position 固定(0,0)、无居中策略；083 视口 1280×720 → 窗口贴屏左上不居中。点击命中区(:132-133)与绘制同偏移，点击对齐但视觉偏左上。需真机确认美术预期。
- 关闭：BtVAC deactivate:177；BtEnter 按 use_pic 选 UISoftKey→PickAllCharPicPacket 或 PickAllCharPacket(:189-202) 后 deactivate。选角成功切游戏态、UIStateLogin 销毁，viewall_hidden 随之销毁，自洽。

## 4. 交叉/复位
- A→VAC→关闭回 A：post_add 只失活不 remove，update 恢复，无黑屏、无重建。创角页开 VAC 后 PickAllChar 成功切游戏，自洽。
- **R1**：BtStart 在按钮回调里 remove(LOGINWAIT)（WorldSelect:1537/CharSelect:1443），与 UIStateLogin.cpp:~1509 注释「不能在按钮回调里 remove(this)」字面矛盾；因 worldselect 同时 remove+重建，当前无实害，属脆弱点。
- **R2**：`remove_selected()` 不含 `reset_request_state()`（满员门闩），门闩复位只在 reconnect 看护路径（UIStateLogin.cpp:86-97）间接发生；创角页 BtStart 不 reconnect（只 makeactive），若满员门闩此前置位，退回世界页时门闩可能残留。**需真机确认**（当前无创建满员场景的自动化手段）。

## 5. 083/classic 可达 vs 192 残留
- 可达：WorldSelect/CharSelect 的 BtStart+BtViewAll、RaceSelect(classic) BtStart/BtPreview/BtMake、CommonCreation(classic) BtStart/BtViewAll/BtPreview/BtCheckDuplicate。
- 192/现代残留（当前不生效）：use_192 分支、init_modern、modern BtPreview→show_charselect、1024×768 视口。

## 结论（按 083 可达风险排序）
1. **V3**：键盘 ESC/Enter 无法关闭查看所有角色窗口（代码确认功能缺陷）。
2. **V2**：VAC 窗口 800×600 贴左上不居中（代码确认，真机确认美术预期）。
3. **C1**：创角页回首页不复位背景 step（代码确认缺 set_step，真机确认表现）。
4. **B2**：下层弹窗被无条件恢复（代码确认，需并发场景）。
5. **V1**：职业图标共用 beginner（代码确认）。
6. **B1/R1/R2**：死变量/重复 emplace/注释代码不符/门闩残留（低概率或需真机）。

> 均源码静态证据；V2/C1/B2/R2 的最终视觉交互需真机点测。本轮未改代码。

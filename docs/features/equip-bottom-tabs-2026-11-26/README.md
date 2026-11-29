# 角色装备栏底部机器人/神秘开合 + 宠物迁移（2026-11-26）

分支 `feature/dev_0.0.1`。**已构建通过，未部署 live，未真机验收。**

## 需求与裁决
用户要的方案 A：机器人 UI 做成类似宠物的展开/收起，底部加按钮；间隔 6px；宠物装备画到机器人 UI 上；机器人 UI 下移使底部与主栏底部对齐；神秘紧贴机器人；移植神秘原始打开按钮放底部。

## 改动清单（逐文件，行号级）

### 1. `IO/UIElement.h` / `IO/UIElement.cpp`
- 新增 `anchor_left_bottom_of_box(box_pos, box_size, gap)`（h:~354，cpp:~180）：贴盒子左侧、**底边齐**（`y = box.y + box.h - dimension.y`），水平口径同 `anchor_left_of`（放不下翻右、夹回视口）。
- 新增 public `get_position()` / `get_dimension()`（h:~400）：宿主窗读子面板落点用。

### 2. `IO/UITypes/UIEquipInventory.h`
- `Buttons` 枚举加 `BT_ANDROID_SHOW/HIDE`、`BT_MYSTIC_SHOW/HIDE`（PET 段之后，不打乱序）。
- 新增 `set_android_panel(bool)` / `set_mystic_panel(bool)` / `pet_draw_origin()`。
- 新增展开态 `android_panel_open` / `mystic_panel_open`（默认 false）+ 定位缓存 `android_panel_pos` / `mystic_panel_pos`。

### 3. `IO/UITypes/UIEquipInventory.cpp`
- helper `try_tab_canvas_btn()`：Tab 裸 canvas（无 normal/0 子层）按 TwoSpriteButton 双 Texture 建钮，缺件 diag 跳过。
- 构造期（:~250）：机器人钮取 192 原生 `UIWindow4.img/Equip/Tab/enabled|disabled/3`（智能器页签，43×19），神秘钮取 `Equip/Equip/BtAutEqp`（57×13）；落点 x=6（用户裁决 6px 左间隔），y=bottom-36 / bottom-16，视觉矩形 (6,268)-(49,287) / (6,288)-(63,301)，均在 175×304 窗内、不重叠；落在 BtDetail/BtCashshop 停用空区，与宠物按钮不冲突。HIDE 与 SHOW 同址同资源，仅激活其一。
- `button_pressed()`：4 个新 case 调 set_*_panel。
- `set_android_panel()`：状态切换 + 显隐按钮互换；收起机器人时连带收起宠物；调 sync_side_panels。
- `set_mystic_panel()`：同上。
- `pet_draw_origin()`：返回 `android_panel_pos + pet_panel_pos`（宠物挂机器人 UI）。
- `draw()`：宠物底图/改色格原点 = 机器人展开时 `pet_draw_origin()`，否则原 `position + pet_panel_pos`；宠物图标 draw_at 宿主 = 展开时 `android_panel_pos`，否则 `position`。
- `pet_bodypart_by_position()`：命中宿主同源切换（展开时 `android_panel_pos`）。
- `sync_side_panels()`：机器人/神秘由"无条件 makeactive + 顶对齐"改为"按展开态 makeactive/deactivate"；机器人用 `anchor_left_bottom_of_box(position, base_dimension, 0)` 底对齐；神秘展开时 `anchor_left_of(android)` 紧贴、否则 `anchor_left_bottom_of_box`；写回定位缓存。

### 4. `IO/UITypes/UIAndroidEquip.cpp` / `UIMysticBadge.cpp`
- `toggle_active()` 删除"转发 host->toggle_active()"：点侧栏/ESC 不再连带关主窗，改由底部按钮控制。

## Layout QA（静态几何，1x，tol 1px；未真机）

| ID | 规则 | 期望 | 静态推导 | 判定 |
|---|---|---|---|---|
| L1 | 机器人按钮左间隔 | 6px | x=6 | PASS |
| L2 | 按钮在窗内 | y≤304 | 268..287 / 288..301 | PASS |
| L3 | 按钮不重叠宠物 | 宠物 Show x=102..169 | 新钮 x=6..63 | PASS |
| L4 | 机器人底对齐主栏 | 两者底 y 相等 | `anchor_left_bottom_of_box` | PASS |
| L5 | 神秘紧贴机器人 | 神秘右缘=机器人左缘 | `anchor_left_of(android,0)` | PASS |
| L6 | 宠物挂机器人 UI | 绘制/命中同原点 | `pet_draw_origin()` 双处一致 | PASS |
| L7 | 默认态 | 三栏收起 | 两个 open 默认 false | PASS |

> 上表均为源码几何推导，**真机坐标未经截图验证**。资源存在性来自 orange-wz 实测（Tab/3、BtAutEqp、BtArcEqp 节点齐）。

## 构建 / 产物
- 脚本 `tools/_build_equip_bottom_tabs_20261126.bat`（隔离 OutDir/IntDir，`/m:1`）。
- `MSBUILD_EXIT=0`，真实 error C/LNK/fatal **0 条**；所有 obj 新于 cpp。
- 产物 `build-equip-bottom-tabs-out/MapleStory.exe`，5,946,880 B，SHA256 `f09a06ecf5df3d64f66f8480628b0e8ec4b8945850af30f7580968aaebb5c275`（最终版；中途另有 `961d15d0`/`980f567e` 为中间构建）。
- **未部署 live**。构建后 live SHA 实测 `038b544c…`（登录器会回滚，部署前须重测）。
- **未做真机点测**。请用户部署后验证：三按钮点击开合、宠物迁移、底对齐与紧贴、按钮不重叠。

## 遗留 / 风险
- `BtArcEqp` 资源实测存在但未使用；机器人钮改用语义正确的"智能器"页签 canvas。
- 神秘"200级可解锁"锁与文案仍按 `UIMysticBadge.h:13-14` 原决定不画（无协议证据）。
- 并发会话：调查期间 `UIEquipInventory.cpp` 曾被外部改动（07:52），本实现基于 09:13 版本；若对方后续再改需重审。

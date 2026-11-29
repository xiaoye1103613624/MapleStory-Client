# 197 图腾窗贴角色装备栏右侧（不再重叠）— 2026-11-25

> 用户反馈：197 的图腾 UI 应紧靠角色装备栏 UI 的右侧，而不是重叠在其上方。
> 本文为点到面全链路结论 + 布局 QA。

## 1. 证据链（orange-wz MCP 实读 live）

- 资源根：`E:/MXD/BeiDou-Client-xy/Data/UI/UIWindow4.img`，节点 `Equip/totem/backgrnd`：
  - 尺寸 **141×70**，ARGB4444
  - **origin = (70, 35)**（接近位图中心，不再是 0,0）
- `equip_native_root()`（Util/UiAssetResolve.cpp:129-137）在 192/197 壳存在时返回 `UIWindow4.img/Equip`，
  因此 `UITotemEquip` 构造（UITotemEquip.cpp:27-29）吃的就是这张带中心 origin 的位图。

## 2. 根因（代码行号级）

| 环节 | 位置 | 结论 |
| --- | --- | --- |
| 宿主定位 | `IO/UITypes/UIEquipInventory.cpp:702` | `totem->anchor_right_of_box(position, base_dimension, 0)` 把 `totem->position` 放到主栏**右缘**、顶边齐——逻辑正确 |
| 贴图绘制 | `IO/UITypes/UITotemEquip.cpp:48`（旧） | `sprites.emplace_back(bg)` 裸登记，未带 DrawArgument |
| 引擎换算 | `Graphics/DrawArgument.h:134` + `Texture.cpp:121-128` + `Sprite.cpp:27-31` | 位图左上角 = `pos - center - origin`；裸 sprite 的 center=0 → 左上角 = `position - (70,35)` |
| 结果 | — | `position` 落在主栏右缘时，图腾位图**左缘 = 右缘−70**，即整块压进角色装备栏上方，正是用户所见重叠 |

附带同源于同一 `position` 基准的图标绘制 / 命中 / 悬停判定也随整体左偏 70px：
`UITotemEquip.cpp:64` `draw_at(position)`、`:122` `slot_by_position`、`:233` `is_in_range`。
一次修正 position 语义即可四处同时归位，无需分别改 CELLS。

## 3. 修复（一次性）

`IO/UITypes/UITotemEquip.cpp:48-49`：`sprites.emplace_back(bg, DrawArgument(backgrnd.get_origin()))`。

与原生同窗的 `UIAndroidEquip.cpp:57` 完全同法（`DrawArgument(shell_o)` 把 position 钉成位图左上角）。
此后 `position` 即图腾位图左上角，`anchor_right_of_box` 的贴右缘/顶边齐、
图标 `CELLS`、命中 `slot_by_position`、`is_in_range` 四者共用同一坐标系。
`UIEquipInventory.cpp:702` 的宿主锚点调用与 `UITotemEquip.h` 的 `CELLS` 常量**一行未动**。

## 4. Layout QA — 角色装备 + 图腾侧栏 / v1

- 结果：**PASS**
- Layout Contract：`bg=Equip/backgrnd (175×304, origin(0,0))`；`totem=Equip/totem/backgrnd (141×70, origin(70,35))`；
  `sibling_rules=[totem 左缘 = equip 右缘 + 0, 顶边齐]`；`grid=1`，`tol_px=1`。

| ID | 检查 | 期望 | 实测 | 判定 |
| --- | --- | --- | --- | --- |
| L1 | 水平相邻 | totem 位图左缘 = main.position.x + 175 | position=main 右缘，origin 已钉 → 左缘 = position | PASS |
| L2 | 顶边齐 | totem 顶 = main 顶 | anchor_right_of_box 令 y=box_pos.y，origin 已钉 → 顶边 = position.y | PASS |
| L3 | 无重叠 | totem 左缘 ≥ main 右缘 | 等号成立（gap=0，紧靠） | PASS |
| L4 | 命中/图标同源 | draw_at/slot_by_position/is_in_range 与位图同左上角 | 四处均读同一 position | PASS |
| L5 | 视口夹取 | 放不下时 UIElement 兜底翻左并 clamp | anchor_right_of_box 原逻辑未动 | PASS |

## 5. 构建与验收边界

- `Release|x64|v142`，`OutDir=build-page-totem\`；`build-page-totem.log` exit 0，`error C/LNK` 计数 0。
- 产物 `build-page-totem/MapleStory.exe`，5,818,368 B，mtime 2026-11-25 15:07:27 +08，
  SHA256 前 16 `F133867487C21276`。
- **未部署 live**（`E:\MXD\BeiDou-Client-xy\MapleStory.exe` 未覆盖）；真机验收待用户确认。
- 验收清单：开角色装备 → 图腾窗紧贴其右侧、顶边齐、无任何像素压在装备栏上；
  图腾 3 格可穿/卸/悬停 tooltip；拖动主窗时图腾同步跟随；关闭装备窗图腾一起关。

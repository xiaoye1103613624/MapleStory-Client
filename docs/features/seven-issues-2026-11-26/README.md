# 七项客户端缺陷一次性修复（2026-11-26 ~ 27）

> 用途：个人学习/技术研究，单机离线。
> 状态：**源码已改 + 构建通过 + live 已刷新**；**真机未点测**，不宣称功能已验收。
> 截图来源：用户明确为**当前端**（未标注参考端），按当前端缺陷证据采纳。

## 1. 范围与根因（行号级）

| # | 现象 | 根因 | 改动 |
|---|---|---|---|
| 1 | 天空之城商店偏左上、屋内图不适应多分辨率 | `Camera::update` 小地图 clamp 到 `hbounds.first()`（左上）而非居中 | `Gameplay/Camera.cpp:81-100` 小图居中 |
| 2a | 商店商品/滑块/金币/按钮错位 | orange-wz 实测 live `UIWindow.img/Shop` 底板 **463×499**，代码坐标 x 到 493/488/484 **越界**；`Shop2` 不存在；`select2`/`checkBox` 缺失 | `UIShop.cpp`：买列宽 257→218、卖列 284/200→236/220、滑块 x 257→226 / 488→456、金币 493→452、charlook 338→290、select2 回退 select、backgrnd2/3/4 判空 |
| 2b | 药水店道具看起来都一样 | 同上横向越界导致图标/名称/价格叠在一起（**数据层无问题**：服务端 `PacketCreator.getNPCShop:2772-2794` 与客户端 `OpenNpcShopHandler:434-462` 逐字段对齐；`ItemData::get` Cache key=itemid 无误） | 随 2a 一起修 |
| 3 | 临时属性 buffer 面板仍会弹 | 用户已拍板隐藏；`UI.cpp` 全局 D 兜底已删（b55fbc29），但 `UIBuffList.cpp:438-446` 的 D→makeactive 分支漏删 | `UIBuffList.cpp` 删除 D 分支 + 移除无用 include |
| 4 | 换图 NPC 从上方掉落 | 源码已具备完整 A+B 修复（`resolve_spawn_point` + load 后 `reanchor_spawns`），本轮不改 | 仅真机验收项 |
| 5 | 对话框选项下划线离字远 | `UINpcTalk.cpp:246` 用 `vline-(ls-ink_offset)`，`row_bottom=+ls` 抵消 ls → 横线落到 `vline+bt`（下一行字） | 改为 `ink_top = vline - ink_offset()` |
| 6 | 装备 tooltip 无悬浮仍常驻 | `UIStateGame::send_cursor` 只在 focused/front 两分支清 tooltip，漏 draggedicon/点击/空白 | 函数入口统一清一次（on-slot 同帧重挂） |
| 7 | 大地图打开闪退 | `UIWorldMap.cpp:432` `npc_pos[spot.second.type]` 越界（数组仅 4 项，type 无校验） | 加 `type < MAPSPOT_TYPE_MAX` 守卫 |

## 2. P7 orange-wz 资源校验（只读，128B key / GMS IV）

- `E:/MXD/BeiDou-Client-xy/Data/UI/UIWindow.img/Shop`：子节点仅 `select/meso/token/BtBuy/BtSell/BtRecharge/BtExit/TabSell/TabBuy/backgrnd`；`backgrnd` canvas **463×499**；`select` 162×35、`meso` 12×12。
- **不存在**：`backgrnd2/3/4`、`select2`、`checkBox`。
- `UIWindow2.img/Shop2` **不存在** ⇒ `UiAssetResolve::shop_root()` 实际总走 `UIWindow.img/Shop`。
- `TabBuy` enabled/disabled 各 4 帧、`TabSell` 各 7 帧（代码建 5 个卖出页签，够用）。
- 底图与测量图：`evidence/shop_backgrnd.png`、`evidence/shop_backgrnd_grid.png`。
- 校验脚本：`tools/_p7_shop_verify*.py`、`_p7_origins.py`、`_p7_tabs.py`、`_p7_measure_*.py`。

## 3. 构建与部署

| 项 | 值 |
|---|---|
| 构建 | `tools/build_smoke.bat` → `EXITCODE=0`，`error C` = 0，GATE OK |
| 中间产物 | 6 个 obj 已强制失效重建，mtime 00:18~00:21 > 改动 |
| live exe | `E:\MXD\BeiDou-Client-xy\MapleStory.exe` 2026-11-27 00:22:02，5,978,112 B |
| SHA256 | `b72b6a6711dfa71a4fa929c782dcd36ddf923a8189579d739a8393c98cadd499` |
| 回滚复核 | +8s SHA 仍 `b72b6a67…`，未回滚 |
| 构建日志 | `build_log.txt`（warning C 1824 为既有量级，非本次新增错误） |

## 4. 真机验收清单（未跑，需用户重启客户端）

1. 进天空之城杂货店：屋内图居中、商品双列对齐、滑块在白条、金币在白框、按钮齐全、药水道具各显示自身图标/名称。
2. 加 buff 后按 D：不再弹「临时属性」面板。
3. 换图：NPC 不从上方掉落（#4 源码已修，仅验 live 是否含修复）。
4. 有选项 NPC 对话：选中项横线紧贴文字底、不压下一行。
5. 装备栏悬停后移开：tooltip 消失。
6. 打开大地图：不闪退、npc 点位正常。
7. 注意：登录器可能回滚 exe，验收前实时核对 live SHA。

## 5. 边界

- 未做真机点测；源码/构建证据 ≠ 功能验收。
- #1 居中方案与已回滚的 `draw_normal_with_fade`（复制+镜像+淡出）是两套方案，无重影；见 `map-bg-viewport-fallback/README.md`。
- 未提交 git（工作区含大量并发 WIP）。

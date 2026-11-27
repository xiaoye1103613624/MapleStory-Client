# W3/W4 192 登录链 —— 确定性代码完成（2026-11-27）

> 证据：源码/构建/live SHA + 用户当前端 192 登录页截图。真机逐页视觉校准仍未做（本会话无桌面 GUI 控制）。

## 已提交
| commit | 内容 |
|---|---|
| c4e24d32 | W0 配置 `ui.login_skin` + LoginSkinAssets 门面 + vcxproj |
| adf71fe6 | W1 log 记录：Login192.img 84MB 异名入库 |
| 7cf0ebc8 | W2 6 类接门面 + 192 视口 1024×768 |
| 52889806 | W2-fix UIQuit 回登录视口按 skin |
| e1e2e112 | W3/W4 黑背景门闩 + order/192 + 30 职业置灰索引修正 |

## W1 资源（live，异名不覆盖 083）
- `Data/UI/Login192.img`（84MB，SHA dcb4bcfe）、`Logo192.img`（1.6MB）、`Gateway192.img`（1.2MB）、`MapLogin192.img`（24KB，back/0..7）、`Data/Map/Obj/login192.img`（12.9MB，5 职业场景）——全部 `batch_convert_key(GMS, verify)` 通过，083 原件保留。

## 确定性修复（逐条）
1. **黑背景门闩**：`LoginBackground::init()` 旧 `bei = !titleNew["backgrd"]` 门闩在 192 模式（Title_new 自带 backgrd 332×282）恒 false → early return → 全黑。改为 192 模式跳过（用户当前端截图证据）。
2. **order/192**：192 模式 `order` 读 `order/192`（完整 30 职业）；`hotList/newList` 仍 35（192 无 hotList/192）。
3. **30 职业置灰索引修正**：`class_isdisabled` 按槽位索引访问，旧版拿 class id 当槽位 → 龙神弹双刀框错位。改为按 class_map 查真实槽位放行 5 职业，其余 25 灰。

## 用户当前端截图证据
- 192 登录页截图：面板已是 192 韩文版（`冒险岛ID`/`네네이월드ID`/`ID저장`）→ 证明门面读到 `Login192.img`。
- 但**背景全黑** → 已修（黑背景门闩，本轮），待用户切 192 复看。

## 未完成（需真机视觉校准，本会话无 GUI 控制）
- 192 面板坐标仍是 083 硬编码（UILogin.cpp:57 title_pos(344,246)、:181-198 控件坐标）→ 截图里面板偏左上，需按 192 基准重排。
- 世界/选角/创角各页 50+ 坐标常量未改。
- 192 独有面板（OTP/排队/跨服）置灰文案未做。
- 30 职业翻页视觉未验（book 每屏 INDEX_COUNT=6，靠翻页浏览全部 30）。

## 当前 live 状态
- 配置 `ui.login_skin=083`、`ui.create_char=classic`（安全第一）。
- live exe SHA `325b91318e87c8ed`（实时核对 MATCH，含全部 W3/W4 修复）。
- 切 192 验证：改 `xy-config.yaml` 的 `login_skin: 192` 重启。回退改回 083。

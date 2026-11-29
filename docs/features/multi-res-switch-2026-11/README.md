# 多分辨率切换门闩与 UI 居中（2026-11）

> 状态：**已实现（静态闭环）**；真机逐档 / 商城进出为部分未跑  
> 适用：`E:\project\MapleStory-Client` → 部署 `E:\MXD\BeiDou-Client-xy`  
> 日期：2026-11-24  
> 相关基础：`docs/features/multi-resolution/`（档位表 / SysOpt / HUD 公式已落地）  
> 产物目录：`docs/features/multi-res-switch-2026-11/`

## 1. 背景与目标

在已有 9 档实时切换栈上，按用户五条规则收口：

1. **登录态 / 全屏商城态**：视口锁定，禁止态内热切分辨率  
2. **其它（游戏态）**：SysOpt 确定后实时切档  
3. **持久化**：`window.game_*` 落盘；下次进图或退出商城回游戏必须恢复已改档位  
4. **底栏**：保证最小内容宽；视口更宽时底栏整组水平居中；角锚 UI 不变  
5. **窗体 / 对话 / 信息 UI**：打开时相对当前分辨率居中（未拖过）或夹回视口

明确不做：不改角锚侧栏几何、不碰键盘窗深 QA 同批文件（`UIKeyConfig` 等）、不提交 git。

## 2. 影响范围

| 层级 | 路径 | 变更 |
| --- | --- | --- |
| 客户端 | `Util/ResolutionTiers.h` | 增 `CASHSHOP_W/H=800×600` |
| 客户端 | `IO/UI.h` / `UI.cpp` | `get_state` / `allows_realtime_resolution`；LOGIN/CASHSHOP 清 deferred + 锁视口 |
| 客户端 | `IO/Window.cpp` | deferred 仅 GAME 落地，其它态丢弃排队 |
| 客户端 | `IO/UITypes/UIOptionMenu.cpp` | SysOpt 始终落盘；仅 GAME 排队实时切 |
| 客户端 | `Net/Handlers/CashShopHandlers.cpp` | 商城 transition 用 `apply_viewsize(CASHSHOP_*)` + 清 deferred |
| 客户端 | `Net/Handlers/SetFieldHandlers.cpp` | 注释对齐 800×600（逻辑仍为全 SET_FIELD 恢复 game_*） |
| 客户端 | Equip/Item/Skill/CharInfo/Stats | 首次打开 `center_if_position_unset`（additive） |
| HUD | `Util/HudLayout.h` + classic StatusBar | 既有 `HUD_DESIGN_W=800` + `hud_center_x`（本轮未改公式） |

## 3. 最终实现逻辑

### 3.1 状态机门闩

```text
LOGIN     → clear_deferred + apply(LOGIN_W×LOGIN_H=1280×720)
CASHSHOP  → clear_deferred + apply(CASHSHOP_W×CASHSHOP_H=800×600)
GAME      → 不在 change_state 写 Constants；由 SET_FIELD / SysOpt deferred 驱动

Window::check_events:
  if allows_realtime_resolution() && apply_deferred → initwindow / HUD 广播
  else if deferred_pending → clear（丢弃，避免登录/商城热切）
```

### 3.2 持久化与恢复

- SysOpt OK：`GameTier/GameWidth/GameHeight` + `Configuration::save()` **始终写**  
- 仅 `UI::allows_realtime_resolution()` 时置 `sysopt_pending_apply` → 下一帧 `queue_viewsize`  
- 进图 / 换图 / **退出商城**：`SetFieldHandler` → `apply_game_viewsize()` 读 `window.game_*`

### 3.3 底栏与窗居中

- classic HUD：`HudLayout::hud_content_w` / `hud_center_x`；`content_w` 至少 `HUD_DESIGN_W=800`（宽 QS 时 `800+qs`）；`VWIDTH>content_w` 整组水平居中；Edge 角锚不变  
- 对话/大地图/公告：`LayoutPolicy::Center` + `makeactive` 重锚  
- 可拖信息窗：首开 `center_if_position_unset`（保存坐标仍为默认才居中）

## 4. 证据口径

| 来源 | 结论 |
| --- | --- |
| 既有 `multi-resolution/evidence/angel-resolution-*.json` | Angel 无原生多分辨率；StatusBar 800 设计网格 |
| 既有 IDA / `multires-ida-reuse-2026-11-20.md` | QS ChangeScreenResolution 8/28 格规则 |
| CashShop.img Base/backgrnd | 全屏商城锁 800×600（非 1024） |
| 本轮 | 状态机门闩为源码硬化；未新开 IDA 会话（沿用归档） |

## 5. 构建与部署

| 项 | 值 |
| --- | --- |
| 构建 | `tools/build_smoke.bat` → `EXITCODE=0` |
| OutDir | `E:\MXD\BeiDou-Client-xy\MapleStory.exe`（vcxproj 直出） |
| 时间 / 大小 | 2026-11-24 12:07:46 / 5,655,552 B |
| SHA256 | `D09D7F898543964E9B746B82B2C5534DAADD295106211206733F694A47A4EFCD` |
| 归档 | `build-multi-res-switch-20261124/` |
| 僵尸进程 | 5× MapleStory Access denied；**未挡链接覆盖** |

## 6. 验证：live vs static

见 [notes/checklist.md](notes/checklist.md)。

## 7. 预留与协调

- 未重跑 9 档自动矩阵 / 商城进出真机（需服务端 + 人工或输入管线）  
- 未改 `UIKeyConfig`（与键盘窗深 QA 后台 agent 错开）  
- **未 git commit**（等用户授权）

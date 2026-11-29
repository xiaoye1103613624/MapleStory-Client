# 解析摘要与缺口（本轮）

## 已证实（仓库既有 + 本轮只读）

- 档位服务、SysOpt 下拉、`queue_viewsize`、`UIStateGame` 广播、`HudLayout` 居中公式已在 `docs/features/multi-resolution/` 闭环。  
- 全屏商城曾强制 1024×768，后改为 800×600；退出靠全量 `SET_FIELD` → `apply_game_viewsize`。  
- Angel 无原生多分辨率；底栏「过宽居中」是用户锁定偏离，非 Angel 左贴边。

## 本轮补的缺口

1. **态内热切门闩缺失**：deferred 可在 LOGIN/CASHSHOP 落地 → 加 `UI::allows_realtime_resolution` + Window 丢弃。  
2. **商城入口不一致**：transition 手写 `set_viewwidth/height`，`change_state(CASHSHOP)` 不锁视口 → 统一 `apply_viewsize(CASHSHOP_*)` + clear deferred。  
3. **SysOpt 非游戏态**：若将来可开，仍应落盘但不排队 → commit 分支。  
4. **信息窗首开居中**：Equip / Item / Skill / CharInfo / Stats 补 `center_if_position_unset`（不碰 KeyConfig）。

## 推荐 / 待决

- **无待决项**；范围按用户五条直接硬化。  
- 真机矩阵留给用户或后续会话（僵尸进程 + 输入管线历史坑）。

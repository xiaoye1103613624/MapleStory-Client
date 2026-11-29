# 侧栏精简 + 图标补齐 + Web 脚本绑定（2026-11-24）

## 变更

1. **去掉有快捷键入口**：任务 / 活动 / 勋章（live `side_menu.json` revision=3、服务端 `defaultSeedJson`、DB `xy_side_menu`）。
2. **ICON 补齐**：`17thEvent` / `PL_2018CNY` / `wz2_UEvent` / `Event` / `advRemaster` → 仓库与 live `UI/SideIcons/frames/`（现 22 套含 Anvil）。
3. **Web**：
   - 已有新增目录/功能、编辑、排序、删除、保存下发。
   - 弹窗补齐 iconKey / action / arg。
   - NpcScript：下拉 `scripts/npc/{id}.js` + 对话/商店模式（`npcId` / `npcId:shop`）。
   - 新接口 `GET /sideMenu/v1/npc-script/list`。
   - Builtin 下拉剔除有键功能。

## 核 Web

- 路由：`菜单 → 游戏 → 侧栏菜单`（`menu.game.sideMenu`）。
- `vue-tsc` sideMenu **0 错**；`gms-server` compile **EXIT=0**。
- DB：`revision=3`，`has_quest/event/medal=0`，`has_checkin=1`。

## 你需要做的

1. **重启 Java 服务端**（加载新 Controller/Service）。
2. **刷新/重建 gms-ui**（`npm run dev` 或重新 `vite build`）后打开「侧栏菜单」。
3. 客户端已用本地 `side_menu.json` revision=3；登录后会吃 DB 下发。

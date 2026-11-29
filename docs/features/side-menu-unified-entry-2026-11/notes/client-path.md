# client-path sync preference（本会话）

| 项 | 值 |
|---|---|
| live | `E:\MXD\BeiDou-Client-xy\MapleStory.exe` |
| 占用策略（本会话） | **B**：结束 MapleStory 进程后覆盖 |
| 本轮产物 | `build-sidemenu-flyout-panel-20261124\MapleStory.exe` |
| 备份 | `MapleStory.exe.bak-before-flyout-panel-20261124` |
| frames | `UI\SideIcons\frames\` 已同步 |
| 同步结果 | SHA256 `E1F16285…C10887`，8s 复核一致 |
| 备注 | 5 个无 Path 的 MapleStory PID Access Denied（疑似幽灵），文件本身可覆盖 |

## 2026-11-24 夜（展开动画修复）

| 项 | 值 |
|---|---|
| 本轮产物 | `build-sidemenu-clean-20261124\MapleStory.exe` |
| 备份 | `MapleStory.exe.bak-before-clean-20261124` |
| SHA256 | `30CA1DF2...6329A69`，MATCH=True，5s STABLE=True |
| 修复 | 删底板死代码 + 空 appears 根治爆炸 + 回归 1A 右展横排 |

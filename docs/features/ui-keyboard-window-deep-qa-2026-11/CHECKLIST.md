# 键盘开窗 + 功能窗深核验清单（2026-11-24）

> 范围 C；真机 `E:\MXD\BeiDou-Client-xy` + `login.auto` admin；截图仅备选。  
> 判据：PASS / FAIL / 预留 / 阻塞。动码须记文件。  
> Fresh-start 收口：静态 + staging 构建 + 既有 live 抽检；新 Family 门控仅在 staging。

## Wave 0 环境

| # | 项 | 结果 | 备注 |
|---|---|---|---|
| 0.1 | s9 8484 listen | PASS | PID 96188 |
| 0.2 | login.auto + pass | PASS | Settings auto=true；xy-config account/pass=admin |
| 0.3 | 构建部署 | PASS | 本轮 `build_smoke` EXITCODE=0 → live `E:\MXD\BeiDou-Client-xy`；归档 `build-ui-softkey-gate-20261124` |
| 0.4 | 进图 | PASS | SDL_app XiaoYE Admin；本会话截帧可见 |

## Wave 1 键盘开窗

| 键 | KeyAction | UI | 结果 | 证据/备注 |
|---|---|---|---|---|
| E/U | EQUIPMENT | UIEquipInventory | PASS* | 路由+usable 门控；*布局既有 W7 |
| I | ITEMS | UIItemInventory | PASS* | 同上 W8 |
| S/C | STATS | UIStatsInfo | PASS* | W6 |
| K | SKILLS | UISkillBook | PASS* | W9 |
| R/. | FRIENDS | UIUserList | PASS* | |
| P | PARTY | UIUserList | PASS* | |
| G | GUILD | UIUserList | PASS* | |
| W/N | WORLDMAP | UIWorldMap | PASS | Border 回落 + keymap 按 Border require_usable |
| J/Q | QUESTLOG | UIQuestLog | PASS* | 本会话截帧 Quest 开着 |
| M | MINIMAP | UIMiniMap | PASS* | |
| B | MONSTERCOLLECTION | UIMonsterBook | PASS* | A5 封面另线 |
| \\ | KEYBINDINGS | UIKeyConfig | PASS | 默认表已对齐 s9 |
| H | WHISPER | UIWhisperTargetDlg | PASS* | SoftKey 接线 |
| F | MEDALS(FAMILY) | UIFamily | PASS* | 默认表补 F；staging 增 Family require_usable |
| ; | MEDAL | UIMedal | PASS | 默认表改 MEDAL |
| O | MANAGELEGION | UIPartySearch | PASS | 真机开窗；边距+FOCUSED 修；orange-wz 有根 |
| V | EVENT | UISpecial | PASS | 键 V 已改 `open_event_window`（与 SoftKey 同路径）；EventList 本包缺失→UISpecial |
| ESC | MAINMENU | UIGameMenu | PASS | classic 真机可见 |
| ` | CASHSHOP | packet | PASS* | |
| L | NOTIFIER | inert | 预留 | 无 s9 后端 |
| [ ] ' | MENU/QS/CHAT | StatusBar | PASS* | |

风险项：

| # | 项 | 结果 | 备注 |
|---|---|---|---|
| R1 | `;` MEDAL vs MEDALS | PASS | KeyConfig 默认表已改 |
| R2 | EVENT vs SoftKey UIEvent | PASS | open_event_window；MiscShells 无残留 emplace |
| R3 | usable() 静默 | PASS | require_usable+diag；补 Family |
| R4 | NOTIFIER inert | 预留 | |
| R5 | Storage/MonsterBook | PASS* | A3 Trunk 已在；A5 真机另验 |
| R6 | Icon cell 四窗 | PASS* | 既有 D7c；本轮未回归拖拽 |

## Wave 2 底栏二次入口

| # | 项 | 结果 | 备注 |
|---|---|---|---|
| 2.1 | UIShortCut 11 钮 | PASS* | button_pressed → 同 keymap emplace |
| 2.2 | B3 双开回归 | PASS* | emplace 复用 toggle |
| 2.3 | UIGameMenu 5 钮 | PASS | Channel/GameOpt/SysOpt/Quit；截帧 SoftKey 可见 |
| 2.4 | Option/GameOpt/SysOpt | 预留/PASS | OptionMenu 无完整控件（绕开）；Game/SysOpt 有根可开 |
| 2.5 | Esc→目录 | PASS | dirty-focus 续传已在 |

## Wave 3 SoftKey 壳窗

| 结果口径 | 说明 |
|---|---|
| PASS/预留 | 见 [notes/softkey-shell-static.md](notes/softkey-shell-static.md)；`softkey_open_gated` + 缺根 `active=false`/diag；Event→open_event_window；本轮 skip live 逐壳 |

## Wave 4 弹窗

| # | 项 | 结果 | 备注 |
|---|---|---|---|
| 4.1 | Whisper 目标框 | PASS* | H / SoftKey |
| 4.2 | Quit 确认 | PASS* | askReward 缺→UIQuitConfirm |
| 4.3 | Help→脚本中心（BtNPT/帮助） | PASS | 本会话截帧 NPC「欢迎来到BeiDou脚本中心」；L 键仍 NOTIFIER inert |
| 4.4 | Notice Ok/YesNo | PASS* | UIOk/UIYesNo 路径在 |

\* = 路由/代码已核；本轮未逐窗像素重测（依赖既有 W 清单 + 抽检）。

## Live gaps（关僵尸后可补）

1. ~~覆盖 staging `MapleStory.exe` → live~~ → **已收口 15:38**：统一工作树重构建直出，live SHA `8A5E41DE…`（见 README）  
2. 复验 F→Family 在 Family 根缺失时的 diag_once（真机逐窗，本轮 skip）  
3. SoftKey 壳窗逐个开/Esc 关（可选；本轮 skip）

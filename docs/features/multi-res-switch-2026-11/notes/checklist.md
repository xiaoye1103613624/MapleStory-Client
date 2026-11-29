# 验收清单 · multi-res-switch-2026-11

图例：`[x]` 已证实 ｜ `[~]` 静态 / 部分 ｜ `[ ]` 未跑真机

## 规则对照

| # | 规则 | 状态 | 证据 |
| --- | --- | --- | --- |
| 1 | 登录态视口固定 1280×720，态内不热切 | [~] | `UI::change_state(LOGIN)` + Window 丢弃 deferred；矩阵历史见 `multi-resolution` |
| 2 | 全屏商城态固定 800×600，态内不热切 | [~] | `CASHSHOP_W/H` + transition + change_state 双保险；**未跑**进商城截图 |
| 3 | 游戏态 SysOpt 实时切档 | [~] | `allows_realtime_resolution` → queue → check_events；历史 V5.3 输入管线未复跑 |
| 4 | 落盘后下次进图 / 退出商城恢复 game_* | [~] | `apply_game_viewsize` 全 SET_FIELD；静态确认；**未跑**商城进出 |
| 5 | 底栏最小宽 + 过宽居中；角锚不变 | [~] | `HudLayout` 公式；本轮未改；历史 HUD 截图在 `multi-resolution` / hud 笔记 |
| 6 | 窗/对话打开相对当前分辨率居中 | [~] | 已扩：Equip/Item/Skill/CharInfo/Stats + UserList/PartySearch/Family/Shop/Event/Delivery/Memo/FamilyTree/StoreBank/Joypad/DailyGift/GuildBBS/Messenger；KeyConfig 故意不动；**未跑**逐窗截图 |

## 构建 / 部署

| 项 | 状态 |
| --- | --- |
| Release x64 `EXITCODE=0` | [x] |
| 部署 `BeiDou-Client-xy` OutDir 直出 | [x] 12:07:46 / SHA256 见 README |
| 归档 `build-multi-res-switch-20261124/` | [x] |
| 僵尸进程 kill | [~] `taskkill /F` 5× Access denied（未挡 OutDir 链接覆盖；按用户口径后续一律先杀后启） |
| 统一工作树重构建直出 live | [x] 2026-11-24 15:38:15 / 5,738,496 B / SHA `8A5E41DEEF3F26809AD7888B214AB72A3E714EA873C242F18C821FF87373ABF1`（键盘 QA + 多分辨率 + Wave5 旁路门控全含），归档 `build-unified-20261124-1538/`（含 .pdb） |

## 未跑补救

1. 启 s9 → 进图 → SysOpt 切档 → 量客户区  
2. 进全屏商城确认 800×600、态内改档不生效、退出恢复 game_*  
3. 宽屏截底栏居中；开装备/背包/技能确认首开居中  

# Wave1 代码修复纪要（2026-11-24）

## R1 `;` MEDAL vs MEDALS

**证据**：s9 `GameConstants.DEFAULT_*` 中 key `39`(SEMICOLON)→action `27`(MEDAL)；key `33`(F)→action `26`(FAMILY)。  
`KeyMapTranslate::from_server(27)=MEDAL`。

**修**：[`IO/UITypes/UIKeyConfig.h`](../../../IO/UITypes/UIKeyConfig.h)  
- `alternate_keys` / `basic_keys`：`SEMICOLON`→`MEDAL`（原错绑 `MEDALS`）  
- 补 `F`→`MEDALS`（Family）  
- `O`→`MANAGELEGION`（PartySearch；basic 原 `ENHANCEEQUIP` 无开窗 case）

## R2 EVENT 双路径

键盘 `V`→`UISpecial`（扩展福利）。SoftKey/底栏 `UIEvent` 在缺 `EventList` 时半成品 `makeactive` 无反应。

**修**：[`UIEvent.h/cpp`](../../../IO/UITypes/UIEvent.cpp) `open_event_window()` + `makeactive` 守卫；MiscShells SoftKey/`UISlideMenu`/`UIEventWindow` 改走该入口。

## R3 usable() 静默

**修**：[`UIStateGame.cpp`](../../../IO/UIStateGame.cpp) keymap 开窗加 `require_usable`→`diag_once` + DEBUG 日志。  
**本会话补**：`MEDALS`（Family）原先无 usable 门控；现 `require_usable("Family", …)` 失败则 diag 并跳过 emplace（与 Equip/Item 等同口径）。MEDAL 仍允许 Title 缺失 ColorBox 兜底，不硬门控。

## WorldMap Border

orange-wz：`UIWindow.img/WorldMap/Border/0..7` 全在；`UIWindow2` 无 WorldMap 节点。  
运行期 diag 仍可能因解析器/空壳抢先出现。

**修**：[`UIWorldMap.cpp`](../../../IO/UITypes/UIWorldMap.cpp) Border 不可用时强制回落 `UIWindow.img/WorldMap`。

## R4 NOTIFIER

保持 inert（无 s9 后端）。

## SoftKey 壳门控 + 居中（续，skip live）

- `UIMiscShells.cpp`：`softkey_open_gated`；`load_window_bg` 失败 `diag_once`；缺根 ctor `active=false`
- ShortCut SoftKey 字母表走门控；BuffList 例外（HUD）
- `UIStateGame`：EVENT→`open_event_window`；WorldMap Border `require_usable`
- 信息窗 `center_if_position_unset`：UserList/Family/PartySearch/Shop/Event 等（见 softkey-shell-static.md）

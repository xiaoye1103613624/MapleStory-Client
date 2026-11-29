# 键盘开窗 + 功能窗深核验（2026-11-24）

接续 deepseek harness `session-1627c726` Turn22；本会话 **fresh start** 收口 Wave0–4 + docs。范围 C；真机 `E:\MXD\BeiDou-Client-xy` + `login.auto` admin。

## 本轮代码修复

| 项 | 文件 | 说明 |
|---|---|---|
| R1 键表对齐 s9 | [`IO/UITypes/UIKeyConfig.h`](../../../IO/UITypes/UIKeyConfig.h) | `;`→MEDAL；补 F→Family(MEDALS)；O→PartySearch(MANAGELEGION) |
| R2 Event 双路径 | [`UIEvent.*`](../../../IO/UITypes/UIEvent.cpp) + MiscShells | `open_event_window()`：有 EventList→UIEvent，否则 UISpecial；禁半成品 makeactive；无残留 `emplace<UIEvent>()` |
| R3 usable 静默 | [`UIStateGame.cpp`](../../../IO/UIStateGame.cpp) | keymap 开窗 `require_usable`→diag；本会话补 **Family** 门控 |
| WorldMap Border | [`UIWorldMap.cpp`](../../../IO/UITypes/UIWorldMap.cpp) | Border 缺失时回落 `UIWindow.img` |
| PartySearch | [`UIPartySearch.*`](../../../IO/UITypes/UIPartySearch.cpp) | FOCUSED；底钮/状态文案边距；缺根 active=false |

构建：`build-ui-keywin-qa-20261124/MapleStory.exe`（2026-11-24 12:32，SHA256 `30DA22A4…`）。

## Wave0 环境

- Settings `login.auto=true`；xy-config `account/pass=admin` — PASS
- s9 `:8484` listen — PASS
- `_ui_asset_diag` 已清空并备份至 `evidence/ui_asset_diag_prebuild_20261124.txt`
- Release x64 `/m:1` → staging OutDir **PASS**
- live 覆盖：多只 MapleStory 僵尸占用 → **Access denied**（约定可接受）。live 仍为 12:18 产物（`88C3E6BD…`），**未含本会话 Family require_usable**；关进程后拷 staging 即可

## 真机抽检（本会话）

- auto-login 进图 Admin；hwnd SDL_app 存活
- SendInput 扫键：`e,i,s,k,r,p,g,w,j,m,b,\,h,f,;,o,v,esc,l` — 进程未崩；diag 无新 miss
- 截帧：脚本中心 NPC 对话已开（Help/BtNPT → ENTER_MTS）；Quest + SoftKey 底栏可见
- PostMessage 对 SDL 不可靠；桌面注入/截图用于抽检

清单见 [CHECKLIST.md](CHECKLIST.md)；笔记 [notes/](notes/)。

## 明确预留 / live gaps

- NOTIFIER(L) inert（无 s9 后端）
- UIOptionMenu：`StatusBar3.img/OptionMenu` 有节点但 classic 路径已绕开 → GameOpt/SysOpt；完整 OptionMenu 交互仍 **预留**
- EventList 本包缺失（orange-wz 无节点）→ SoftKey/底栏走 UISpecial
- Quest MARKNPC / 宠物穿戴协议
- SoftKey 无底板壳：不崩 + LOG_WARN，不发明 UI
- ~~**live gap**：staging 新 exe 待关僵尸后覆盖~~ → **已收口（2026-11-24 15:38）**：从统一工作树（键盘 QA + 多分辨率 + Wave5 旁路门控全在）重构建 `build_smoke.bat` EXITCODE=0，OutDir 直出 live。`E:\MXD\BeiDou-Client-xy\MapleStory.exe` = 15:38:15 / 5,738,496 B / SHA256 `8A5E41DEEF3F26809AD7888B214AB72A3E714EA873C242F18C821FF87373ABF1`，归档 `build-unified-20261124-1538/`（含 .pdb）。旧 staging（30DA22A4… / D91D932C…）已被统一构建取代。
  - 5 只 MapleStory 僵尸 `taskkill /F` 仍 Access denied（历史 known，未挡 OutDir 链接覆盖）；按用户口径后续占用一律先杀后启，不再询问。
  - Family `require_usable` 失败 diag 仍属真机逐窗项；本轮按「先不验证、只修」口径**未逐窗点验**，统一 exe 已含该逻辑。

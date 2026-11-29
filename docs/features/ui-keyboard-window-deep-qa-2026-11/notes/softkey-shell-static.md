# SoftKey 壳窗静态核验（Wave3）

来源：[`UIMiscShells.cpp`](../../../IO/UITypes/UIMiscShells.cpp) SoftKey 表 + ctor 缺根路径。

| UI | 缺素材行为 | 静态结论 |
|---|---|---|
| UIEvent | EventList 缺 → `open_event_window`→UISpecial | 已统一；键 V / SoftKey / 底栏同入口；有底板时 `center_if_position_unset` |
| UIGameOpt / UISysOpt | SoftKey O → `softkey_open_gated(GameOpt)` | orange-wz：`UIWindow.img/GameOpt\|SysOpt` 有；可开 |
| UIOptionMenu | StatusBar3 有 OptionMenu 节点，classic GameMenu 绕开 | **预留**（不经空壳、不发明控件） |
| UIPartySearch | keymap + SoftKey `softkey_open_gated`；缺根 inactive | orange-wz 有根；首开居中 |
| UIMedal / UIFamily | Family：`require_usable` + 缺根 `active=false`；Medal ColorBox 兜底 | 可开 |
| SoftKey 字母壳（MapleTV / AdminClaim / BetaEdition / NewYearsCard / Admin / FamilyTree / DailyGift / Wedding / Delivery / Minigame* / FloatNotice / MobGage / EntrustedShop / StoreBank / QuestAlarm / Channel / Messenger / GameOpt 等） | 开窗前 `softkey_open_gated`；ctor 缺根 `active=false` + `diag_once`（经 `load_window_bg`） | **预留或可开**：无底板不静默空壳 |
| UIBuffList（SoftKey U） | HUD 常驻，**不**走 window 门控 | 可开 |
| UIQuit / UIQuitConfirm | askReward 缺→QuitConfirm | 已有门控 |

## 本轮代码收口（skip live）

- `softkey_open_gated` + `load_window_bg` 失败写 diag
- ShortCut SoftKey 表改门控开窗；EVENT 键盘改 `open_event_window`
- WorldMap keymap 按 Border（含 legacy 回落）`require_usable`
- 常见信息窗补 `center_if_position_unset`（UserList/PartySearch/Family/Shop/Event/Delivery/Memo/FamilyTree/StoreBank/Joypad/DailyGift/GuildBBS/Messenger；KeyConfig 不动）

## Wave4 SoftKey 门控扩展（2026-11-24，skip live）

- GameMenu F5–F12 / 标点 SoftKey（ShortCut/SlideMenu/MultiLine/MateMessage/TreasureBox/Book/AranSkillGuide/Reset/itemSearch/GMBoard/QuestIcon/FadeYesNo/UtilDlgEx*）→ `softkey_open_gated`
- GameMenu A/M/C/U/J + Macro K/E；ShortCut 钮/数字键；SlideMenu PartySearch
- ctor 缺根 inactive：QuestAlarm / DimensionalMirror / ShortCut / TreasureBox
- 旁路入口 usable 门控：SkillBook→SkillMacro、KeyConfig→MacroSkill/JoyPad、StatusBar JoyPad、NewYearsCard→Memo/Wedding

## Wave5 旁路 + 共享门控头（2026-11-24，skip live）

- 新增 [`Util/UiWindowOpen.h`](../../../Util/UiWindowOpen.h) `open_window_gated`
- 背包现金双击壳 / 鉴定·种植钮；装备 V；商城 A/E；OptionMenu Reset；UserList PartySearch/Messenger
- StatusBar Claim/Delivery/Plant/Admin/Family/Coupon/Maker；Family→FamilyTree；Event→EventWindow/MapleEvent/raise；Plant→raise
- ctor 缺根 inactive：EnchantSkill / SpeedQuiz / InitialQuiz / AskPet / EnergyBar / Enhance
- DailyGift **不**走 `window()` 门控（真根 `DailyGiftStage.img`，ctor 灰底回退）

真机逐窗开/关：按用户口径本轮跳过 → CHECKLIST Wave3 live gaps。

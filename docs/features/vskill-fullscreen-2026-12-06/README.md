# V技能全屏动画创作嫁接（400011004/054/068/047）

## 需求与定性
用户反馈：5转技能（黑暗之矛/黑暗灵气/灵魂助力效应/枪旋风暴）无全屏动画。
取证：282 源头 `_Canvas` 126 卷全局扫描 256 个 screen 节点、11 个含 screen 技能，这4个原生无 screen（对照 400011027 有）；280 dump/live/服务端 XML 四源一致。
定性：**原生没配全屏资源**（非移植丢失）。用户要求"创作嫁接、一定要闭环"→ 设计新功能，深度借鉴原生 screen 机制。

## 实现逻辑
- 客户端 `Gameplay/Combat/Skill.cpp:244-290` 的 `extrauseeffect` 构建段对**所有技能**检测 `screen` 节点（独立于 useEffect 主分支），命中即 `ScreenUseEffect → ScreenFxLayer` 播全屏；开关 `SysOptSkillEffects` 默认 true（Configuration.h:964）。→ **纯资源方案，不改代码**。
- 源：282 `_Canvas_072.wz/40001.img/skill/400011027/screen`（27 帧 684×~270 DXT5）。
- 流水线（AGENTS.md §3.1）：orange-wz load（TMS key `AAAAAA==`+`_tms282_key128.b64`）→ copy_paste screen 子树 → save_as staging → `batch_convert_key` 转 GMS（`TSPHKw==`+`_gms_key_128.b64`，verify=ok+verified fingerprint 100371c1…）→ load live 40001.img(GMS) + screen(GMS) → copy_paste 4技能完整子树 + screen 粘进每个 → save_as staging → 原子替换 live。

## 验证
- 转 key verify：ok+verified。
- 新 img GMS 解析：4技能各 27 帧 screen，400011027 仍 48 帧，技能总数 12 不变（完整）。
- live SHA `6247453317053c5437126a39` == new，实时核对；备份 `40001.img.bak-beforescreen-20261206`（SHA 5649b7e2…）。
- **真机未验**：需重开客户端放这4个技能看全屏演出。

## 回滚
还原 `40001.img.bak-beforescreen-20261206` 即可（客户端关闭时）。

## 风险/边界
- 全屏素材是 400011027 的原生演出，语义与这4技能不完全贴合（创作性借鉴，非原生专属）。若要专属演出需美术另做。
- screen 走 `SysOptSkillEffects` 开关，若玩家关了画面效果则不播（原生语义）。

# buff错位修复 + "黑暗契约"特效取证（2026-12-15 续）

> ⚠️ **对象纠正（重要）**：用户说的"黑暗契约"经录屏(XiaoYe_21-41-26.mp4, 34.8s)tooltip 确认 = **6转 HEXA 技能 1341502（黑骑H2，desc"摧毁注入黑暗契约的武器，引领所有敌人走向灭亡"，30级）**，不是5转400011047/054"黑暗灵气"（虽然后者desc里也提到"黑暗契约"字样）。之前几轮查5转黑暗灵气是查错对象。下文第二节保留原"黑暗灵气"取证作为过程记录，真正要修的是6转1341502的 effect3/effect4 大帧右下角漩涡（方案B范围）。

## 二之二、6转"黑暗契约"(1341502)右下角大漩涡 —— 根因与修复（本轮）
- 录屏 34.8s 实证：tooltip="黑暗契约"(1341502)，右下角有巨大深蓝漩涡（占1/4屏）。
- 根因：1341502 的 effect3(1168×808)/effect4(876×516) 无 origin，本端 Skill.cpp 尺寸探测 `probe.get_dimensions_at` 在技能构造期可能读到 0 → `is_field_large=false` → 走 VSkillUseEffect 角色脚点锚点 → 大帧铺向右下。
- 修复（本轮）：
  - `Skill.cpp:302`：加白名单 `known_large = (skillid==1341502 || skillid==3241502)`（orange-wz 实证大帧尺寸），强制 `is_field_large=true`，不依赖运行时探测。
  - `ScreenFxLayer.cpp:play`：fit 模式尺寸改用 `Texture(frame_node).get_dimensions()`（Texture.cpp:78-79 同款 nl::node→bitmap），不依赖 Animation 探测。
  - `ScreenFxLayer.cpp:draw`：fit scale 改 `min(1.0f, ...)` 只缩小不放大，小帧保持原尺寸。
- 部署 SHA `b418837f19acc219f65e8a0879f7976ffd466568f13a2bfc3510eb5f2e4dc092`。

## 二之三、全屏技能动画普查（用户"这类全屏技能动画一定要检查"）—— Round 4
- orange-wz 扫全部 33 个 screen/effect3/effect4 节点最大帧尺寸，发现**更多同类大帧**（此前方案B只处理 effect3/effect4，遗漏 screen 大帧）：
  - LARGE (>800×600)：0001020/10001020/20001020(1008×504)、12121052(1532×1100)、13121052(1296×848)、14121052(1448×848)、15121052(1108×696)、400021002(1868×1736)、400051021(1368×768)、1341502 effect3/effect4
  - 1×1/4×4占位帧（2001.img 4个 screen）：透明占位，保持原样（保持delay节奏）
  - ok（684~798宽）：400011027 等，design基准内
- 修复：`Skill.cpp` screen 分支改用 Texture 逐帧读真实尺寸（不与 Animation 构造期探测共享"读0"风险），大帧(>800×600)走 fit 自适应视口，小帧/占位帧零回归。
- 诊断：buff 修复加一次性 `diag::trace("[BuffDiag] ...")`，待真机重开读日志一锤定音确认 icon origin/dim（客户端当前未开）。
- 当前部署 SHA `3c2ccc97813a53fdbbebba4e1553e68ae016744dccf16943fc9c03c35a1d6d0a`（含以上全部 + 闪退修复 + FieldSkill 多分辨率）。

## 二之四、右下角漩涡的真正根因（用户点破"中心点"）—— Round 7
- 用户提示："全屏居中动画是不是没有考虑不同分辨率时释放位置不对？正常应该和相机中心点或客户端中心点"。
- 重新分析录屏(22-44)：漩涡固定屏幕右下角、**不跟随角色** → 说明它**已走 ScreenFxLayer**（屏幕空间），但**锚点补偿错了**，不是"没进 fit"。
- 真根因（行号级）：`ScreenFxLayer::draw` 用 `DrawArgument(viewport_center, scale)`，而 `get_rectangle = pos - origin`：
  - 400011027 帧 origin.x=341(=684/2，帧中心) → 中心落 viewport_center ✅
  - 1341502 effect3 帧**无origin(=0,0)** → 帧**左上角**落 viewport_center → 大帧向右下铺 → 右下角漩涡 ❌
  - fit 模式此前只改 scale，未补偿无origin帧锚点 → 修了也没用。
- 修正（本轮，待部署）：ScreenClip 增 `no_origin/ref_w/ref_h`；play 检测首有效帧 origin=(0,0) 标记；draw 时 `draw_pos = viewport_center - (ref*scale/2)`，使无origin大帧的**帧中心(含缩放)**落在视口中心；有origin帧零回归。
- 这正对应用户说的"应该和客户端中心点"——之前只是把左上角放了中心，现在把帧中心放中心。
- 多分辨率：scale 参与补偿计算，任意分辨率下帧中心都对齐视口中心。
- FxDiag/BuffDiag 真机诊断 trace 已加入（确认 fit 分支与 buff icon origin）。

## 二之五、中心点补偿公式修正（Round 8，最关键）—— 待部署
- 初版补偿 `pos = viewport_center - ref*scale/2` 经独立数学脚本验证**在多数分辨率下中心仍偏**（如1280×720偏13px），且有 origin 帧也偏——根因是 `get_rectangle` 的矩形 = `[scale*(pos-origin), scale*(pos-origin+dim)]`，中心 = `scale*(pos-origin+dim/2)`。
- **正确公式**（5种分辨率×有/无origin全验证通过）：
  `pos = ref_origin - ref_dim/2 + viewport/(2*scale)`
  令绘制中心精确等于视口中心(vw/2,vh/2)。该式对有origin(400011027 origin=342)与无origin(1341502 effect3=0)帧**统一适用**，任意分辨率精确居中。
- 代码：ScreenClip 存 `ref_origin/ref_w/ref_h/ref_set`；play 用 Texture 直读首有效帧；draw 按上式算 draw_pos（仅 fit 模式，普通 screen 零回归）。
- orange-wz 实证：1341502 effect3 全17帧、effect4 全7帧 origin 均为 None(0,0)，首帧判定可靠。
- **已部署**：并发会话修好 UIEquipInventory 中间态后重编译成功，SHA `22d4bacea1d59aae9b895a983dfe562accdae9de3eb4568df06563cdf8c9d811`（含 FxDiag+BuffDiag+精确中心修复），2秒回读一致。待真机验证"黑暗契约"右下角漩涡是否居中。
- **帧origin一致性验证(Round 9)**：orange-wz 逐帧查 1341502 effect3(17帧)、12121052 screen(43帧)、400021002 screen(31帧)、400051021 screen(15帧)，**全部 uniq_origins=1（全None=0,0）**——首帧判定完全可靠，无帧间origin漂移风险。静态层面实现已完备，仅剩真机确认。
- 多分辨率（1688×942 录屏视口）：1341502 effect3 1168×808 → scale=min(1.0,1688/1168,942/808)=1.0? 实际 min(vw/w=1.445, vh/h=1.166, 1.0)=1.0 → 1168×808 居中完整（<=视口）。800×600视口 → scale=min(800/1168,600/808)=0.685 → 800×554 完整。全部不溢出。

## 一、buff图标/阴影错位 —— 已修复部署 ✅
- 根因：`BuffIcon::draw`(UIBuffList.cpp:69-72) 的 cover 用硬编码 `(1,-31)`，只在 icon origin=(0,32)/32×32 时成立；origin 不同则阴影错位。
- 修复：改用 `icon.get_origin()/get_dimensions()`(Texture.h:52-53) 计算 icon 实际绘制矩形，cover 按真实尺寸居中贴合。
- 部署 live exe SHA `1db5d3769d80e903709fcc9169b874ae4205785f4a418267a795fbaffa4b7132`。

## 二、黑暗灵气(400011047/054)特效取证 —— 根因定位

### 关键澄清
- 用户说的"黑暗契约"= **400011047 黑暗灵气**（String.wz Skill.img.xml:19212 desc 明确"强化黑暗契约..."）。
- 脚本 FIFTH_JOB_SKILLS[132] 含 400011047 + 400011054 两个"黑暗灵气"节点。

### 资源比对（live vs 282权威源）—— 完全一致，不是导入错
| 节点 | live | 282源(_Canvas_072) |
|---|---|---|
| 400011047 effect | 12帧 300×224~416×244 无origin | 12帧 同尺寸 无origin |
| 400011047 effect0 | 376×284~432×316 无origin | 同 |
| 400011047 repeat | 12帧 208×204 无origin | 同 |
| 400011054 effect | 12帧 112×44~160×300 无origin | 同 |
- 结论：**资源100%一致**，问题在播放机制，不在素材。

### 本端播放链（简化版，高版本语义缺）
- `Skill.cpp:95` effect0存在→MultiUseEffect；`:270` repeat→ExtraNodeUseEffect（取repeat/0单帧）
- `Char::show_attack_effect`(Char.cpp:290-305) 以**角色脚点 absp** 为锚点播放
- `end`/`end0`/`SecondAtom`/`actionList` **完全未消费**
- desc 明确这是**开关型持续技能**："再次使用技能后立即结束"，高版本语义 = effect(开始)→repeat(循环持续)→end(结束)
- 本端 = 施放时一次性/循环播放 effect+repeat，以脚点锚点 → 视频11.5s紫色球形特效罩在角色脚部/身上，缺"环绕角色中心"和"再次使用结束"

### 为什么不能直接改（禁臆造）—— 补充 IDA 深挖（Round 2）
- IDA 282(13339) 反编译：
  - `sub_1456D69F0` 引用 `Skill/%03d.img/skill/%07d/effectStart/effectEnd/effectStart0/effectEnd0`，是**特定技能(13001/13500)的持续特效状态机**——但本资源 400011047 **无 effectStart/End 节点**，该状态机不适用于本技能（差点误用，已排除）。
  - `sub_14543CD60`（0xba2c 大函数）引用 `Skill/%03d.img/skill/%07d/effect/%d` 与 `effect0/%d`——是这类技能 effect 的权威播放器，但函数过大，其传入的锚点偏移未能从静态反编译中直接确定。
  - `sub_1433BA3F0`(FieldSkill) 传 a6=-40 y偏移，证明高版本播放器确实靠参数锚点，非帧origin。
- 本端 `BodyDrawInfo::get_body_position(stance,frame)`(BodyDrawInfo.h:117) 可给角色 navel 中心，但 CharLook 未暴露，取用需多类改动；且具体"角色中心相对 absp 的偏移"在 IDA 中无直接常数证据。
- 结论：根因（脚点锚点 vs 播放器锚点）已定位；但**精确锚点值无权威证据**，拍脑袋填 -40/-60 = 随意适配，违反门禁。需用户提供该技能在参考端的正确表现描述/截图，或接受一个明确标注为"近似"的修复选项。

### 待用户确认（决策点）
"黑暗契约特效不对"具体指：
1. 位置不对（应环绕角色中心，现偏脚部）？
2. 形态不对（应暗黑雾气/地毯，现球罩）？
3. 缺持续/结束（应toggle循环，现一次性）？
4. 或有参考端正确截图可比？

确认后可精准修复：①中心锚点（需IDA取证偏移）或②effect→repeat→end状态机（服务端+客户端）或③形态调整。

## 三、诚实边界
- buff修复已部署未真机复测。
- 黑暗灵气特效根因=简化版播放机制（多端资源一致佐证），精确修复方向待用户确认，未改代码（避免臆造）。

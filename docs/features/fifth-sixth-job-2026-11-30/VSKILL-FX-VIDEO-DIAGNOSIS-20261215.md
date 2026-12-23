# 6转技能释放特效视频诊断 + 黑暗之矛闪退修复（2026-12-15 晚）

> 用户反馈两份证据：①1号角色用"黑暗之矛"(400011004)客户端闪退；②6转技能视频 `XiaoYe_2026-12-15_20-44-57.mp4`，问"特效对吗/会卡一下/第二个技能右下角动画不对"。
> 本轮基于 Windows 事件日志（崩溃偏移）+ PDB 符号解析 + 视频抽帧 + orange-wz 节点实证，给出行号级结论。

## 一、黑暗之矛闪退 —— 已定位并修复（已部署）

### 崩溃证据（硬证据链）
- Windows Application 事件日志：20:32:22，MapleStory.exe，`0xc0000005`（访问违例），**故障偏移 `0xbdde4`**。
- 用 PDB（`build-ench-flow-fix-20261215/MapleStory.pdb`，与live exe SHA一致）解析 `0xbdde4` → `ms::Animation::update + 0x44` → **`Graphics/Animation.cpp:362`**（`opacity += framedata.opcstep(timestep)`）。
- `Animation::get_frame()`（Animation.cpp:613-616）直接 `frames[frame.get()]`，**无边界检查**；0帧/越界 Animation 进播放链 → 野指针 → 0xc0000005。
- `Char::show_attack_effect`（Char.cpp:290-306）与 `EffectLayer::add/update`（EffectLayer.h:38/70-81）都没有空帧守卫，0帧 Animation 入列必崩。

### 修复（已部署）
- `Graphics/Animation.cpp`：`draw`/`update`/`get_frame` 三处加 `frames.empty()` 与帧下标越界守卫（空帧返回/判完成/静态安全帧）。
- 隔离构建 EXITCODE=0，部署 live exe SHA `9a6f50758c1951e551448f98bfd2679bd908ed4a33196dd4e76c7616a73f59ec`（备份 `MapleStory.bak-pre-animcrashfix-20261215.exe`）。
- 零回归：正常动画（frames非空且下标合法）行为完全不变。
- 注：闪退前备份与当前 40001.img 的 400011004 节点完全一致（逐节点对比），**排除本轮资源导入破坏**，是引擎健壮性缺陷被该技能触发。

## 二、6转技能特效视频诊断（抽帧实证）

### 视频事实（11.84s/60fps，每0.4s抽帧）
- 第一个技能（约3.6-4.8s）：技能栏"灭世永恒之枪"1341500（H1），满屏粉色伤害数字 + 紫粉色大范围特效，特效在角色周围。**伤害闭环正常**（阶段1 common修复生效）。
- 第二个技能（约8.0s）：技能栏"黑暗献祭"1341502（H2），点击后**屏幕右下角出现一个约1/4屏幕的深蓝色旋转大漩涡**，角色身上是蓝色星芒。
- "卡一下"：释放瞬间超大 DXT5 帧首次解码/上传造成。

### 根因（行号级 + 资源实证）
- 1341502 的 `effect3`（17帧，最大1168×808）、`effect4`（7帧，808×424等）在 **282源包与live均无 origin 节点**（orange-wz 逐帧对比：origin=None，不是导入丢失）。
- 高版本语义：这些大帧是**屏幕空间场地技演出**（IDA 282 `FieldSkill.img/.../screen`，FULLSCREEN-FX-PLAN 已证），由独立播放器按视口中心定位。
- 本端实现：`Skill.cpp:279-286` 把 effect3/effect4 走 `VSkillUseEffect(skillid, node_name)` → `SkillUseEffect.cpp:246-255 VSkillUseEffect::apply` → `target.show_attack_effect(animation,z)` → **以角色脚底为锚点**（Char.cpp:305 `effects.add(toshow, DrawArgument(facing_right), z, 1.0f)`，drawbelow/drawabove 用角色 absp）。
- 大帧左上角贴角色脚点 → 向右下铺开 → 屏幕右下角大漩涡。**这就是历史记录 `往事廊-28#5` 的同源现象**。

### 结论（回答用户三问）
1. **特效对吗？** 伤害数字/命中特效对；但1341502的 effect3/effect4 大帧定位**不对**（角色锚点，应为屏幕空间）。
2. **会卡一下？** 会，超大帧首帧解码/上传所致（非逻辑错误，属表现优化范畴）。
3. **右下角动画不对？** 确认不对，根因如上。

## 三、修复方案（待用户拍板）

### 方案A（推荐，最小且对齐高版本）
- 对无 origin 的超大帧（如1341502 effect3/effect4）走**屏幕空间层**（复用已有 `ScreenFxLayer`，Stage.cpp:356 绘制），居中定位而非角色脚底锚点。
- 判定规则：节点名 in {screen, effect3, effect4} 且帧无 origin 且尺寸 > 视口半宽 → ScreenFxLayer。
- 需验证：1341500/400011027 等已有 screen 走 ScreenFxLayer 的路径不受影响；小 effect3 帧不误伤。

### 方案B（治本，较大）
- 完整实现 FieldSkill 场地技播放器（IDA sub_1433BA3F0 的 screen/screen0/repeat 语义），所有高版本 screen 类演出统一接入。

### 卡顿优化（可选）
- 大帧预解码缓存 / 降帧规格；需先确认卡顿是否真来自解码（可用 diag 计时，不在本轮）。

## 四、诚实边界
- 闪退修复只做了编译+部署，**未真机复测**（需用户重开客户端确认不闪退）。
- 视频诊断基于抽帧静态分析，未抓运行时日志；卡顿归因是合理推断，未做计时实证。
- 6转特效修复方案未实施，待用户确认方案A/B。

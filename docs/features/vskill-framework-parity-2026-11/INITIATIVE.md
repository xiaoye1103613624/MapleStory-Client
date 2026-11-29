# VSkill 效果框架对齐 197 — 立项（2026-11-25）

> 用户拍板选项 1：立项做，不是放弃。本文件为立项记录，实现尚未开始。

## 目标
把 s9 技能效果框架整体对齐 197，以承接 VSkill.java（3726 行 / 448 case / 336 个 V 技能 ID）。

## 取证结论（eval-vskill，只读取证）
- `VSkill.java:28` `extends MapleSkillEffect`，11 个覆写方法（:34/:39/:1062/:1093/:1510/:1526/:2839/:2900/:3372/:3514/:3674）。
- 唯一实例化点 `MapleSkillHandler.java:141-142`（`if SkillConstants.isVSkill(jobid) return VSkill.getInstance()`）；其余全靠基类多态调用散布在 MapleStatEffect/PlayerHandler/MapleCharacter 等 8+ 处。
- s9 缺少 VSkill 依赖的全部底座类型：`MapleStatInfo`、`MapleBuffStat` indie* 系列、`ForceAtomInfo/Attack`、`MapleSecondAtom`、`ExtraSkill`、`AttackSpecialInfo`、`IMapleSkillEffect/MapleSkillEffect` 策略层。
- s9 `StatEffect.java` 2010 行，statups 为 `List<Pair<BuffStat,Integer>>` 硬编码，**无 hook 插入点**；197 `MapleStatEffect` 5119 行，含 `getMapleSkillEffect()`(:3971)/`getSkillEffect()`(:4210) 分发。
- 192 UI 侧 VMatrixUI.img 存在（UI_008.wz，已导入 live），但资源存在 ≠ 协议闭环。

## 最小改动面（保守估计）
1. 新建 `IMapleSkillEffect`/`MapleSkillEffect` 策略层 + MapleSkillHandler 分发。
2. 改 `StatEffect`：引入 info EnumMap 模型 + loadBuffStatups hook；改 SkillFactory/Skill（加 isVSkill）。
3. 扩充 `BuffStat` 覆盖 VSkill 引用的 indie* 状态。
4. 新建 ForceAtom/SecondAtom 数据结构 + packet factory + opcode。
5. 补全 VCoreService/VCoreHandler 的 8 个 TODO 并接 DB（当前为进程内缓存 + 占位公式）。
6. 改 PlayerHandler/MapleCharacter/PlayerSkillHandler/SkillEffectHandler 调用链。

## 风险 / 验收预算
- 跨 5+ 核心类，实质重写效果引擎；`StatEffect` 全职业共用，hook 偏差波及所有既有技能/buff/伤害链路。
- 448 个 case 无法静态审查穷尽；需真机 V 矩阵 UI + 9 位技能发包 + ForceAtom/SecondAtom 视觉/伤害同时正确。
- 需明确真机回归预算（全职业冒烟）后再排期实现。

## 状态
立项记录完成，未改任何代码。goal 中 VSkill 已从"阻塞"改为独立立项，不纳入上一批 12 系统闭环目标。

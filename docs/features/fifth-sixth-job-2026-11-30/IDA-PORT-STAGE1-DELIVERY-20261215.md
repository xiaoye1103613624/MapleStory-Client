# 5/6转技能 IDA 取证移植 · 阶段1 交付（2026-12-15）

> 用户要求：①6转技能残缺（有动画无伤害/无专属动作）修复；②"都做，按IDA的来"。
> 经 IDA 取证 + 资源可行性调查 + 用户确认，采用**按证据分阶段**：本轮交付确定能闭环的部分（6转common伤害），avatarAction/ForceAtom 因资源/协议约束另立后续轮（附完整设计）。
> **真机未验**。所有结论为源码/IDA/orange-wz 节点实证。

---

## 一、本轮已完成（已部署 live）

### 1.1 6转30技能补 common 伤害公式 —— 解决"打不死怪"
- **根因**（上轮已定位）：live 6转 img 只有 icon/hit，无 common → 客户端 `SkillData.cpp:198 common_formulas=false` → `:245` common→Stats 合成跳过 → `get_stats()` 全0 → `Skill.cpp:502 hitcount=0` → `Mob.cpp:1175 DamageLines(0)` → 上报0段 → 服务端 `AbstractDealDamageHandler.java:1144-1146` 无伤害结算 → 怪不掉血。
- **修复**：用 orange-wz `mutate_nodes` 给 15个img×2技能=30个6转技能注入 common 子树（字段：maxLevel/damage/attackCount/mobCount/mpCon/cooltime + 有的 time/x/y + lt/rb VECTOR），数据源=服务端282权威XML（`wz/Skill.wz/<前缀>.img.xml`，30/30 REAL，本轮重新解析实证）。
- **安全流**（AGENTS.md §3.1）：live只读复制→staging→load_files(GMS 128B key TSPHKw==)→mutate_nodes→save_as异路径out_{id}.img→unload_all→关客户端→备份live→原子替换。
- **验证**：staging 30/30 + 部署后 live 30/30 均含 common(damage/attackCount/mobCount/maxLevel) + hit零回归。
- **产物**：15个live img 更新时间 2026-12-15 14:05；备份 `Data/Skill/_bak_6th_common_20261215_140532/`。
- **live exe SHA 未变**：`0ac8cbab9279a4ec9e7d4abff3719a0c48144d5e735366b59136359ab221b264`（本轮纯资源改动，无C++编译）。
- 客户端运行时读 `Skill.wz`（`Util/WzRuntime.cpp:766 nx::Skill=add_file("Skill.wz")`），补 img 即生效，无需重建 nx。

### 1.2 注入字段样例（权威值，逐技能见备份脚本输出）
- 1141500: damage=232+8*x/AC14/mob15/mpCon1200/cooltime360，lt(-1200,-800)/rb(1200,800)
- 1341500: damage=600+20*x/AC6；1341502: damage=605+117*x/AC12
- 5341500: damage=960+32*x/AC4；5341502: damage=830+166*x/AC10
- 全部30个 damage/attackCount 非空，符合 `SkillData.cpp:372-377 is_attack` 判定（damage>0&&attackcount>0→攻击技）。

---

## 二、IDA 取证结论（282客户端 13339 = 282MapleStory.exe.i64）

| 机制 | IDA证据（地址级） | 本端现状 | 结论 |
|---|---|---|---|
| 6转动作串 | `6thSpiritCaliber`@0x1481fdeb0、`6thDeadSpace`@0x1481fd108，xref→sub_140876720，经 sub_1408A9AC0 注册到全局表 qword_149BB5410 | Stance.cpp:101-139仅083经典36动作 | **独立avatarAction系统，本端零基础** |
| avatarAction资源 | `Skill/%03d.img/skill/%07d/avatarAction`@0x1487fba78，xref→sub_146097680(0x793字节)、sub_146097E20(0x3e8字节) | 无 | 复杂动画状态系统 |
| screen演出 | `Skill/{:03d}.img/skill/{:07d}/screen`@0x14185ab30（7位id，本端一致），v7==5走screen2 | 本端 ScreenFxLayer 已实现(ScreenFxLayer.cpp:27-109) | **本端screen已落地** |
| FieldSkill screen | `Skill/FieldSkill.img/%d/level/%d/screen[/repeat]`→sub_1433BA3F0 | 无 | 高版本场地技，独立播放器 |
| ForceAtom | `SID_CMD2_FORCEATOM*`@0x14831ee40~0x14831f0e0，`Etc/ForceAtomInfo.img`@0x14820ae70 | 无 | **服务端包+客户端渲染双端协议** |

### 资源可得性调查
- 282源包定位：`E:\download\TMS282.5\282\Data\Skill\_Canvas`（126分卷，_Canvas_005.wz 含114.img）。
- probe：282 `_Canvas_005.wz/114.img/skill/1141500` 子节点仅 icon/hit，**无 avatarAction 命名节点**；全分卷 `search_node(avatarAction)` 空 → 6th动作帧是**外链Canvas**（img内为引用，非独立节点），直接提取路径不明。
- 结论：avatarAction 完整移植需解决外链Canvas帧提取 + 整套动画子系统落地，非单点可实现；ForceAtom 需服务端发包+客户端渲染双端。按用户确认留后续轮。

---

## 三、后续轮实施设计（avatarAction / ForceAtom / FieldSkill）

### 3.1 avatarAction 动画子系统（阶段2）
1. **资源提取**：对282 `_Canvas_00N.wz` 用 orange-wz `get_node_tree_json` 展开6转技能全部子节点，定位 avatarAction 外链CANVAS的真实帧数据（可能需 `export` 工具导出Canvas），pixel级重编码为083 CANVAS（仿 `tools/_xy_test_temp/h2_impl/import_one_h2.py`），batch_convert_key(LATEST→GMS,verify)。
2. **引擎子系统**：新增 `Character/Look/SkillActionAnim`（仿 CharLook::set_action 的 action 播放机制，Character/Look/CharLook.cpp:645-668），支持 avatarAction 多段（pre/loop/end，IDA sub_146097E20 的多层资源管理语义）。
3. **action注入**：6转img补 `action` LIST（含"0"=6th动作串，对齐5转 action 结构），如1141500=6thSpiritCaliber、1341500=6thDeadSpace（XML权威）。
4. **接线**：Skill::apply_actions(Skill.cpp:177-212) 对6转专属动作串走 SkillActionAnim 而非 RegularAction。
5. **验证**：逐帧probe + 真机施放动作。

### 3.2 ForceAtom 协议+渲染（阶段3）
1. 服务端：s9增加 FORCEATOM opcode 发包（参考197 ForcePacket），按6转技能数据生成 atom 参数。
2. 客户端：Net/PacketSwitch.cpp 注册 FORCEATOM handler，新增 ForceAtomLayer 渲染（仿 ScreenFxLayer），资源 `Effect/CharacterEff.img/forceAtom/<id>`。
3. 真机抓包核对字段布局。

### 3.3 FieldSkill / AreaAttack（阶段4）
- 按 IDA sub_1433BA3F0 的 screen/screen0/repeat 语义扩展 ScreenFxLayer 支持 repeat；AreaAttack 命中区按282 common lt/rb（已注入本端）生效。

---

## 四、未决项 / 诚实边界

1. **真机未验**：本轮所有验证为 orange-wz 节点 + 源码 static；30技能"能击杀"是链路推演（客户端上报伤害→服务端采信），需用户真机点测确认（重点：伤害数字、怪掉血、各职业技能、532火炮入口）。
2. **512/522 中文注释矛盾**：脚本 `快速转职.js:332-333` 注"512冲锋队长/522船长"，服务端常量 `Buccaneer.java`(512xxxx=冲锋队长)/`Corsair.java`(522xxxx=船长) 支持该注释；但 `H2-TSV-DELIVERY.md:29-30` 写"5141507船长/5241503冲锋队长"（按动作名推测，可能反）。两者冲突，且注释不影响功能——**本轮未改**，待用权威中文String真机确认。技能ID映射本身（512→514xxx、522→524xxx）经282 TSV验证正确。
3. **5转332/532缺失**：脚本FIFTH_JOB_SKILLS无332(狂狼)/532(火炮)键，本端197无权威V技能ID表，按禁臆造未补；532靠六转H1特判(快速转职.js:381-385)绕过。是否补需权威ID源。
4. **action/ForceAtom/FieldSkill 本轮未实现代码**（仅设计），按用户确认分阶段。
5. live资源改动前已备份，异常可原子回滚；exe未改无需回滚。

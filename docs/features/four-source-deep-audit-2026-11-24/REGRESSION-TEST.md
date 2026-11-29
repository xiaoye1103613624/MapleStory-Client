# 四源深核 · 回归测试文档（用户执行）

> 简单功能（CD 遮罩、协议矩阵、注释、Animation API）本轮已代码级修复 + 构建 + 部署，见 README。
> 本文件收录**复杂功能 / 需裁决 / 需真机手感**项，代码侧已完成取证与方法定案，交用户在 s9+MySQL 环境回归或拍板。
> 纪律：截图证据**先确认来源端**（当前端修复后 vs 参考端正确客户端），拿不准不采信、拿不准就问。live exe 测试前实时核对 SHA（登录器会回滚）。

## 测试环境

| 项 | 值 |
| --- | --- |
| 客户端 | `E:\MXD\BeiDou-Client-xy\MapleStory.exe`，当前 16:22:34 / SHA `CEC0F39A…595014A3B`（含本轮代码修复；测试前重新核对） |
| 服务端 | BeiDou-Server_s9（:8484）+ MySQL |
| 登录 | `Settings login.auto=true` + 账号 admin/admin（如环境保留） |
| 进程占用 | 直接杀 `MapleStory.exe` 后重新部署（用户 2026-11-24 授权） |

## A. 已修复简单功能（本轮已部署，快速回归确认）

| # | 功能 | 前置 | 操作 | 预期 | 结果 |
|---|---|---|---|---|---|
| A1 | 快捷格技能 CD 遮罩（D2） | 学带 CD 技能并绑到快捷格 | 施放→观察该格 | 剩余越多黑罩越高、随 CD 递减而缩短（remain/total 精确比例），不再整格纯黑 | ☐ |
| A2 | 协议矩阵门禁（P2-1） | — | `python tools/gen_opcode_matrix.py --check` | GATE OK、MATCHED_NO_HANDLER=0 | ☐（已静态验证） |

## B. 复杂功能（需裁决或真机观感，代码未改）

| # | 功能/缺口 | 证据（三端 IDA + IMG + MinMS） | 修复方案（已定案） | 需你确认 | 结果 |
|---|---|---|---|---|---|
| B1 | 赠礼静默失败（P1，D3） | `UICashShop.cpp:940/1145` 写死 birthday=0+msg=""；s9 `CashOperationHandler.java:201 message.isEmpty()` return、`:205 checkBirthday` 要求等于账号注册生日（`Client.java:902`），s9 不下发生日 | 客户端无法构造合法 birthday → 需服务端协作（免生日礼物路径）或接生日输入 UI；msg 填非空默认（`cashshop.gift_default_msg`） | **方向裁决**：改服务端 / 加生日输入 / 保持不做 | ☐ |
| B2 | keydown 蓄力状态机（P1，R1-4/技能域点1） | 083 `OnKey@0x94c856` keyup→`OnKeyDownSkillEnd@0x95bedf`(charge clamp 30..上限)；s9 charge 字段在位（`AbstractDealDamageHandler:710-714` 九技能）；MinMS `Stage.cpp:1665-1682`/`Combat.cpp:1294-1360` 完整蓝本；本端 `Attack.h:135 charge=0` 零赋值 | 移植 keydown 结构，down→start/up→stop，stop 写 Attack::charge，蓄力条复用 DrawKeyDownBar；不碰 opcode | **是否立项**（中等功能） | ☐ |
| B3 | special→fall 雨滴落点（P1，R3-1） | orange-wz 实证 `skill/13111000/special` x=85/y=230/fall=150/start=0/interval=90/count=8/duration=500；Angel `sub_442BDF@0x442bdf` 矩形随机+位移；MinMS 默认值 150/90/500 与 live 实值一致；本端 `Skill.cpp:186-208` 降级原地动画 | 补 SpecialFallUseEffect：按 count 循环，delay=start+i*interval，start_offset 在 ±x/±y 取点，fall_delta=(0,fall)，走 `Char::show_falling_effect` | **是否立项**（逐技能观感需真机） | ☐ |
| B4 | MemoryGame 小游戏（P1，翻案） | orange-wz 实测 live `UIWindow2.img/Minigame/MemoryGame`+`Minigame2/MemoryGame` 在位（isError:false）；192 IDA `0x244ee40~0x244f174` 8 处字符串；本端 `UIMinigame.cpp:24-132` shell 空体、发包 `PlayerInteractionPackets.h:135` 已在 | FOURSOURCE C 类"真缺"结论需改；按 UIWindow2.img/Minigame2/MemoryGame 接 UI 渲染 | **是否立项**（能力接线） | ☐ |
| B5 | NPC 头顶"可交"态（P1，翻案） | 083 `CNpc::SetQuestList@0x6d1779`→CheckCompleteDemand→state2；MinMS `QuestNpcMarkers.cpp:631-681` 纯客户端读 Check.img 判定，**不需服务端下发**（推翻旧结论）；本端 `Npc.cpp:241-269` 只 0/1/2 三态 | 移植 MinMS resolve；⚠️编号坑：本端 kind 直当资源号、MinMS kind→资源号差 1，须先 IMG/真机确认 QuestIcon 0/1/2 语义 | **是否立项 + 图标语义确认** | ☐ |
| B6 | BossHP 定制头像（P2，A7 前提翻案） | 原生是场景类硬编码（仅 9700036/9500401），非 mobid 选图；192 `CField_PartyRaidBoss::Init@0x96e650` 无 mobid 分支；live 仅 9700036 有图（9500401 真缺） | 仅当 mobid∈{9700036,9500401} 叠加头像；s9 是否下发这两 Boss 未证 | **落地价值裁决** | ☐ |
| B7 | 背包扩展/收起钮（P1，D-1 版本分叉） | Angel `CUIItem::OnChildNotify@0x81d01f` 0x7D5/7D6 是 tip；095 `OnButtonClicked@0x7CC4F0` 是真实 Toggle 钮；本端按 v83 只留文案 | 锁 v83 保持现状+文档注明分叉；锁高版本则补两钮（0x7D7 需 s9 MigrateToShop） | **目标版本裁决** | ☐ |
| B8 | KeyConfig 首开居中（P2，D-2） | 本端 `UIKeyConfig.cpp:70` ctor 未进 center_if_position_unset，默认 (144,144)；多分辨率文档记"KeyConfig 故意不动"（并行冲突排除）；无历史有意决策证据 | ctor 加 center_if_position_unset 一行；但与多分辨率"故意不动"约定冲突 | **是否解除该约定** | ☐ |
| B9 | 攻击模型取向（P2，R1-3） | 本端轮询式 `Stage.cpp:420` 连续按住连续攻击；MinMS 沿触发+repeat 特例 `Stage.cpp:1633-1661`；三端 OnKey keydown 分派一致，但 keyup→攻击具体映射未命名 | 两套等价模型，是否改需真机手感 | **取向裁决** | ☐ |

## C. 资源真缺（不可代码修，需补源或保持预留）

| 资源 | 三端复核 | 状态 |
|---|---|---|
| `Mob/SpecialEff.img` | live/095/192 文件名层皆无 | 真缺，播放点预留 `Mob.cpp:224-230` |
| `receiver` 特效 | live 92 img/095 117/192 319 全 0 | 真缺，不造资源 |
| `MatchCard` | live UIWindow2.img 无 MatchCard 节点；192 IDA 只命中 MemoryGame 未命中 MatchCard | unresolved，需 192 客户端同 key 直读定案 |

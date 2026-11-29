# 域5 怪物/NPC/掉落/手册 · 四源审计（2026-11-24）

> agent audit-mobnpc 只读审计；三端 IDA health=ok，orange-wz 128B key 内容层真解析成功（dualMobGauge/Mob/9700036=CANVAS_PROPERTY，无历史 IMG 解析失败）。未改文件/未编译/未真机。端口以 health 为准 13337=Angel v83（drop-angel README:22「13339=Angel」过期）。

## 翻案级结论（推翻 FOURSOURCE/MINMS-RECALIBRATION 旧判断）

### NPC 头顶"可交"态 state2 — P1 可修，且不需服务端下发
- 当前端 `Npc.cpp:241-269`：`quest_mark_kind=inprogress?2:(available?1:0)`，资源 `QuestIcon/<kind>/0`；`QuestLog.cpp:72-90` 只有 get_progress 字符串，无可交布尔。`QuestHandlers.cpp:60-143` mode 只 6/7/8/A/F，无可交下发位。
- 三端：v83 `CNpc::SetQuestList@0x6d1779`→`CheckCompleteDemand@0x6d185b`→`*(this+54)=2`(@0x6d18e7，可交)/=0 可接/=1 进行中/=3 无；095 @0x671980 同构；192 @0xdc08b0 同构。
- **MinMS 蓝本推翻"需服务端下发"**：`QuestNpcMarkers.h:19-25` enum COMPLETE=3/AVAILABLE=1/IN_PROGRESS=2；`.cpp:631-681 resolve()` 用 `end_by_npc` 索引→`quest/Check.img/qid/1`→`meets_complete_requirements()`(quest/item/mob 条件全客户端读)→raise(COMPLETE)，优先级 COMPLETE>AVAILABLE>IN_PROGRESS。**全链路不依赖服务端新字段**。
- live orange-wz：`UIWindow.img/QuestIcon` 子节点 0,1,2,3,4,5... 在位。
- ⚠️ 编号坑：当前端 kind 直当资源号（`:263 std::to_string(kind)`），MinMS kind→资源号差 1（AVAILABLE=1→QuestIcon/0、IN_PROGRESS=2→/1、COMPLETE=3→/2）。当前 kind=2 画的是 QuestIcon/2（原生语义"可交"图）→潜在错位。落地前须 IMG/真机确认 0/1/2 三图语义再定映射，否则制造新 bug。
- 修法：移植 MinMS `end_by_npc`+`meets_complete_requirements`+`resolve::raise` 到 Npc.cpp:241-259；先解编号坑。**属中等功能，需真机观感，进回归文档**。

### A7 BossHP 定制血条 — P2，前提错（不是 mobid 选图，是场景类硬编码）
- 原生反证不存在"按 mobid 选头像"：每个特殊 Field 类 Init 硬编码一个头像节点，全场仅 2 个：9700036(PartyRaidBoss)、9500401(HuntingAdballoon)。
- 三端：字符串 v83 `Mob/9700036`@0xaf4fbc；095 双节点；192 双节点。xref 唯一引用 v83 `CField_PartyRaidBoss::Init@0x56c9b7`、095 @0x55d270 + `CField_HuntingAdballoon::Init@0x552da0`、192 @0x96e650（反编译 @0x96ebbf 明写 `UI/UIWindow.img/DualMobGauge/Mob/9700036`→CreateLayer(-400,62,800×100)，全函数无 mobid 分支）。
- 当前端 `UIBossHP.cpp:33-59` 只读通用底衬，`:82 set_hp` 收 oid；收包 `TestingHandlers.cpp:127-147` mode=5 读 oid+cur+max+tag+tagbg 无 mobid。
- live orange-wz：`DualMobGauge/Mob` 子节点**只有 9700036**（9500401 live 真缺）。
- 判定：P2 低优先；技术上可 oid→mobid（`Stage::get_mobs()`+`Mob.h:124` mobid），但仅当 mobid∈{9700036,9500401} 叠加对应头像，其余回落通用。阻塞：s9 是否下发这两个 Boss 未证 + 9500401 live 缺资源→需真机裁决。不盲目做。

## closed（勿重报）
- A5 手册右键：FOURSOURCE 结论成立。192 `CUIContextMenu::OnButtonClicked@0x1488220` 只设 m_nResult 无发包；真发包 `CUIMonsterBook::SetBookCover@0x148e700`（唯一 COutPacket(204)+Encode4(cardid)，当前封面发 0）。当前端 `UIMonsterBook.cpp:677-698 rightclick()`+`MonsterBookSetCoverPacket` 语义一致。原生 opcode 204 vs s9 57 属版本分叉，按 s9 优先不改。
- A7 通用血条帧：多 oid 叠画+通用 DualMobGauge 已实现正确（`UIBossHP.cpp:24-150`）。
- 掉落语义：v83 `CDropPool::TryPickUpDrop@0x50463c` 有归属期/3s 时间窗/owner 判定，但 s9 `ItemPickupHandler` 服务端权威裁决（距离+AutobanFactory），当前端 `Drop.h:72-74` 存字段不消费、纯几何拾取=`is_pickable()` 只判 state!=PICKEDUP&&active，属正确分层，不补判定。金币四档对齐已闭环。

## unresolved
1. A7 定制头像落地价值（s9 下发哪些 Boss 未证 + 9500401 live 缺资源）。
2. NPC state2 图标编号映射（kind 与资源号差 1，须 IMG/真机确认 0/1/2 语义）。
3. 掉落归属期双端观感（真机）。

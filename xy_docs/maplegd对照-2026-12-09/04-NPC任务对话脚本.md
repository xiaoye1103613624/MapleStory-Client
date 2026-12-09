# 04 · NPC / 任务 / 对话 / 脚本

## 取证口径

- A端纯客户端任务权威在 BeiDou 服务端（已查证，非"A无"）：`Quest.java:90` 定义 startReqs/completeReqs/startActs/completeActs，`Quest.java:150-219` 从 Check.img/Act.img 装载，`QuestScriptManager.java:52-128` 用 JS 引擎驱动 quest 脚本；脚本目录 `scripts/quest/`(295个.js)、`scripts/npc/`(717)、`scripts-zh-CN/npc/`(1634)。客户端侧仅做记录缓存+UI+占位符渲染。
- B端对标 Classic World（CW v83），全栈 GDScript，`docs/todo-dialogue.md:8` 明确记「174 stand-in lines across 54 script files (scanned 2026-12-01)」，以红色 `[TODO_DIALOG]` 标注（`:37`，`NpcScript.todo()` 见 `server/npc_script.gd`）。客观陈述：B端大量台词是占位，非 CW 原文。
- 参考结论：`xy_docs/083覆盖审计-2026-12-07/完整清单.md:10,24-26` — 本端 NPC对话框「083完整、无功能偏差、已对齐」。

| 子功能 | A端实现(文件:行号) | B端实现(文件:行号) | 差异分类 | 说明 |
|---|---|---|---|---|
| 任务记录状态机 | `Character/QuestLog.cpp:22-52`(add/set/remove started/completed)、`:54-62`(is_started/is_completed)、`:72-90`(get_progress/completion_time)；h:47-49 双map | `quest/quest_records.gd:8-12`(NOT_STARTED/STARTED/COMPLETED)、`:15-19`(started/completed/ex三字典)、`:22-42`(get_state/apply)、`:46-48`(get_mob_count) | 两端都有-行为相近 | A端 started=`map<qid,progress串>`/completed=`map<qid,时间戳>`；B端加 quest-ex 记录，状态多 NOT_STARTED 显式态，mob计数按3位切分 |
| 任务数据/奖励元数据 | `Data/QuestData.h:27-62`(name/summary/min-max level/npc/end_npc/area/jobs/prequests/chain)、`:53 meets_requirements`、`:59 meets_completion`、`:62 list_available` | `quest/quest_checks.gd:58-80 Context`、`:115 check_start`；`server/server_quests.gd:16-33 make_context`、`:99-` Act/0 奖励(EXP/mesos/item/skill)；`quest_item_needs.gd:15-32` | 两端都有-行为相近 | A端客户端只读 String/Check.img 做需求判断(不裁决)，B端 check_start/check_complete 返回首失败码(4/3/5/9/19… `quest_checks.gd:11-53`)并双端运行；权威都在服务端 |
| 任务权威/条件检查 | BeiDou `Quest.java:107-110` reqs/acts、`:150-219` 装载；`QuestScriptManager.java:61-128` | `server/server_quests.gd:71-89 handle`(START/COMPLETE/START_SCRIPT/END_SCRIPT/FAIL_SCRIPT/FORFEIT)、`quest_checks.gd:115-` | 两端都有-行为不同 | A端权威=Java WZ驱动(QuestActionManager)，B端=纯GDScript+JSON/QuestData，B端额外含 citizenship/journal/recurring 池判定(`quest_checks.gd:83-110`)，版本目标不同 |
| NPC对话框渲染 | `IO/UITypes/UINpcTalk.cpp:84-164`构造(UtilDlgEx t/c/s/bar+按钮)、`:166-` draw；`Net/Handlers/NpcInteractionHandlers.cpp:41-` OnScriptMessage 13路分派 | `ui/npc_dialog.gd:1-27`(CUtilDlgEx style0，340px宽/滚动/按钮布局)、`:28-100` 类结构；`field/quest_dialogs.gd:48-87` 任务菜单 | 两端都有-行为相近 | 083审计认定本端已对齐(`完整清单.md:26`)；B端按 CW RE 复刻且承认对话协议自研(`known-differences.md:333-337`) |
| 占位符引擎 #c/#h/#m/#q/#x | `UINpcTalk.cpp:911-1141`：#h:959 #p:964 #t/#z:996-997 #q:1000 #m:1015 #o:1030 #c:1051 #x:1072-1141(查任务进度三段 a/b/c → "+N"/"N%")；共享版 `Util/QuestTextFormatter.cpp:26-` | `ui/dialog_text.gd:238-270 _substitute`：#h:241 #p:243 #m:246 #o:248 #t/#z:251 #q:254 #c:257 #a:260；**`:265-267` #x/#f/#B 等明确返回 null 未实现** | 两端都有-行为不同 | **核心差异**：A端 #x(任务进度百分比)完整实现，B端 #x 未实现、改用 #a(count/need)；B端 #c 返回 count 数值(A端扩展成"#c"+数字保留橙色素标) |
| 脚本体系 | BeiDou `scripts/quest/*.js`(295)、`scripts/npc/*.js`(717)、`scripts-zh-CN/npc/*.js`(1634)；引擎 `QuestScriptManager.java:52-87`、`NPCScriptManager.java` | `server/scripts/*.gd` + `server/scripts/npc/<7位id>.gd` + `server/scripts/quest/*.gd`；基类 `server/quest_script.gd:1-27`、`server/npc_script.gd` | 两端都有-行为不同 | A端 JS/Nashorn 服务端脚本+zh-CN本地化目录；B端 GDScript 自研协议，台词大量 TODO 占位(`todo-dialogue.md:8,37`) |
| 任务窗口/UI | `IO/UITypes/UIQuestLog.cpp:57-`构造、`:257-357` draw(分tab/NPC立绘/进度条)、`:358-476` gauge/progress、`:517-` refresh；`UIStateGame.cpp:734-738` 快捷键 | `ui/quest_window.gd:1-12`(246×397三tab/14行/VScr4)、`quest_info_window.gd:1-12`(305×397详情)、`quest_helper.gd:1-12`(QuestAlarm 5槽) | 两端都有-行为相近 | 均有分tab列表+详情+NPC立绘/目标提示；B端无"Recommended"tab(`quest_window.gd:2-3`)，A端有链任务分页 gauge |
| 完成/进度提示 | `Net/Handlers/QuestHandlers.cpp:18-57` refresh_questlog/quest_alarm(UIQuestAlarm)、`:66-` 限时add/remove；`UIMiscShells.cpp:3635-3694` UIQuestAlarm set_tip/push_progress | `ui/quest_complete_notice.gd:1-5`(FadeYesNo 173×44渐入渐出)、`quest_progress_notices.gd:1-11`(5槽场上进度行) | 两端都有-行为不同 | A端完成提示走聊天/QuestAlarm tip，B端有专门的淡入淡出"Quest Complete!"窗与场上进度行 |
| 灯泡/小地图标记 | `UIWorldMap.cpp:100-103` QuestIcon动画灯泡、`:461-475` 可接灯泡/可交书图标、`:538-539` 标记请求包、`:1560-1568 set_quest_marks`；`UIMiscShells.cpp:6604,6983-7047` UIQuestIcon | `field/quest_client.gd:1-4`(NPC quest icons/head bulb)、`npc_client.gd:46-47` NPC头顶QuestIcon不说话 | 两端都有-行为相近 | A端由服务端 0x17C 包驱动世界地图标记，B端由客户端本地 QuestIndexData 判定；均有NPC头顶灯泡 |
| 转职任务 | BeiDou `scripts/quest/20000.js~202xx.js`(一/二转链)；Java Quest 权威 | `server/scripts/second_job.gd:1-50`(四职业20x00-20x03路径表)、`second_job_test.gd:1-44`(30 Dark Marbles)、`second_job_advance.gd:1-12`、`first_job_instructor.gd:1-59`、`second_job_test_guide.gd` | 两端都有-行为不同 | A端高版本转职脚本(JS)，B端 CW v83 二转链(GDScript)；B端台词为 v40b/占位(`first_job_instructor.gd:6-7` TODO) |
| 高版本专属任务链(Hexa/Inherit) | `IO/UITypes/UIHexaMatrix.cpp:1-192`、`UIInheritance.cpp`、`Net/Handlers/HexaHandlers.cpp`、`InheritHandlers.cpp`(v229) | 无对应文件 | A有B无 | B端对标 Classic World(v83) 不含 Hexa/Inheritance 系统，版本目标不同 |
| Citizenship/常驻活动/循环池 | A端客户端 `IO/UITypes/UIDailyCheckin.cpp/.h`、`UIDailyGift.cpp/.h`、`Net/Packets/DailyCheckinPackets.h` | `quest/citizenship.gd:1-74`、`quest/recurring_quests.gd:1-42`、`server/server_recurring_quests.gd:1-58`、`ui/quest_helper.gd` | B有A无 | B端 CW 特有公民系统(等级/贡献/商店折扣)与循环任务池；A端只有签到/每日礼，无 citizenship 权威逻辑 |

## 关键结论

1. **不可简单说"A无"**：任务权威在 BeiDou 服务端(Java Quest+295个quest JS脚本)，A端客户端承担记录缓存/UI/占位符渲染，与B端全栈GDScript是"同一业务、不同分层"。
2. **最实质的行为差异是占位符 #x**：A端 `UINpcTalk.cpp:1072-1141` 完整实现任务进度百分比，B端 `dialog_text.gd:265-267` 明确将 #x 归为"未实现"返回 null；B端改用 #a。
3. **B端客观性约束**：对标 Classic World 且明确有 174 行 TODO_DIALOG 占位台词(`todo-dialogue.md:8`)，不可当作 CW 原文验收基准。
4. **版本不可直接比项**：A端 v229 Hexa/Inheritance 任务链 vs B端 v83 CW 无此系统 → A有B无/版本目标不同。
5. **A端 NPC对话框**是083审计认定的"最到位、无功能偏差"模块(`完整清单.md:26`)，B端对话框是自研协议复刻且有 TODO 占位，二者不互为验收依据。

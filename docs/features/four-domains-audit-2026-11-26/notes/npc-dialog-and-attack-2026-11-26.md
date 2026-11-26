# NPC 双击延迟 / 灯泡无任务 / 普攻打不到怪 取证（2026-11-26 晚）

用户反馈三 symptom，全部走「点到面全链路」取证。口径：IDA/Orange-WZ/s9 源码证据 + 编译验证；**真机点测未做**，不声称已实测。

## 1. 双击 NPC 半天才弹对话框（已修）

链路：`Window.cpp:363` 每次 mousedown → `UI::send_cursor(true)` → `UIStateGame::send_cursor` → `Stage::send_cursor:764` → `MapNpcs::send_cursor:120` → `TalkToNPCPacket(...).dispatch()`。

根因：
- 用户习惯「双击」NPC，两次 mousedown 会发**两包** `TalkToNPC`。
- s9 `NPCTalkHandler.java:69`：`if (c.getCM() != null || c.getQM() != null) { enableActions(); return; }` —— 第二包到达时脚本会话已开，服务端直接 `enableActions()` 把第一包刚开的对话取消，表现为「开一下又关/半天才弹出/打不开」。
- 服务端竞态窗 `block_npc_race_condition=500ms`（`V1.7.0__create_game_config.sql:116`）。
- 对照 MinMS `MapNpcs::begin_talk` 有三重门闩：`dialog_open`/`shop_open`/`debounce 600ms` + `is_press_edge()`（只在按下沿触发），当前端 `MapNpcs::send_cursor` 一包裸发、无任何门闩。

修复（`Gameplay/MapleMap/MapNpcs.cpp`）：加 press 沿锁存 + 对话框/商店占用门闩 + 600ms 去抖（>= 服务端 500ms 竞态窗），对齐 MinMS `begin_talk`。

## 2. 头上有灯泡但点击没任务 —— 不是等级 350 太高

取证：
- 客户端灯泡来自 `QuestData::list_available(level, job, log)`（`Npc.cpp:229`），过滤条件 `min_level>0 && level<min_level`、`max_level>0 && level>max_level`（`QuestData.cpp:350-366`）。
- orange-wz 实读 live `Quest/Check.img`：样本 1000/1001/20000 的 `0` 节点**均无 lvmin/lvmax**；即这些任务没有等级上限，350 不会被 `max_level` 过滤。
- `Player::get_level()` 是 `uint16_t`（`Player.h:137`），`Npc.cpp:230` 强转 `int16_t`，350 远小于 32767，**无溢出**。
- 真正原因：灯泡只是**本地** `Check.img` 任务标记；点击 NPC 后任务菜单由**服务端 NPC 脚本**（s9 `gms-server/scripts/`）决定。当前端点击只发 `TalkToNPCPacket`，没有 MinMS 那套 `list_for_npc → open_quest_menu` 本地任务菜单（MinMS `MapNpcs.cpp:186-200`）。若服务端脚本未给该 NPC 配任务对话，就出现「灯泡亮着但点了没任务」。
- 结论：**不是等级问题**，是「本地任务标记」与「服务端脚本任务菜单」不一致 / 纯客户端侧无本地任务菜单。属客户端/服务端脚本配置域，不是这次客户端改动能单方闭环的；若需本地菜单闭环，须移植 MinMS `open_quest_menu`（范围扩展，另议）。

## 3. 普攻打不到怪（已修两处兜底）

链路：`Combat::use_move → apply_move → RegularAttack::apply_stats` 设 `attack.range = afterimage.get_range()` → `find_closest` 用 `mob.is_in_range(range)` 选目标 → `AttackPacket` 发包。

取证：
- orange-wz 实读 live `Character/Afterimage/axe.img` 顶层节点只有 `0..10 + charge`（武器 reqLv/10 寻址）；`Char.cpp:415-418` 用 `weapon reqLevel/10` 直接索引，**无兜底**（与 MinMS `Afterimage.cpp:38` 同款，但 MinMS 有别的兜底链）。高需求等级武器若对应 `Afterimage/<name>/<lv/10>` 不存在 → `range` 为空 → `find_closest` 一个怪都选不中 → 普攻打不到。
- `Mob::is_in_range`（`Mob.cpp:1292`）用 `animations.at(stance).get_bounds()`，缺帧/刚进场动画 bounds 为空时直接 `overlaps` 空盒 → 永不命中。MinMS `Mob.cpp:8329-8335` 明确有 `if (bounds.empty()) bounds={-35,35,-70,0}` 身体兜底盒。

修复：
- `Gameplay/Combat/RegularAttack.cpp`：`CLOSE` 攻击若 `attack.range.empty()`，用 `{-80,80,-60,40}` 近战兜底盒。
- `Gameplay/MapleMap/Mob.cpp:is_in_range`：空 bounds 时按 MinMS 用 `{-35,35,-70,0}` 兜底。

## 4. 验证与边界

- `tools/build_smoke.bat`：`GATE OK`、`EXITCODE=0`，三个改动文件均实际编译，仅既有 USE_NX 提示，无 error。
- **真机点测未做**：双击是否不再卡、普攻是否命中、灯泡 NPC 实际对话内容，均由用户自验。
- #2 灯泡无任务是服务端脚本域结论，本次未改客户端任务菜单，不改则现状保持。

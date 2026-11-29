# 域10 渲染/音频/数据/输入 + 资源真缺 · 四源审计（2026-11-24）

> agent audit-render 只读审计；三端 IDA health=ok；orange-wz 10012 实测（128B key+IV TSPHKw==，load_files→query_nodes→unload_all，isError:false）。未改文件/未编译/未真机/未采信截图。

## 翻案（orange-wz 优先门禁产物）

### R4 MemoryGame：三端有源，非真缺（旧 FOURSOURCE C 类误判）
- live xy：`UIWindow.img/Minigame/MemoryGame`（backgrnd 734×429 + basic/effect0-2/number/… 完整 ~10KB 节点）；`ChatBalloon.img/miniroom/MemoryGame`（0/1/2 三卡背）。095/192 XML 同位同构。
- 旧结论"当前端 0=真缺"因只搜独立文件名/`.nx` dump 漏嵌套节点。实为**代码未接**：`UIMinigame.cpp:24-132` 只有 shell，:91-98 T/C/O/M 键分支空体。
- P1 能力缺口（非资源缺）；是否实现 UIMemoryGame 需裁决。

### R3-2 finish 节点翻案
- orange-wz 实测 live finish：111.img(4)+1111.img(2)+520.img(1)=**7 节点在位**；SKILLFX-RESOURCE-AUDIT.md:20/31 已翻案但 `Skill.cpp:185` 代码注释仍写"receiver/finish 全库无源不接"→注释过期。A2 已加 finish 到 extra_nodes（源码 `Skill.cpp:190` 确认在），仅注释需同步。

## P1 能力缺口（可修，需裁决）

| 项 | 现象/当前 file:line | 证据 | 修法 |
|---|---|---|---|
| R1-4 keydown 蓄力/cancel_macro | Stage::send_key 无 is_keydown_skill/start_keydown/stop_keydown/cancel_macro | 083 is_keydown_skill/key-sequence；MinMS `Stage.cpp:1669-1682`+全分支 cancel_macro | 单项立项（对应 audit-skill 点1 + FOURSOURCE B 类）；不碰 opcode |
| R3-1 special→fall 接线 | `Skill.cpp:185-191` extra_nodes 无 special 参数翻译；无 SpecialRainUseEffect | 三端语义定案（下表）+ MinMS `SkillUseEffect.cpp:349-361` | 逐技能（13111000 等 8 个带 fall/interval/count/duration）映射 show_falling_effect(start, fall_delta=(-x*flip,y), delay=start+i*interval, fall_ms) |
| R4 MemoryGame | UIMinigame shell 空体 | 三端有源 | 裁决后实现 UIMemoryGame |

### special 参数三端定案（本次最大收获）
| 参数 | live 13111000/special 实值 | MinMS | Angel 083 IDA | 结论 |
|---|---|---|---|---|
| x/y | 85/230 | `SkillUseEffect.cpp:349-350` RelMove 位移向量 | `sub_442BDF@0x442bdf` 矩形随机 x/y + (±x,y) 位移 | 矩形内随机生成点 + 位移，flip 镜像 x |
| fall | 150 | `:351-355` 位移时长 ms，0→150 兜底 | 0x442c2d-442d38 时间累加+rand%360°角度 | 位移持续 ms |
| start | 0 | `:356` 起始延迟 ms | — | 定案 |
| interval | 90 | `:357` 每发间隔 | 0x442bfb/442c09 逐 tick | 定案 |
| count | 8 | `:358` 发数 | 0x442c8d 子帧循环 | 定案 |
| duration | 500 | `:359-361` 暴风窗口（spawn 持续），**非位移时长** | — | 纠正误读 |
| effectDistance | tile 9 img 在位 | `SkillUseEffect.cpp:540` 默认 150 | 0x442d0e foothold 距离 | 资源在位，语义定案 |
关键交叉：MinMS 默认 150/90/500 与 live 实值完全一致=原生语义铁证；095 的 13111000 无 special 节点（较早变体）→xy/GMS 系增强非三端全有。

## P2 可修（低风险）

| 项 | 现象 | 修法 |
|---|---|---|
| R2-1 narrowest_frame_index | PHASE0.md:36 承诺补但 ANIMFX-IMPLEMENTATION 未实现未声明；当前 `Animation.h/.cpp` grep 0 | 补 `int16_t narrowest_frame_index() const`（遍历 frames 取最小 width） |
| R3-3 effectDistance | tile effectDistance 无 foothold 距离判定，9 img 在位 | 改动面大，单独评估 |
| R1-3 攻击模型 | 当前轮询式 `Stage.cpp:420` vs MinMS 沿触发+repeat 特例 `Stage.cpp:1633-1661` | 两套等价模型，真机手感定取向 |

## closed（勿重报）
R1-1/R1-2 one-shot 守卫+keydown-only 与 MinMS 逐字对齐（ROUND2 #3）；R1-5 右 Ctrl 已修；R2-6 Animation oneshot/settle/freeze 核心 API 已补（标注 MinMS 增强非原生）；R3 能力层 EffectLayer wait_ms/fall/offset + Char 三入口已实装；R4 SpecialEff/receiver/MatchCard 真缺维持，播放点/发包壳已预留。

## unresolved
1. R1-3 攻击模型取向（轮询 vs 沿触发）——真机手感。
2. R1-4 Angel `CSequencedKeyMan::Process` 内 keyup→攻击具体映射未命名。
3. R2-1/R3-1/R4-MemoryGame 是否立项（裁决）。
4. 全局：全部静态，未编译/未真机发包/未采信截图。

# 四源基础机制深核与原生代码级还原（2026-11-24）

> 用户拍板：1B（12 域全扫+关键区深挖）、2①（三端实时 IDA）、3（简单功能实机测/杀进程重部署，复杂功能出回归文档交用户测）。
> 参照口径：Angel v83 IDB 权威，095/192 交叉验证，MinMS 蓝本，s9 协议权威。A1–A6 已修不重做。
> 产物：11 域 notes/ + evidence（三端 IDA 地址 + orange-wz 节点） + 本 README + REGRESSION-TEST.md。

## 1. 工具与方法

- 三端 IDA HTTP 直连桥 [`tools/ida3.py`](../../../tools/ida3.py)：13337=Angel v83（权威）/13338=095/13339=192，全部 health=ok hexrays=ready；已反编译 30+ 函数逐字取证。用法见 [notes/ida3-bridge.md](notes/ida3-bridge.md)。
- orange-wz 10012（128B key + IV TSPHKw==）内容层真解析；MinMS 源码逐行；当前端源码只读。
- 全程静态取证，未真机发包；截图未采信（来源端未确认）。

## 2. 本轮代码级修复（已构建 + 部署，live SHA 实时核对）

| 项 | 级别 | 文件 | 改动 |
|---|---|---|---|
| D2 技能 CD 精确遮罩 | P1 | `Character/Player.h/.cpp`、`IO/UITypes/UIStatusBar.cpp` | 补 `cooldown_totals`+`get_cooldown_total`（total 来自 s9 234 包）；快捷栏按 remain/total 画 `ColorBox(30,30*frac)` 顶裁，替换整格二元黑（MinMS `UIStatusBar.cpp:440-459`） |
| P2-1/2 协议矩阵误报 | P2 | `tools/gen_opcode_matrix.py` | `PAT_REGISTER` 支持全限定多级包名，抓回 10 项 registerHandler；MATCHED_NO_HANDLER 10→0、GATE OK、stale 归零。未碰 opcode/字段宽度 |
| 登录缓动注释漂移 | P2 | `IO/LoginBackground.h` | S 曲线→线性（v83 `ChangeStep@0x5f58a8` 常量速度实证） |
| finish 节点注释翻案 | P2 | `Gameplay/Combat/Skill.cpp` | "finish 全库无源"→已挂接（orange-wz 实测 live 7 节点） |
| R2-1 Animation 缺口 | P2 | `Graphics/Animation.h/.cpp` | 补 `narrowest_frame_index()`（PHASE0 承诺欠账，对齐 MinMS :505） |

构建：`tools/build_smoke.bat` EXITCODE=0 / GATE OK。live `E:\MXD\BeiDou-Client-xy\MapleStory.exe` = 2026-11-24 16:22:34 / 5,739,008 B / SHA256 `CEC0F39A318BE1B8EAE2B95B21FA096136285C5A18728DEE39AC205595014A3B`，归档 `build-foursource-deep-20261124-1622/`（含 .pdb）。

## 3. 差异处置总台账（11 域）

| 域 | notes | 需裁决/真机项 | 已闭环/翻案要点 |
|---|---|---|---|
| 1 登录 | [01-login](notes/01-login.md) | D1 step4 死代码（095 语义无行为差异）、D3 192 十九职业分叉 | 60 频道翻页/槽步进 27/PIC 主链路 closed；**纠错：v83 +532 是三职业小值非 0/1** |
| 2 HUD | [02-hud](notes/02-hud.md) | D1 居中偏离（用户锁定）、D2 已修 | HP/MP/EXP clamp、QS 三态、聊天三态 closed |
| 3 核心窗 | [03-corewindow](notes/03-corewindow.md) | D-1 背包 0x7D5 版本分叉、D-2 KeyConfig 居中 | Tooltip/装备槽位/MapleButton/NPC 排版 closed（L1-L4 静态 PASS） |
| 4 技能战斗 | [04-skillcombat](notes/04-skillcombat.md) | keydown 蓄力（B2）、special/tile 落点（B3） | A1/A2 closed；receiver/finish 真缺；暴击 1.2/1.5 正确勿重开 |
| 5 怪物 NPC 掉落 | [05-mobnpc](notes/05-mobnpc.md) | NPC 可交态（B5）、A7 头像（B6） | **翻案：A7 场景硬编码≠mobid 选图；NPC 可交态不需要服务端下发（MinMS 蓝本）**；A5/掉落 closed |
| 6 地图物理 | [06-mapphysics](notes/06-mapphysics.md) | 动态 foothold（s9 包未证）、天气（用户自研） | A8 物理常量三端 WZ 数据驱动、相机 tremble closed |
| 7 社交经济 | [07-social](notes/07-social.md) | U1 UISoftKey 复合输入 vs 原生物理键（文档口径） | Trunk 三钮/金币正负/P键/徽章/好友分组七项三端逐字闭环 |
| 8 商城 | [08-cashshop](notes/08-cashshop.md) | D3 赠礼静默失败（B1）、D4 支付方式 | **翻案：W-M2"缺购买确认链"过期，已实装**；包体分叉按 s9 不动 |
| 9 协议 | [09-protocol](notes/09-protocol.md) | P2-3 死路径、P2-4 s9 影子注册 | 矩阵误报已修；92/93/101 撞号既有裁决正确；无空 handler |
| 10 渲染输入资源 | [10-renderinput](notes/10-renderinput.md) | R3-1 special→fall（B3）、R4 MemoryGame（B4）、R2-2 API | **翻案：MemoryGame 三端有源（旧 C 类误判）、finish 7 节点在位**；输入 one-shot closed |
| 11 渲染复核 | [audit-render2 结论](notes/10-renderinput.md) | MatchCard presence unresolved | 端口映射全闭环；narrowest 已补；receiver/SpecialEff 真缺维持 |

## 4. 明确不做（既有裁决）
- 扩展功能（ijl15/300级/长伤害/签到协议）；B 类高版本分叉（192 十九职业/RPS/pet transform/活动 HUD）；三端真缺资源（receiver/SpecialEff）；无四源共识的物理手感；A1–A6 已修项。

## 5. 交用户项
- 复杂功能/需裁决 9 项见 [REGRESSION-TEST.md](REGRESSION-TEST.md) B 表（B1 赠礼、B2 蓄力、B3 落点、B4 MemoryGame、B5 可交态、B6 头像、B7 背包分叉、B8 KeyConfig 居中、B9 攻击模型）。
- 简单功能已部署，可即时回归 A 表。

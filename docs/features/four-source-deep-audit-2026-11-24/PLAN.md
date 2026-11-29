# 四源基础机制深核与原生代码级还原 · 完整计划（2026-11-24）

## 0. 已锁定决策（用户拍板 1B / 2① / 3）

| 决策 | 选择 | 含义 |
|---|---|---|
| 范围 | **1B** | 12 域全扫 + 四源审计浅覆盖/未闭环区深挖；A1–A6 已修不重做 |
| 工具 | **2① 实时三端 IDA** | `tools/ida3.py` HTTP 直连 13337/13338/13339（实测 health ok、hexrays ready）；已反编译 Angel `CLogin::GetStepHeight@0x5fc0e4` 验证伪码可用 |
| 验证 | **3** | 简单功能实现后杀进程重新部署 + 实机测；复杂功能集中出回归测试文档由用户测 |

参照口径（engram 决策堂-5#5 / 6#3 / 8#5）：**Angel v83 IDB 权威**，095/192 只交叉验证、不作权威基准，MinMS 同源 C++ 为移植蓝本，s9 为联机/协议基准。

## 1. 不重做清单（已有权威产物）

- `FOURSOURCE-FINAL.md`：四源已审，结论"主干一致、无 P0"；A1–A8 + B 类 8 项 + C 类 2 项。
- A1–A6 已实现且 2026-11-24 回源码逐条核实仍在：`Attack.h:80`、`Mob.cpp:1050`、`Skill.cpp:190`、`UIStorage.cpp:47`、`LoginBackground.cpp:89`、`UIMonsterBook.cpp:2380000`、`Mob.cpp:570`。
- `angel-full-replicate-plan` 15 波、`angel-minms-port-plan` W-M1~M6、`angel-native-port` 等：已闭环域以文档结论为准，回源码抽查防假缺口。
- A7/A8/B/C 均有审计写明的不修理由（oid 映射缺/物理无四源共识/版本分叉/资源三端真缺）——本轮只在有新证据时才重开。

## 2. 12 域范围与深挖目标

| # | 域 | 深挖重点（审计浅覆盖/未闭环） | 对照源 |
|---|---|---|---|
| 1 | 登录/选角/建角 | step4 职业换算口径差异（A4 用 095 映射 vs v83 只有 0/1）、频道翻页边界 | Angel `CLogin`/095/192 + MinMS |
| 2 | HUD/StatusBar/快捷栏 | 多分辨率底栏公式 vs 原生设计网格、ометка CD 遮罩二元 vs 精确比例 | Angel `CUIStatusBar` + MinMS UIStatusBar |
| 3 | 核心窗(Stat/Equip/Item/Quest/NPC/Shop/KeyConfig/Option/ToolTip) | 首开居中、按钮态、页签语义、tooltip 字段族 | 三端 `CUIStatus`/`CUIItem`/`CUINpcShop` + MinMS |
| 4 | 技能战斗/特效 | KeyDown 蓄力状态机（s9 无 083 opcode92）、special/tile 落点、finish/receiver 真缺复核 | 三端 `is_keydown_skill`/`DrawKeyDownBar` + MinMS |
| 5 | 怪物/NPC/掉落/手册 | A7 BossHP oid→mobid、手册右键封面协议、NPC 头顶可交态 | 三端 `CNpc::SetQuestList` + MinMS Mob |
| 6 | 地图/物理/天气/相机 | A8 物理常量四源共识复核、动态 foothold、天气层语义 | 三端 `CWvsPhysicalSpace2D` + MinMS Physics |
| 7 | 社交经济 | 仓库 Trunk 三钮坐标、交易/快递/便签发包语义、好友分组 | Angel `CTrunkDlg` + s9 handler + MinMS |
| 8 | 商城/活动/宠物/小游戏 | 购买确认链、活动 HUD、宠物 transform(534)、RPS/Omok 高版本分叉 | MinMS UICashShop + 192 UI XML |
| 9 | 协议(opcode/handler) | 四源 opcode 语义撞值复核、s2c 空 handler 真缺 | s9 opcode-matrix + 三端字符串 |
| 10 | 渲染/音频/数据/输入 | EffectLayer 高级族接线、输入 repeat 语义、资源后端抽象 | MinMS Graphics/Audio + 三端 |
| 11 | UI 布局样式 | 各窗 Layout Contract（色区/安全区/对齐），maplestory-ui-layout-qa 校验 | orange-wz origin + _native-samples |
| 12 | 资源依赖真缺 | 三端复核（只有三端皆无才判真缺） | orange-wz 128B key + 095/192 XML |

## 3. 每域固定闭环

```text
读本域既有 README/FOURSOURCE 状态 → 列三态(已闭环/预留/待验)
→ 缺证据则 ida3.py 三端反编译 + MinMS grep + orange-wz query
→ 逐条差异：现象 / 当前 file:line / 三端地址证据 / MinMS 对应 / 严重度 / 修法
→ 可修且低风险：最小改动 → gen_opcode_matrix.py --check → build_smoke.bat
   → 简单功能：杀进程重部署 + 实机测
   → 复杂功能：写回归测试文档，不盲改
→ 证据落 evidence/，结论落 README/CHECKLIST
```

## 4. 验证门禁

- 每批构建 `tools/build_smoke.bat` EXITCODE=0 / GATE OK；协议改动重生成 opcode-matrix。
- 实机测前实时核对 live exe SHA（登录器会回滚 exe，旧部署声明失效）。
- 截图只作主路径（IDA/IMG/源码）对不上时的备选，且**先确认来源端**（当前端 vs 参考端），不确认不采信。
- 真机发包/DB 写操作：默认不做；DB 只读需用户选通道，DDL/DML 须另获明确同意。

## 5. 产物

`docs/features/four-source-deep-audit-2026-11-24/`
- `PLAN.md`（本文件）
- `evidence/` 三端 IDA 反编译摘要（函数名/地址/伪码片段）+ orange-wz 节点摘要
- `notes/` 每域审计笔记（12 份）
- `REGRESSION-TEST.md` 复杂功能回归测试文档（用户测）
- `README.md` 最终实现逻辑 + 差异处置台账

## 6. 明确不做

- 扩展功能（ijl15/自定义矩阵/300级/长伤害/签到协议）。
- 已裁决不做的 B 类版本分叉、资源三端真缺、无四源共识的物理手感。
- 逐文件粘贴反编译、整仓复制 MinMS（只抄算法/常量/状态机，本端重写）。

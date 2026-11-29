# 域9 协议 opcode/handler · 四源审计（2026-11-24）

> agent audit-protocol 只读审计；三端 IDA health=ok。未改文件/未编译/未真机。s9 红线：未改任何 opcode 值/字段宽度/包体。

## 差异（均 P2 工具/文档准确性，无 P0/P1 协议缺陷）

| # | 项 | 现象/当前 file:line | 证据 | 可修 | 修法 |
|---|---|---|---|---|---|
| P2-1 | 10 项 c2s `MATCHED_NO_HANDLER` 误报 | 矩阵 `opcode-matrix.json`（375/14101/14103/14113/14105/14107/285/14150/14151/372）status=MATCHED_NO_HANDLER、s9_reg_line=None | s9 `PacketProcessor.java:141,142,144,147,149,150,301,302,303,340` 逐条 registerHandler 全在；RecvOpcode.java:211-234 定义齐；三权威文件 SHA 与矩阵 `_meta.source_hashes` 全 MATCH。根因 `gen_opcode_matrix.py:285-301` s9_reg group 解析未覆盖这些 group → 漏抓 | Yes | 扩展脚本按 `RecvOpcode.X` token 匹配任意 registerHandler 行（不限 group 白名单），重生成矩阵，`--check` GATE OK。不触 opcode/字段宽度 |
| P2-2 | `--check` GATE STALE（非阻塞） | `TOUCH_MONSTER_ATTACK/47` 矩阵记 `Stage.cpp:469`，实际 `:475`（天气改动插行，Stage.cpp modified） | s9 `RecvOpcode=47`→TouchMonsterDamageHandler 语义未变；Angel `CWvsContext::OnPacket@0xa07a08` c2s 由服务端算 | Yes | 重生成矩阵刷新行号，无需改协议代码 |
| P2-3 | s2c `WEAPON_TINT_SYNC=14127` UNHANDLED_EMITTED | `PacketSwitch.cpp:335` 注释 D1 已移除旧包；新包 COLORING_PRISM=0x184 闭环 | s9 SendOpcode:392 旧 0x372F；三端 IDA 14127 无函数归属（095 唯一 1 处在数据区）；MinMS 无 | No | 死路径，不复活废弃包。如追矩阵零 UNHANDLED 可加空 skip handler，但不推荐、无业务价值 |
| P2-4 | s9 内部 `CHECK_CHAR_NAME=21` 影子注册 | s9 `PacketProcessor.java:165` CheckCharNameHandler 被 :181 TransferNameResultHandler 覆盖；客户端无此 opcode 注册 | 服务端内部问题（同类 WEDDING_TALK=139） | No | 交 s9 owner；客户端不受影响 |

## closed（勿重报）
1. 92/93/101 同号异义：s9 Recv195/Send338 有 169 个数值天然跨向共用（v83 常态，收发两表）；Angel `CWvsContext::OnPacket@0xa07a08` case91/101/104 实证，095 @0x9e5830 同族。既有裁决正确。
2. 104/165 撞号：s9 FAMILY_SUMMON_REQUEST(0x68)/UPDATE_CHAR_BOX(0xA5) 均 s2c；客户端 OutPacket 无 104/165 发包枚举，PacketSwitch in 侧对齐。既有裁决正确。
3. s2c 空/浅 handler：PacketSwitch 330 enum/330 emplace 1:1；320 个 handle() 扫描 0 个 ≤2 有效行、0 个纯 skip；唯一无注册 RECALCULATE_STATS=35 是 v83 别名（FORCED_STAT_RESET 承担）。§D「无空 handler」坐实。
4. 矩阵源码一致性：客户端 OutPacket.h/PacketSwitch.cpp + s9 三权威文件 SHA 全 MATCH；s9_git_head 966d633eba 但三文件未变，矩阵有效。

## 本轮已修（lead 复核后实施）
- **P2-1 + P2-2 已代码级闭环**：`tools/gen_opcode_matrix.py:41-49` `PAT_REGISTER` 正则 `(?:\.[A-Za-z_]+)?`（只吃一级包名）→ `(?:[A-Za-z0-9_]+\.)*`（任意级包名），修复 s9 全限定多级包名 `new org.gms.net.server.handlers.XHandler()` 注册行漏抓。重生成矩阵：handlers 178→188、`MATCHED_NO_HANDLER` 10→**0**、`--check` GATE OK、stale 归零。未改任何 opcode 值/字段宽度/包体（不触 s9 红线）。lead 实查 s9 `PacketProcessor.java:141/142/144/147/149/150/301/302/303/340` 十行 registerHandler 全在，确认是工具误报而非协议缺陷后才修。

## unresolved
1. 192(13339) CWvsContext::OnPacket 地址未取到（func_query 空）——Angel+095 双源已对齐 s9，不影响结论。
2. 095 case91/92/93 与 Angel 版本差（095 高版本 opcode 扩展），非客户端缺陷。

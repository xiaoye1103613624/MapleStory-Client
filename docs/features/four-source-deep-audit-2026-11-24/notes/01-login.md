# 域1 登录/选角/建角 · 四源审计（2026-11-24）

> agent audit-login 只读审计；三端 IDA HTTP 直连 health=ok。逐条 file:line，未编译未真机。注意：旧 login-flow README「13339=Angel」映射失效，以 health 实测 13337=Angel v83 为准。

## 结论表

| # | 现象 | 当前 file:line | 三端 IDA 证据 | P级 | 可修 | 修法 |
|---|---|---|---|---|---|---|
| D1 | step4 五职业映射 {4,1,0,3,2} 是 095 语义非 v83 权威，但当前端建角走 set_step(3) 从不进 step4→**死代码**无行为差异 | `LoginBackground.cpp:99-103`、`.h:90-95`；job 来源 `UICommonCreation.cpp:108-114` | v83 `GetStepHeight@0x5fc0e4`：+532 三职业小值无转换（`cmp [ecx+168],4`/`mov eax,[ecx+214]`）；095 `@0x5d1c80`+`Convert@0x5d1c30`{4,1,0,3,2}与当前表逐值一致；192 `@0xb53790`+`Convert@0xb536b0`(19值) | P2 | Yes(不建议) | no-op 仅记录；严格 v83 可删映射但无收益 |
| D2 | 线性缓动已正确；`.h:118` 注释仍称"S 曲线"=注释漂移 | `LoginBackground.cpp:77-86`、`:127` | v83 `ChangeStep@0x5f53c0:0x5f58a8` 常量速度线性；095 `@0x5da140`/192 `@0xb65f00` 改淡入淡出（版本分叉，不强改） | P2 | Yes | 仅更正 `.h:118` 注释为线性 |
| D3 | 192 建角 19 职业 vs 当前五团 vs v83 三类 | `UICommonCreation.cpp:109-114` | v83 三类 `0x617aaa/0x61772a/0x617d68`；095 四类+JobSelect `0x5f35d0`；192 19 类 `0xb53c50..` | P2记录 | No | 版本分叉（s9 仅五团），不扩 |

## 重要纠错

用户/FOURSOURCE-FINAL 曾用口径"v83 原字段仅 0/1 标志"——**本轮三端 IDA 证伪**：v83 +532 字段是三职业小值（ChangeStep@0x5f53c0 写 1/清 0；Normal 按钮 sub_6157C9@0x616060 写 1；通用 handler sub_616283@0x617348 写 a2 0/1/2；读侧 ==0→job10、==2→job11）。但当前端 step4 死代码，不影响行为，故不立项。

## closed（勿重报）
60 频道翻页（CHANNEL_CAPACITY=60+BtChPagePrev/Next，v83 `sub_5FDD2D(15)/(60)`）、世界槽步进 27/容量 15（v83 `DrawWorldItems@0x624e13` v59+=27）、PIC 主链路（Select/Delete/Register+Mode::Pic，v83 OnPacket case6/7/23/28 + CPinCodeDlg::OnCreate@0x61dbbb）、step0 相机 X=28、step5→step1 复用、线性缓动实现。
小文档漂移：w01-login.md:16 记 CHANNEL_PAGE_SIZE=30，代码 :1359 已演进为 20（仅文档过期）。

## unresolved
1. v83 +532 字段两处赋值语义（Normal 写 1 vs handler 写 a2 0/1/2）未完全统一——step4 死代码不影响本端。
2. 095/192 改淡入淡出后是否仍有 GetStepHeight 残余滚动未逐行读完——不影响"当前端以 v83 为权威正确"结论。

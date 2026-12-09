# 问题2"083原生无红字弹窗"的 BeiDou IDA 复核（2026-12-08）

## 用户质疑
之前"083原生没有红字弹窗"结论查的是哪个客户端？基准顺序 BeiDou→Angel→MinMS。

## 之前结论的证据等级（诚实交代）
- 那份结论主要来自 `docs/features/ui-v83-window-restore/evidence/w4-chatbar/chat-color-parity-2026-11-16.md`：**Angel v83 IDA + MinMS 源码**，BeiDou 缺席。
- 该文档自承 Angel 反编译受 MCP 截断、"RGB语义无权威解码"，最终色值以 MinMS 为准——权威等级低，是 MinMS 兜底。
- 不符合用户基准顺序。本次补做 BeiDou IDA。

## 本次 BeiDou IDA 取证（13337 = E:\project\_ida_beidou\BeiDou.exe.i64）
- IDB：BeiDou.exe，imagebase 0x400000，55657函数/510命名（裸IDB），hexrays就绪。
- 字符串锚点 `CNMServerMessageEvent` @0xafa4d8 → name getter `sub_6AB14E`。
- 事件表 @0xaf8e68 区域，CNMServerMessageEvent 的 handler 虚函数组：0x69b7ba/0x69b8a4/0x69b83a/0x69b887/0x69b939/0x69b8c8/0x69b91b。
- **关键证据**：解码分发 `sub_69AC61 @0x69ac6d` 和 `sub_69B91B @0x69b927` 都是：
  `if (*(_BYTE*)(msg+24) == 2) 走 sub_69AC0E（特殊路径）；else 走 sub_69AC7F（普通路径）`。
- `sub_69AC7F` = `return *(this+20)`（直接走聊天行对象虚函数，无弹窗构造）。
- `sub_69AC0E`（type==2）走 `sub_6910F6` 构造对象 + `sub_69AC7F` + `sub_691156` 析构——这是 type2 的特殊处理（与 s9 的 type2 喇叭弹窗语义一致）。

## 结论（按 beiDou 优先，行号级=地址级）
1. **BeiDou.exe IDA 实证**：系统消息按 `msg+24` 的 type 字节分发，**只有 type==2 走特殊路径，其余（含 type=1）走普通聊天行路径**（`sub_69AC7F` 仅返回对象字段，无 UIOk/模态弹窗构造）。
2. **Angel**：`CChatLog::Draw@0x8dbb93` 按4色索引绘制，无GM分支，无弹窗路径（受MCP截断，RGB未解码）。
3. **MinMS**：dropMessage(1)→聊天栏红字，无弹窗。
- **三端一致：type=1 是聊天行，不是模态弹窗。** 之前"083原生没有红字弹窗"结论成立，且现在有 BeiDou IDA 地址级证据支撑（不再是 MinMS 兜底）。

## 对实现的影响
- 问题2"红字改弹窗"不做是对的——符合 BeiDou/Angel/MinMS 三端原生口径。
- 图1那个 UIOk 弹窗是换装锁专用（本端 UIItemInventory.cpp:2031），已在 T1 移除，与消息系统无关。

## 工具/纪律
- BeiDou IDA MCP 端点 13337（用户 2026-12-08 20:19 打开，pid 20168），通过 urllib 直连 JSON-RPC。
- 只读取证，未改任何 IDB/代码。真机未验：IDA 静态结论，未发包截图。

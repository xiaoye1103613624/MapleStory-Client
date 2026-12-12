# BeiDou 083 本端 IDA 宠物实现核查（2026-12-09）

## 来源
用户指令「083 要看 beidou ida 实现」。探明三个 IDA MCP 端口：
- 13337 = `E:\project\_ida_beidou\BeiDou.exe.i64`（module BeiDou.exe，x86 imagebase 0x400000，hexrays ready）——**本端 client 本体**
- 13338 = `E:\MXD\反编译IDA\v83\`Angel.i64`（韩服 v83 原版 exe）
- 13339 = 282MapleStory.exe.i64（高版本参考端）

选 13337（BeiDou 本体，即用户所指"beidou ida"）深挖。全程只读，未 patch/rename/存盘。

## 决定性结论：BeiDou.exe IDB 里没有宠物行为实现
子代理 + 父代理复核（find_regex 全库）：
- `(?i)pet` 全库**仅 6 条**：`/PetEff.img/Basic`(0xaf06dc, 0 引用)、`One or more of your pets cannot equip...`(0xaf1e2c,商城提示 sub_46CB76)、`Pet Quote Ring`(0xaf2944,道具名 sub_4B70CE)、`petwear`(0xaf4550→sub_52A5C7)、`multipet`(0xaf6564→sub_5D8ACC)、`You cannot use pet here.`(0xb3d348,限制分支 sub_95A947)。**中文"宠物" 0 条**。
- 两个锚点 sub_52A5C7(0xc11)/sub_5D8ACC(0x713) 反编译 = WZ/IMG 资源加载器（VARIANTARG/COM 调用 + 节点名匹配 multipet/petwear + 字段写入），**不是宠物 AI**。
- 调用链全是启动期资源加载（sub_9F8B61→sub_5CA71C→批量 loader；sub_529BB4 物品初始化→sub_52A5C7）。

## 三个重点问题：未找到
跟随距离/速度/瞬移阈值、拾取发包时机/半径、朝向计算——**均无证据**，不做猜测。

## 证据边界（诚实）
- 定性为"未找到"而非绝对"不存在"：若宠物逻辑是纯代码（无字符串无符号）静态检索无法锚定；本 i64 只覆盖 BeiDou.exe 主模块，不排除行为在未加载 DLL/外部脚本/服务端。
- 这三个 IDB 都没给出可用的宠物行为实现：282 静态断链 + 不能启动、BeiDou.exe 无宠物行为、v83 Angel 是服务端 exe。

## 下一步（需用户定）
1. 动态抓包（WPE/Fiddler）触发宠物动作拿 opcode，再回 IDA 用立即数定位分派。
2. 查服务端包处理（宠物行为可能服务端权威）。
3. 接受 MinMS 083 源码口径为本端宠物实现的唯一完整基准（源码逐行可读，且本端 C++ 就是照它写的）。
4. 若目标是高版流畅行为，需 282 可运行环境做动态调试。

## 声明
源码静态 + IDA 反编译证据，未真机发包、未动态调试。不记评分，未写 Mnemon。

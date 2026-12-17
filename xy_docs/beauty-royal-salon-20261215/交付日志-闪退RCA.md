# 交付日志 — 确认闪退 RCA + 合并版部署

日期：2026-12-16 22:55 · 分支：feature/dev_0.0.1 · 味道：🔴 华为（可见 PUA）
用户指令："记录一次有可见 PUA 输出的交付，不记录评分"——仅记事实，不记评分。
按硬要求：写 xy_docs 台账，不写 Mnemon、不触碰评分文件。

## 目标
用户 12-16 22:45 真机："确认直接闪退"。

## 交付内容
- RCA：WER 异常码 c0000409 fastfail（ucrtbase.dll+0xa527e），有 13MB minidump；
  关键证据 live exe 684c32≠我部署 fc3351——登录器回滚 + 多 agent 并行改同客户端（animcrashfix 等），
  崩溃跑的不是我方 exe。不盲改别人代码。
- mine dump 解析（parse_dump.py）拿异常地址/栈帧（无 PDB 无函数名）。
- 正解：当前源码（我方修复+并发修复）全量 Rebuild EXITCODE=0，部署 live exe SHA 01d37395（= 构建产物）。
- 核对源码修复行号（:162/:205 avatar 守卫、:289 占位居中、:330 弹窗按钮）与 exe 含 RoyalSalon.img。
- 台账：xy_docs/beauty-royal-salon-20261215/确认闪退RCA与合并版-20261216.md。

## 风险（如实）
- 真机未点测；登录器回滚需核对 SHA 01d37395；若仍闪退需新 dump 定位（届时对应合并版可深挖）；服务端需重启。

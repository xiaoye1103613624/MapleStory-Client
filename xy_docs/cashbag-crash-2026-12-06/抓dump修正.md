# 抓dump修正（2026-12-07）· 循环监控

## 问题：前两次procdump监控都没抓到
1. 第一次 `-w MapleStory.exe` 绑到PID 25344，我taskkill关客户端→监控目标退出→job结束。
2. 第二次绑到PID 27368，客户端以0xffffffff退出（登录器重启/强杀）→监控结束。
3. 真因：`dumps` 被第一次误建成**0字节文件**（传`dumps`当文件名），不是目录 → 后续 `dumps\crash.dmp` 写入路径的父是文件，必失败。

## 修正
1. 删假`dumps`文件 → 建真目录 `E:\MXD\BeiDou-Client-xy\dumps`（PSIsContainer=True确认）。
2. 写循环监控 `procdump/watch_crash.sh`：不用`-w`（不绑特定进程），循环检测MapleStory.exe→procdump `-e -ma <PID> dumps\crash.dmp` 附加现有进程→进程退出/抓到后自动重新挂→抓到dump即停。应对登录器重启。
3. 启动后台job bash-e9c95c0c8bce4a03，监控bash PID 34768在跑（无客户端时循环wait）。

## 客户端状态
live SHA=084bc2a0743436a60652f10bdd4d2f320a=含宠物修复产物（13:29重新部署核对一致）。当前无客户端进程（用户关闭/登录器重启中）。

## 用户下一步
1. 启动客户端（live已是084bc2a0）。
2. 循环监控自动附加，日志见 `dumps\watch.log`。
3. 进商城背包区连续滚轮复现闪退 → 自动抓 `dumps\crash.dmp` → 发我 WinDbg !analyze -v。
4. 抓到dump后 job_kill bash-e9c95c0c8bce4a03 停监控。

## 真机未验
监控已架好但未抓到实际崩溃（等用户复现）。宠物拾取修复也未真机点测。

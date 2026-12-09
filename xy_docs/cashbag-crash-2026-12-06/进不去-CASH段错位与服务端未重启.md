# 点开始游戏进不去 · CASH段错位 + 服务端未重启（2026-12-07）· 客户端 2f8c113a

## 症状与铁证
- 截图：角色选择界面，点开始游戏进不去。
- `[cp] questlog-started-size remain=16384` (0x4000)，350级角色不可能16384个任务——位置错位。
- `0x40` 正是现金装备 `10×0x40` 填充特征(PacketCreator.java:743-745)。

## 字节级根因（cs-r276 三层对账：源码+classes javap+客户端obj/exe时间戳）
- 服务端 addItemInfo 对**装备**写 `writeShort(pos)`=2B(:680/685)，对非装备写 `writeByte(pos)`=1B(:688)。
- 客户端 parse_inventory CASH段(CharacterParser.cpp:109)用 `read_byte()`=1B。
- → CASH段每遇一个**现金装备(时装)**，客户端少读1B → 错位累积 → `0x40`填充泄漏 → questlog size=0x4000 → underflow。
- 350级角色CASH库存必含时装，触发条件成立。

## 修复（已做，但服务端未生效）
- **服务端** PacketCreator.java:857-859 CASH循环加 `if (item.getItemType()==1) continue;`（跳过equip；现金装已在EQUIPPED段pos<=-100下发，不漏显示）。
- **客户端** CASH段加 `cp_trace("cash-item", cpos)` 诊断。
- 客户端编译部署 SHA 2f8c113a / locale 1e64edc9 一致。
- 服务端 `mvn compile` EXIT=0，IDE classes 21:50 自动重编译含 getItemType。

## 关键阻塞：服务端没重启
- **服务端进程 PID 27740 启动时间 20:22:37**。
- 我的服务端改动(21:50 CASH过滤、以及更早的cap回退/cm注入)都在进程启动之后 → **运行中的JVM加载的是20:22的旧类，所有服务端改动未生效**。
- 自测证据：改后 questlog 仍 `started-size=16384`（与改前完全一致）→ 服务端旧类仍在写CASH equip。

## 要用户做（必须）
**重启服务端**（让PID 27740的新类生效）。按规矩服务端由用户启动/重启，我不擅自重启。
重启后再启动客户端点开始游戏——预期 questlog 正常、能进游戏。

## 真机未验
以上静态对账+自测日志；CASH过滤修复效果需服务端重启后真机验证。
如果重启服务端后仍16384，则`cash-item` trace会显示CASH段实际cpos，进一步定位。

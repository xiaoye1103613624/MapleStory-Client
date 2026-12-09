# 商城背包滑动闪退 · cap假设排除 + 抓dump落实（2026-12-07）

## 用户假设
"是商城背包滑动（不是角色背包），是不是改了背包上限(inventory_slot_limit+下发cap)导致的？"

## 结论：排除 cap byte（逐字节对账铁证，cs-r61）
1. **写读对称**：服务端 `openCashShop:7863 → addCharacterInfo:243 → addInventoryInfo:823` 写 cap byte；客户端 `SetCashShopHandler → CashShopParser.cpp:45 → parse_inventory:59 set_slot_cap(read_byte())` 读——逐字节对齐13段全匹配。**商城包自带cap byte，用户"商城包没写cap"的怀疑源码层不成立。**
2. **cap值不进滑动路径**：`get_slot_cap()` 唯一消费点 `UICashShop.cpp:1882 ext_available`（扩栏按钮置灰），滑动/格子索引用 `slotmax`（:761/:820-823/:2889），完全不碰cap。cap算错最坏只是按钮该亮不亮，**不可能引起滑动崩溃**。
3. 时间相关性≠因果：12-06也闪退（旧exe缺守卫），本次cap改动与滑动代码无交集，两独立事件不混谈。
4. **不建议回滚cap**：回滚不修闪退反丢正确行为。

## 方向纠正
用户强调"是商城背包滑动不是角色背包"——确认cs-r57静态穷尽查的就是 UICashShop 商城背包（send_scroll 1672-1701→Slider→回调332-336→draw 761/1596），方向对。但静态已排除所有已知越界/除零/悬空路径，无dump定不了真凶。

## 抓dump落实（这次做成可执行，不再停在"配了配置"）
- 之前 WER LocalDumps(HKCU) 配了但dumps目录空——崩溃可能非未处理异常/进程名不对。
- **下载微软官方 procdump v12.02** → `E:\MXD\BeiDou-Client-xy\procdump\procdump*.exe`
- **启动常驻监控**：PID 37584，命令 `procdump.exe -accepteula -e -ma -w MapleStory.exe E:\MXD\BeiDou-Client-xy\dumps`（后台job bash-8bc0c47dbd334514，已确认在跑）
- 客户端进程名实测=`MapleStory.exe`（PID曾25344，路径E:\MXD\BeiDou-Client-xy\MapleStory.exe）
- **复现流程**：用户启动客户端→进商城→背包区连续滚轮至闪退→`dumps\*.dmp`自动生成→WinDbg `!analyze -v` 看调用栈是否落 UICashShop::draw/Slider::send_scroll/ItemData::get。
- 后台job需保持存活直到抓到dump；会话结束/dump抓到后 job_kill。

## 版本干扰
live SHA adc3088b（13:18核对）≠各批产物——并行会话持续覆盖exe。12:30用户日志那次可能非当前版本。真机复现前须确认跑的是含守卫的当前exe。

## 真机未验
cap排除是源码级确定性结论（写读对称+值不进滑动路径）；真正闪退调用栈仍需dump定性。已把抓dump做成可执行常驻监控，等用户复现。

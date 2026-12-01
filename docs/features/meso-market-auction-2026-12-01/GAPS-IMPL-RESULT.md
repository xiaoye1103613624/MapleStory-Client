# 拍卖行 5 缺口补全 — 实现结果（2026-12-01）

> 子代理 auction-gaps-impl 交付。源码/配置证据与真机验证严格区分：
> 本轮**仅静态源码 + 双端编译**，**未做真机点测**。

## 目标与验收（对齐 DEEP-AUDIT-ANSWER.md:14-30）
按 P0(51/1) → P1(50/11/21) 一次性补全 5 模式；零回归原 0/10/12/20/30/31/40/41；
完整注释（197 行号依据）+ 上线 INFO/WARN/ERROR 日志 + 删 DBG；两端编译 EXITCODE=0；
不 commit / 不 package / 不部署 / 不碰 ItemParser。

## 两处 TODO 纠错（以 197 实证为准，权威文档:16-17）
- 重新上架：**旧条目 status 4→0 复活在售 + 新插 type9 历史快照**（TODO 写反为旧9新0）。
- 数量购买：**原条目按 count 减量（减到 0 才置 -1 售罄）+ 新插 type2 子条目**（TODO 写反为 type=-1）。

## 改动文件与行号（最终版）

### 服务端 `BeiDou-Server_s9/gms-server/src/main/java/`
- `org/gms/net/server/channel/handlers/AuctionHandler.java`
  - 类注释 :25-35 更新为 13 模式全实现 + 两处纠错说明。
  - switch 分发 :95-99 五 case 由 todoMode 改为真实 handler（独立 case，零回归）。
  - `handleLeave` / `handleCompleteWindow` / `handleSellWindow` / `handleRelist` / `handleBuyCount`
    五个新方法替换原 todoMode（:299-440 区段，含完整注释 + INFO/WARN 日志）。
  - 新增 `sellPacket()`（completePacket 之后）：AUCTION_SELL_LIST(0x3752) = int count + ×{writeItemBrief}。
- `org/gms/service/AuctionService.java`
  - 新增 `relist(long invId,int accId)`：单连接 `setAutoCommit(false)` 事务，
    UPDATE 旧 4→0 复活（条件命中校验 executeUpdate!=1 回滚）+ INSERT type9 历史快照 +
    `insertRelistHistory()`（含装备附表复制）+ commit/rollback + finally 恢复 autoCommit。
  - 新增 `buyCount(long invId,int count,long payMeso,Character buyer)`：单连接事务，
    条件 UPDATE `WHERE inventoryitemid=? AND status=0 AND quantity>=?` 减量，减到 0 置 -1，
    `executeUpdate()!=1` 回滚防超卖（沿用 buy():452-454 判定）+ 插 type2 子条目
    `insertBuyCountChild()`（含装备附表复制）+ 归属/金币/过期校验 + commit/rollback。
  - 保证金由 handler 扣（GameConfig `auction_shelf_meso`，与 handleList:156-170 同口径），不在数据层事务内。

### 客户端 `MapleStory-Client/`
- `Net/Packets/AuctionPackets.h`：新增 `leave()`(1) / `complete_window()`(51) / `sell_window()`(50) /
  `relist(int32)`(11) / `buy_count(int32,int32,int64)`(21)；头部注释补 5 模式读序。
  字段宽度严格对齐：message 包 invId 走 write_int(4B)，buy_count 单价走 write_long(8B)。
- `IO/UITypes/UIAuctionState.h`：新增 `sell_list` + `sell_seq`（0x3752 独立，不再混 home_list）。
- `Net/Handlers/AuctionHandlers.cpp:118-121`：0x3752 分流由 `home_list` 改为 `sell_list`。
- `IO/UITypes/UIAuction.h`：新增 view3=出售窗口；双击判定成员（pending_click/inv_id/price/since + 300ms）；
  声明 do_sell_window/do_buy_count/do_relist。
- `IO/UITypes/UIAuction.cpp`：
  - draw：挂起单击超时(300ms)兑现 mode20，保证单击购买不丢；view seq 判断加 view3。
  - rebuild_rows：view3 合并 sell_list(在售) + complete_list 中 status=4(下架待领回，可重新上架)。
  - do_sell_window/do_buy_count(SoftKey 复用上架计价同款)/do_relist 三方法。
  - BtExit/Esc：发 leave() 后保留 deactivate()（零回归）。
  - BtSell：切 view3 + sell_window + complete_window；BtComplete：主动 complete_window。
  - send_cursor：完成/出售视图 status=4 单击 relist、其余完成条目领取；首页/行情单击 mode20
    原语义不变，双击 300ms 内同一行改走 do_buy_count(mode21)。
  - 全部 `[DBG-AUC]` 临时日志已删（grep=0）。

## 五项落地方式
| 模式 | 服务端 | 客户端入口 |
| --- | --- | --- |
| 51 完成窗口 | handleCompleteWindow → completePacket(loadComplete) | BtComplete 主动 complete_window() |
| 1 离开 | 回 message(1,0,0) 成功包，语义重定义无跨进程 | BtExit/Esc 发 leave() + deactivate() |
| 50 出售窗口 | handleSellWindow → sellPacket(loadSellingByAccount) | BtSell 切 view3 + sell_window()；0x3752 分流 sell_list |
| 11 重新上架 | relist() 事务：旧4→0 + 插type9快照 + handler 扣保证金 | 出售窗口/完成视图中 status=4 行单击 relist(invId) |
| 21 数量购买 | buyCount() 事务：条件减量(售罄-1) + 插type2子条目 | 首页/行情双击行 → SoftKey 输数量 → buy_count(invId,count,price) |

## 验证证据（真实输出）
- 服务端：`cd /e/project/BeiDou-Server_s9 && mvn -q -pl gms-server -am compile -DskipTests`
  → **EXITCODE=0**（job bash-580836496fab4c12，仅 mybatis processor 正常输出）。
  class 产物 15:50:57 晚于源码 15:50:13/15:49:54 → 编译覆盖最终代码。
- 客户端：`cmd.exe /c "...\build-eight-issues-20261129.bat"`
  → **EXITCODE=0**，产出 `build-eight-issues-20261129/MapleStory.exe`（16:03:04）。
  UIAuction.obj/AuctionHandlers.obj 均 15:58:38，晚于源码 15:55:58/15:54:58 → 编到的是最终代码。
  日志仅有既有 warning（C4005 USE_NX 重定义等），无 error。**未反复重跑**。
- DBG 清理：`grep DBG-AUC UIAuction.cpp` = 0 命中。
- 零回归：switch 原 8 case（0/10/12/20/30/31/40/41）未改；listen 的 mode20 单击路径保留（仅延迟 300ms 兑现）。

## 未做到项 / 残留风险（如实披露）
1. **客户端上线日志不可见**：Release 构建 `LOG` 宏整体为 `void(0)`（MapleStory.h:77），
   客户端 LOG_INFO 仅 Debug 可观测；这是项目既定机制，未改全局宏（触碰零回归红线）。
   上线可观测日志以**服务端 slf4j INFO/WARN/ERROR** 为准。
2. **真机未验**：未启动客户端/服务端做点测，5 模式端到端发包-回包-DB 落地未实测。
   数量购买双击入口、重新上架 status=4 行的 UI 可达性为源码级保证，需真机确认。
3. 197 原始 AuctionHandler.java 源码在 `/e/project` 未找到（find 无结果），本轮纠错依据为
   DEEP-AUDIT-ANSWER.md:16-17 的逐字记载 + s9 现有 buy()/list() 范式，未凭空编造 197 字段。
4. `auction_shelf_meso` 配置键沿用既有 handleList 口径；重新上架保证金扣除与 s9 配置实际值需真机确认。

## 产物归属
按 lead 指令：未 git commit、未 package、未部署、未改 ItemParser、未同步 live 客户端 exe。

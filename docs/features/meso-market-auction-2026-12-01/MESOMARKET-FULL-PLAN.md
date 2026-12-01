# 金币市场完整移植 Plan（2026-12-01，用户拍板"完整移植"）

> 证据：282 jar有完整业务引擎(MESOMARKET-HARD-EVIDENCE.md)、192 IDA有完整客户端窗口逻辑、197无；s9有单连接事务范式(DBX已连)、opcode分表不冲突、live无UIMesoMarket.img需导入。本Plan一次性完整，计划确认后实现。

## 目标与非目标
- 目标：s9服务端金币市场(order book上架/撤单/领取/撮合/托管/税收) + 自研接包层(opcode/handler/packet) + 客户端窗口(192 CUIMesoMarketDlg逻辑+UIMesoMarket.img资源) + 数据一致性。
- 非目标：chromeless跨进程、其它货币种类；不自研撮合算法（照搬282引擎）。

## 任务分解（有序，含依赖）
### 1. 服务端业务引擎（照搬282 jar反编译逻辑）
- 1.1 新建 `MesoMarketOrder/Config/Store/Service`（org.gms.service.mesomarket），照搬282：`tms282_meso_market`(订单表：world/user/char/buy/price/count/tradeCount/receivedCount/escrowMeso/pendingMeso/pendingPoints/tax/state OPEN/FILLED/CANCELLED) + `tms282_meso_market_trade`(成交表 gross_meso/tax_meso)。
- 1.2 place(上架)：校验(enabled/taxRate/min-max price/count/dailyOrderLimit/maxOpenOrders)→escrow托管枫币→INSERT订单→撮合match。
- 1.3 match(撮合)：价格优先时间优先order book；事务单连接 setAutoCommit(false)：UPDATE挂单+INSERT成交+双方结算→commit/rollback（照搬s9 AuctionService.buyCount范式）；条件UPDATE防超卖。
- 1.4 cancel(撤单)：退escrow，ReentrantLock+事务；claim(领取)：pendingMeso/pendingPoints→背包/点券，补偿compensate。
- 1.5 onFieldEntry 进场恢复挂单；config 热更(GameConfig或json)。

### 2. 服务端接包层（282是stub，自研）
- 2.1 opcode：C→S 选 s9 RecvOpcode 空闲号(282用274但s9的0x112是S→C REMOVE_MIST，分表不冲突；仍选s9空闲段)，S→C 选 SendOpcode 空闲号(避开0x112)。
- 2.2 `MesoMarketHandler`：mode 3=上架/21=撤单/新增=领取/查询(282 stub仅3/21，我们补齐领取与查询)；逐字段available守卫。
- 2.3 `MesoMarketPacket`：open(book)/result/order list/claim result 发包，字段与客户端约定。

### 3. 客户端窗口（192 CUIMesoMarketDlg逻辑 + 282/192 img资源）
- 3.1 资源：192 XML `UIMesoMarket.img.xml`(21KB) 或 TMS282 `UIMesoMarket.img`/`UIGlobalMesoMarket.img`，orange-wz跨key转GMS导入live(§3.1)；节点 bidding(BuyMain/SellMain/button/edit)、afterBidding、popup_alertBox、Number。
- 3.2 新建 `UIMesoMarket.{h,cpp}`：参照192 CUIMesoMarketDlg反编译——单例、Buy/Sell两个Tab、税率、均价/最高/最低/自动价、输入价格与数量、上架/撤单/领取、交易列表。
- 3.3 入口：StatusBar或FeatureRegistry `@mesomarket`（参照auction入口 UIStatusBar.cpp:576/1197-1204 + FeatureRegistry.cpp:114）。
- 3.4 发包/收包：MesoMarketPackets/Handlers，与2.2/2.3对齐。

### 4. 数据一致性（重中之重）
- 事务：所有撮合/托管/撤单/领取单连接事务，条件UPDATE guard 防并发超卖/重复领取。
- 幂等：订单状态机 OPEN→FILLED/CANCELLED，领取标记received防重复。
- 异常回滚：DB异常 rollback + 物品/枫币不丢（escrow托管在订单里，失败退还）。
- 与背包一致：上架从背包扣物品+枫币托管，撤单/领取回背包，走现有 ItemFactory 原子链。

### 5. 数据库（用户2026-12-01拍板口径）
- **业务SQL全部落服务端脚本**：建表DDL不嵌java常量（282嵌在MesoMarketStore的做法在本端禁止），抽到 `gms-server/src/main/resources/db/migration/V1.11.34__mesomarket.sql`（Flyway随迁移部署自动执行→下次部署不丢正常业务SQL）。参照282 CREATE_ORDERS/CREATE_TRADES常量，带idx_book/idx_buy/idx_sell索引。
- **测试数据**：用户授权直接用dbx改库（按用例INSERT挂单/成交），SQL摘要脱敏归档到 evidence/。
- **DAO只读读写**：代码只做SELECT/INSERT/UPDATE业务，不CREATE TABLE。
- 版本号 1.11.34 取自现有迁移序列末位（比对 flyway_schema_history），如已被占用顺延。

### 6. 验证与产物
- 两端编译；真机：上架→撤单→领取→撮合→税收→进场恢复；live SHA核对；文档/evidence归档(jar反编译摘要+IDA伪代码+wire表)。

## 涉及文件（预估）
- 服务端：service/mesomarket/*(新)、net/handlers/MesoMarketHandler(新)、net/packets/MesoMarketPacket(新)、RecvOpcode/SendOpcode、dbx SQL。
- 客户端：IO/UITypes/UIMesoMarket.{h,cpp}(新)、Net/Packets/MesoMarketPackets.h(新)、Net/Handlers/MesoMarketHandlers(新)、UIStatusBar/FeatureRegistry入口、live UIMesoMarket.img。

## 决策已定（2026-12-01）
- Plan：用户确认按此一次性实现。
- DB口径：业务SQL落 `db/migration/V1.11.34__mesomarket.sql`（Flyway随部署，不丢）；测试数据用户授权dbx直接改库；代码DAO只读读写不建表。DDL由Flyway执行（等同用户授权迁移脚本入库）。

## 诚实边界
- 全部为源码/反编译/IDA证据；282客户端IDA锁死不可判定，用192窗口逻辑+282资源替代，已标注。
- 真机未验；撮合算法按282字节码+字段，运行时行为未点测。
- 并发会话会覆盖live exe，验收实时核SHA。

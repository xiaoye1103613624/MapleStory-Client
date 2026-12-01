# 金币市场完整移植交付（2026-12-01 17:05）

> 用户拍板"完整移植"+DB口径（业务SQL落migration、测试数据dbx改）。282 jar业务引擎可照搬、192客户端窗口逻辑可照搬、真像素源找到。源码/编译/DB/部署证据，**真机未验**。

## 已部署
- 客户端：全量Rebuild EXITCODE=0（删陈旧obj后clean rebuild），产物 `f93cc9c3b6f3caf6ccbcff2170e84c4dca230e153ea76c6ac222e74d4c05acad`，live SHA T+8s一致，备份 `_backup_mesomarket_20261201_170405\`。
- 服务端：compile+package EXITCODE=0，重启完成（端口8484 OPEN），Flyway V1.11.39 mesomarket success=1，两表建成。

## 三路实现
### 服务端（mesomarket-srv，javap逐方法取证零臆造）
- 业务引擎 org.gms.service.mesomarket.{Config,Order,Store,Service}：照搬282 jar javap字节码——place(校验+escrow托管+INSERT)、match(价格/时间优先+FOR UPDATE+条件UPDATE防超卖+commit/rollback)、cancel/claim(防重复received)/compensate/onFieldEntry。
- 接包层：Recv 0x3763 / Send 0x3763 BOOK+0x3764 RESULT+0x3765 ORDERS；MesoMarketHandler(mode3/21/22/23/24逐字段available守卫)+MesoMarketPacket+PacketProcessor；PlayerLoggedinHandler接onFieldEntry。
- DDL：`db/migration/V1.11.39__mesomarket.sql`（两表+索引，Java侧零CREATE，业务SQL随Flyway部署不丢）。
- 配置9键（meso_market_enabled默认false等）热更。

### 客户端（mesomarket-cli）
- 新增 UIMesoMarket.{h,cpp}(117/359行) 单例/2Tab/税率/行情/输入/盘口双视图/8按钮 + UIMesoMarketState.h + MesoMarketPackets.h + MesoMarketHandlers.{h,cpp}。
- 集成7处：UIElement Type/UI ESC/OutPacket 0x3763/PacketSwitch 3 opcode+handler/FeatureRegistry @mesomarket入口/vcxproj。
- 资源：真源 `Data\UIMesoMarket.img`(285KB,53/53真PNG,610×446)→跨key转GMS→live `Data/UI/UIMesoMarket.img`(285381B,sha f4f1b6c7)，probe 53/53 canvas+610×446真PNG。旧3350B空壳备份.shell.bak。

### 三次翻案（查全才破）
1. 业务引擎：源码grep=0≠没逻辑——藏在282 jar混淆包，javap反编译坐实完整引擎。
2. 像素源：Data/UI下是1x1壳，真像素在Data根目录285KB本体 + 扩展改动解包目录58张PNG。
3. LNK1120：不是代码错，是增量编译没编新cpp（obj缓存）——clean rebuild解决。

## 诚实边界（未做到/风险）
- **真机未验**：上架→撤单→领取→撮合→税收→进场恢复未点测/抓包；wire字段运行时未联调。
- **语义偏差（待用户确认）**：282 place()字节码只做枫币↔点券托管（deductMoney/deductMaplePoints），**无背包物品增删**——即282金币市场=枫币↔点券交易所，非"物品上架交易系统"。本实现按282照搬为点券交易所。若用户要的是物品上架，属需求变更需重拍板。
- BOOK只下发lastPrice，192的税率/均价/极值/自动价回退显示lastPrice（服务端扩展后精调，非阻塞）。
- config enabled默认false，需运维开启 meso_market_enabled 等功能才可见。
- 并发会话覆盖live exe，验收实时核SHA（本次 f93cc9c3）。未git commit。

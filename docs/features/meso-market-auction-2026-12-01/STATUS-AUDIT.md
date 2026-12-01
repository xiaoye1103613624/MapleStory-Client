# 金币市场 / 拍卖行 282 vs 本端 状态审计（2026-12-01）

> 用户问"282是不是有金币市场、拍卖行？移植了嘛？" 两路READ-ONLY审计（282取证 + 本端实现度），源码/配置/DB证据，未真机。

## 一句话结论
- **拍卖行：本端已移植且完整**（双端闭环、DB表已建、协议对齐192/197）——移植了。
- **金币市场：282有原生窗口资源但服务端协议未接通(用NPC脚本前端)；本端零实现，仅有一份孤儿PNG美术目录**——没移植。

## 拍卖行（本端=完整实现）
- 客户端 UIAuction.cpp/.h（UI:150-182画/255-355交互/101-103发包）、入口StatusBar拍卖按钮(UIStatusBar.cpp:576/1197-1204)+@auction(FeatureRegistry.cpp:114)；AuctionPackets.h 13模式发包、AuctionHandlers.cpp 5收包handler（逐字段available守卫/count上限1000）。
- 协议双向：C→S AUCTION_ACTION=0x3751(OutPacket.h:362)、S→C 0x3750-3754(PacketSwitch.cpp:479-483/932-934)，与服务端逐字段核对一致（invId 4B/8B分场景正确）。
- 服务端 AuctionHandler.java(377行，8真实分支+5 TODO模式)、AuctionService.java(35KB DAO)、RecvOpcode:241/SendOpcode:434-438/PacketProcessor:304。
- DB：auctionitems/auctionequipment 表真实存在（DBX只读查）,Flyway V1.11.29__auction.sql success=1 installed_on=2026-11-25。
- 已知缺口（非空壳）：5模式TODO(离开1/重上架11/购买数量21/出售窗口50/完成窗口51)、回包不含197全量装备字节(简化图标)、频道迁移/税务邮件缺。
- 282对照：Tms282AuctionHandlers.java CP013B/LP0A96协议级完整；客户端**无UIAuction.img**(182img全量过滤)，靠AuctionPreview地图+NPC入场。

## 金币市场（本端=零实现）
- 282：客户端有 UIMesoMarket.img + UIGlobalMesoMarket.img 原生窗口资源（Number/bidding/afterBidding/popup等完整节点）；服务端 MesoMarketService.java(15-30楓點交易所order book escrow/tax/claim)完整，但**第27-29行原文"native 282 meso-market window is NOT wired (no 282 opcode; LP0341 layout differs from 265)"** → 前端实际是NPC脚本 `data/scripts/content/expand/menu/交易中心/楓點交易所.py`，MesoMarketHandler.java仅25行stub。
- 192：有 UIMesoMarket.img.xml + Etc/AuctionData.img.xml + DB表(auction/frm等)，原生窗口。
- 本端：客户端IO/Net/Util grep MesoMarket/金币市场 = 0命中；服务端1572文件0命中；DB无meso/market表。唯一资源 `E:\MXD\扩展改动\UIMesoMarket_金币市场.img` 是**目录**（58 PNG/584KB，纯美术切片未接入，非二进制img）。
- 结论：282自身金币市场就是"原生资源+脚本前端"形态（原生协议未接），本端完全未移植。

## 诚实边界
- 全部源码/配置/DB静态证据，未真机点测/抓包；真机可用性未验。
- DB仅SELECT只读查询。

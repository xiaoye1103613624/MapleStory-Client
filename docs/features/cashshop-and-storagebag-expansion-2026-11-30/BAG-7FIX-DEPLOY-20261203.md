# 扩展背包7项修复部署（2026-12-03 00:21）

> 用户截图（23:31/23:36当前端，live SHA 31e1ab77）列7项。两路并行取证+实现，统一编译部署。真机未验。

## 已部署
- SHA d6a42722b3355355bf5283029a8f3c89806cda5d37be7d4ca25f1dd1c4a3fa4f，T+8s一致，备份 _backup_bag7fix_20261203_002144。
- 产物时间00:20:55晚于所有源码(最晚00:00:39)，UIBagWindow/UIStateGame/UIItemInventory三文件均编译(日志421行命中)，error=0。

## 7项根因→修复（两路）
### UI路（bag-ui-4fix）
1. **tab无标签名**：非贴图问题——MCP导出Item/Tab/disabled/0=26x14 PNG肉眼"装备"，旧cpp:372-378先画字、:443后画不透明Tab0底板盖住；原生UIItemInventory.cpp:569→590-599先底板后字。修：cpp:498 draw_buttons后:500-509叠文字。
2. **卷轴数量0**：服务端PacketCreator.java:653 quantity=item.getQuantity()←DB V1.0.17:43 DEFAULT 0；客户端ItemData.h无默认数量API。修：cpp:358 (kind==0||quantity<=0)?-1:quantity 隐藏误导性0（非补真实数量，真源头在服务端DB落库）。
3. **未开槽无占位**：MCP穷举各img无X/lock节点；修：cpp:412-440按i<slot_limit区分，已开白框、未开暗底+灰X。
4. **按钮看不清/溢出**：旧黑底0.38+3字塞22x13溢出；live UIWindow.img/Item有原生12x12四态BtSort/BtGather/BtFull/BtCoin。修：cpp:148-169加载原生图标、:473-493居中绘制、:536-545文字兜底不透明底+单字符A/S/M/+。

### 拖拽路（bag-drag-equip-impl，agent报failed但代码已落盘+日志error=0）
5. **双向拖拽失效**：UIStateGame.cpp:295-330 drop_icon加扩展背包来源专用路由（from_storage_bag判定+BAGWINDOW/ITEMINVENTORY白名单）。
6. **抓起无法丢弃**：同上路由使drop_on_stage能触发。
7. **双击穿戴**：UIBagWindow.cpp:549-565加two-step equip（WITHDRAW后update轮询item到EQUIP背包，send EquipItemPacket）；:801-835双击装备判定+is_cash；UIItemInventory新增find_item_slot/equip_slot_for_item。
- **未实现**：卸下装备自动回扩展背包原槽——服务端无direct-equip/回槽action，客户端无法可靠区分穿上/卸下，按不臆造协议原则列服务端依赖。

## 诚实边界
- 真机未验：全部源码/资源/编译/部署证据，未点测tab名/拖拽/双击/占位/按钮。
- 卷轴数量0是"隐藏0"，真实堆叠数需服务端修DB落库（未改服务端）。
- 按钮用原生12x12图标无文字标签(A/S/M/+)，要完整字样需新贴图。
- 卸下回槽未实现（服务端依赖）。
- 验收实时核SHA(本次d6a42722)。未git commit。服务端未改。

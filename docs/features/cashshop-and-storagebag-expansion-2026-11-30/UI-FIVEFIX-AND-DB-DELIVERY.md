# 扩展背包5项UI修复 + storage_bag_slot建表（2026-12-01 15:01）

> 用户贴5项真机UI问题截图 + storage_bag_slot缺失报错。两件事一次性处理完。源码/编译/DB/部署证据，真机未验。

## A. 5项UI修复（SHA 99d3fdbd 部署）
1. **不吸附**：根因 UIBagWindow.cpp:156-158 吸附 UIEquipInventory（装备窗），截图左侧"现有道具"=UIItemInventory。修：include+get_element 改 UIItemInventory，anchor_right_of_box（cpp:169-186）。
2. **标签偏下**：orange-wz 实测 Bag.img/backgrnd 207×248，红线 y41-43、上方浅色矩形 y22..40 中心31；plate 18高→y22、label 12高→y25（cpp:246-262），命中区同步。
3. **无滚动条**：加真 Slider(Basic.img/VScr4, thumb15×13, x=188, vertical 50..220, 动态setrows)，接通 draw/send_cursor/send_scroll/remove_cursor；删翻页按钮（h:34/71-75/113-118, cpp:132-152/254-273/329-331/419-478）。
4. **四按钮间隔**：实测 BtFull/BtSmall/BtSort/BtGather 全12×12，固定 pitch20 不符；按宽12+gap4 从右往左重排，FULL/SMALL W-51→W-47（UIItemInventory.cpp:330-333/2175-2176）。
5. **BT_BAG重叠**：BtOreBag 25宽@W-71 占 W-71..W-46 与 FULL@W-51 重叠5px；BT_BAG→W-76（25宽+gap4），三处同步（构造expanded/collapsed+set_full）。

按钮尺寸表（orange-wz实测）：BtFull/BtSmall/BtSort/BtGather=12×12；BtOreBag=25×12；VScr4 thumb=15×13。try_maple_btn传左上角即左缘（MapleButton.cpp:30-52）。

部署：全量Rebuild EXITCODE=0，产物 `99d3fdbd0806f2597d85320e8c1e6be312cbd844f51fdad80bfebb9e82c73faa`，live SHA T+8s一致，备份 `_backup_bagui5_20261201_145946\`。

## B. storage_bag_slot 报错处理
- 报错 `Table 'beidou.storage_bag_slot' doesn't exist` = 上轮交付标注的"建表待办"（DAO设计降级默认5+WARN，非新bug）。
- 用 dbx MCP（localhost/beidou MySQL）执行 `resources/db/extensions/storage_bag_slot.sql` 的 CREATE TABLE IF NOT EXISTS（幂等、只建新表不碰既有表）；SHOW COLUMNS 验证：characterid int PRI / kind tinyint PRI / slotLimit int DEFAULT 5。
- 服务端重启：端口8484 OPEN，日志 `storage_bag` WARN=0（表被正确读取），启动完成。
- 扩充(1000点券+5格)持久化现在生效。

## 诚实边界
- 真机未验：5项UI需当前端截图复验；扩充扣费/持久化需真机点测。
- 标签y=31中心基于背景板像素扫描，主观1-2px微调需真机复核。
- 并发会话曾覆盖live到b69e5f86（怪物手册版），本次已重新部署99d3fdbd，验收时实时核SHA。
- 未git commit。

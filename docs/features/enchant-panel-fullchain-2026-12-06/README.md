# 强化面板全链路补齐（UIEnchantUnified，2026-12-06）

## 需求
用户："强化面板没闭环为什么不做？都要做" —— 补齐装备图标显示/结果区/前置校验/概率消耗展示。

## 业务流程（现状→目标）
- 现状：双击魔方/星星/卷轴开 UIEnchantUnified；装备图标画在 item_lt+(8,8)=(17,40)（窗口左上外，截图装备槽空）；结果只有一行"强化成功"；无前置校验；概率/消耗无展示。
- 目标：装备图标按 280/282 权威锚点显示；结果区显示回包潜能/星力数值；缺装备不发无效包；概率/消耗如实标注回包无字段（不臆造）。

## 修改点（逐条）
1. `IO/UITypes/UIEnchantUnified.h`：加 `item_icon_pos/item_name_pos`（权威 166,112 / 200,155）、`equip_name`/`result_detail` Text、扩展 `apply_result(result,p1,p2,p3,star)`。
2. `IO/UITypes/UIEnchantUnified.cpp`：构造读 `item/vector:itemIcon`/`vector:itemName`；draw 用权威坐标画图标+装备名+结果区；send_icon/doubleclick/E键同步装备名；apply_result 显示"★N 潜能x/y/z"；send_action 缺装备提示不发无效包；清理3条DBG日志。
3. `Net/Handlers/WaveAShellHandlers.cpp`：0x371E 的 p1/p2/p3/starForce 传给 UIEnchantUnified（原丢弃）。
4. 权威坐标来源：280/282 `Enchant.json` `item/vector:itemIcon(_x=166,_y=112)`、`vector:itemName(200,155)`（JSON结构化实测）。

## 概率/消耗为何不显示（如实）
服务端 `PacketCreator.sendEnhanceResult`(PacketCreator.java:8331) 回包字段=action/result/equipSlot/5潜能/spark/soul/starForce/vicious/slots，**无概率/消耗字段**；客户端发包(EnhanceActionPacket)也不带预览。按"禁臆造"不作假展示。若要概率/消耗 UI 需改协议（服务端+客户端），属另立项。

## 验证
- MSBuild Release/x64/v142 全量 Build EXIT=0（0 error）。
- live exe SHA `67229d7c4496252ddb2b53cb` == 编译产物，实时核对一致；编译晚于并发提交9404ea82，含其全部功能。
- 原子提交：a91254e4（功能）+ ea4cf2d6（日志清理）。
- **真机未验**：装备图标/结果区/前置校验需重开客户端点测。

## 回滚
备份 `MapleStory.exe.bak-enchfull-20261206`（覆盖前 53e37d95…）。

# 扩展背包4项+丢弃守卫交付（2026-12-05 16:35）

> 用户4项：WITHDRAW指定空槽顺延/同道具不叠加/两背包交换/卡片iconRaw + 追加"扔道具应和角色背包一样"。三路RCA审计+实现。真机未验。

## 已部署
- 客户端 SHA 9c998aaa57543a7e9a9a7efcc8f996356eb03956c0d4e6d02a5286f0d98e4aae，T+8s一致。
- 服务端 jar 8998838e41030ccd（16:35，含合并/交换/丢弃守卫/NPE等全部服务端改动）——**服务端重启由用户执行**。

## RCA根因（行号级）
1. **WITHDRAW指定空槽顺延**：placeInInventory:121先addFromDrop(已有同类未满栈会合并、item.position被改)再move，:125目标空return true提前返回→落firstFree/已有栈不到指定格。
2. **同道具不叠加**：StorageBag.storeAt:278-280占用槽一律拒绝(D1=A)，无同类合并分支→回滚。
3. **两背包交换**：同根因storeAt占用拒绝+无swap→回滚="什么都没发生"。
4. **卡片iconRaw**：UIBagWindow.cpp:415用get_icon(cash)而非全仓统一get_display_icon(id)，卡片cash=false拿通用icon。
5. **丢弃野路子**：UIBagWindow.cpp:383-389 drop_on_stage只有一行drop_stage(kind,slot,0)整栈扔，绕过原生UIItemInventory.cpp:2396-2450三层守卫(cash拒绝/untradable确认/数量弹窗)。

## 本轮实现（三路）
### 服务端（bag-srv-merge-swap + bag-drop-guard）
- ①指定槽：Inventory.java:246 addItemAt指定槽落位；InventoryManipulator.java:205 addFromDrop指定槽重载(越界/占用/超slotMax退回原路径)；placeInInventory:121三路径分流，目标空走新重载。
- ②合并：StorageBag.store(item,slotMax):263先扫同类未满栈合并；storeAt(item,slot,slotMax):308同类合并；slotMax由handler:294-295用ItemInformationProvider.getSlotMax传入。
- ③交换：handler case2:293预取occupied；:302容量检查改仅occupied==null；swap伪码:319-330(合并/异类交换/B回原invSlot)，复用action2不改wire。
- ⑤丢弃：dropStage:145-175加cash兜底硬拦(:156-163防绕过action8明文包)；untradable按原生"确认后可丢"不硬拦(蓝军修正初版回归)。
### 客户端（bag-card-icon-fix + bag-drop-guard）
- ④iconRaw：UIBagWindow.cpp:418改get_display_icon(it.itemId)，与全仓20+处/原生背包:657统一。
- ⑤丢弃三层守卫：UIBagWindow.cpp:378-443重写drop_on_stage——全值捕获(防UAF)、ItemData查is_cash/is_untradable、cash→UIOk拒绝、untradable→UIYesNo确认、count>1→UIEnterNumber数量框(max=count)、确认发drop_stage(kind,slot,qty)。

## 蓝军自检
- 丢层①UAF：全值捕获无this ✔ ②弹窗期关窗安全、物品移走静默return；残留风险slot被复用丢错物(同原生,真机验) ③qty边界max=count ✔ ④drop走action8/withdraw走action1不交叉 ✔
- 蓝军抓到并修正：初版服务端硬拦untradable会让确认后仍丢不掉→改只硬挡cash。

## 真机未验/边界
- 5项均源码+编译级证据，未真机拖拽/丢弃发包。
- 快照未加untradable(改ItemData本地查询,零wire改动)。
- 本轮服务端改动未commit；服务端只编译打包未启动。
- live SHA实时核(本次9c998aaa)。

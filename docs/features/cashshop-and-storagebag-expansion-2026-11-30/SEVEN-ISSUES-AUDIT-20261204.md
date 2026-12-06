# 扩展背包7项审计（2026-12-04 22:00，三路READ-ONLY）

> 用户7项：①5按钮高低不平/间隔 ②金币扩容按钮灰+确认不扩容 ③2装备移不动 ④拖到空槽顺延 ⑤数量弹窗文案错 ⑥弹窗布局不居中 ⑦飞镖等消耗放不进。真机未验。

## 关键更正：仓库归属
- 真机跑 s9（gms-server/target/classes，jar ef115170）。
- 扩容审计路误看主仓 BeiDou-Server（211行，无case7）得"无EXPAND"结论——**作废**。
- s9 BagWindowHandler.java 355行，**有** case6 SORT/case7 EXPAND(:306-327扣1000点券+5格+DB持久化+回滚)、StorageBag.slotLimit/expand(:318-328)、StorageBagSlotDAO。

## ① 5按钮不齐（UI布局路，file:line）
- UIBagWindow.cpp:67-70 ACTION_X={127,143,159,175} y=4 12×12；BtCoin实测14×14塞进12×12框→左/上溢1px(y=3)；close@(191,3)。四动作y4+coin y3+close y3叠加=高低不平。
- 修：BtCoin缩放12×12居中(cpp:524-527)；间距16px与原生UIItemInventory.cpp:285-293一致，勿动ACTION_X。close若强行同高改(191,4)会与原生分叉1px。

## ② 扩容断点（s9真实代码需重查）
- 客户端BT_EXPAND(UIBagWindow.cpp:1037-1071)→UIYesNo→BagWindowPacket::expand(action7)发送链完整。
- s9服务端case7存在(:306-327)。**真断点待查**：快照字段错位——客户端WaveAShellHandlers.cpp:3508-3529读slotLimit在kind后short；服务端PacketCreator.bagWindowSnapshot需核对写字段顺序是否一致。若错位则"扩容了但客户端slot_limit镜像不刷新"=看起来没扩容。
- 金币按钮灰：sync_action_buttons:574 set(BT_EXPAND, slot_limit>=96)；slot_limit来自snap.slotLimit(WaveAShellHandlers.cpp:3510)。若快照错位读到物品数→装越多越易灰。客户端无点券数据源，灰与点券无关。**待s9快照逐字节核对**。

## ③ 2装备移不动（存入路）
- DB characterid=1 type10仅2行itemid=1002357 position=0/1 quantity=1，非负槽非qty0。可能move(from,to)在from==to/越界NO-OP却changed=true假象(BagWindowHandler.java:260-265)；或UNEQUIP_RETURN内存映射重启丢失。真机对象未确认。

## ④ 拖到空槽顺延（UI布局路）
- 客户端deposit(BagPackets.h:47-53)不传目标槽；UIBagWindow.cpp:734-740 do_deposit只捕获kind/invSlot，丢掉目标s；且空槽时filtered映射idx>=size直接return false(:706-707)。
- 服务端s9 OreStorage/StorageBag.storeAt目标非法→storeMerge→firstFreeSlot顺延。
- 修：wire加targetBagSlot+客户端传目标槽+空槽映射修正（**跨端协议变更需双端一起发**）。

## ⑤⑥ 数量弹窗（UI布局路）
- 文案：UIBagWindow.cpp:740 DEPOSIT用inventory.drop_quantity"要丢弃多少个？"语义错；新增storagebag.deposit_quantity"要移动多少个？"(zh/en ini)。
- 布局：UIEnterNumber实在UINotice.cpp:237-300；numfield_pos.y=panel_bottom()+10固定偏移致光标偏下约8px；BTN_H=19可能骑到输入行。改( bottom.height()-16)/2居中 + 按BtOK2实测帧高下压(orange-wz待验)。同类弹窗UIEnterString/UIShop/UITrade/UIStorage/UIMerchant需一并核查。

## ⑦ 飞镖等消耗放不进（存入路）
- 服务端s9 StorageBag.accepts kind1=isScrollBagAllowed只认203/204/白卷2340000；飞镖207段、弓箭2060、弩箭2061、子弹233、药水2000段、食物2010/2020全被拒。
- 客户端按背包类型(InventoryType首位2→kind1)。两套口径冲突，需用户拍板A按背包类型 vs B保留用途分类放宽消耗栏。

## 待用户拍板
1. ⑦分类口径：A按背包类型 vs B用途分类放宽消耗栏(含飞镖)。
2. ④wire是否允许双端协议变更(targetBagSlot)。
3. ⑤弹窗文案字面：移动多少/存入多少。

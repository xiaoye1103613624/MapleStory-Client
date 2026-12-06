# 扩展背包7项修复交付（2026-12-04 22:31）

> 用户7项。三路审计+两路实现。真机未验。

## 已部署
- 客户端 SHA 437f368b89fe534a33fb21cd46bf531d52d5d5c73555cd1a9190c2ff4167527d，T+8s一致。
- 服务端 jar c9ab4194016deca3（22:31，含全部服务端改动）——**服务端重启由用户执行**。

## 关键更正：仓库归属
- 扩容审计路误看主仓BeiDou-Server(211行无case7)得"无EXPAND/快照错位"结论——**作废**。真机跑s9(355行有case7+slotLimit+expand)，快照PacketCreator:646-656与客户端WaveAShellHandlers:3504-3529逐字节对齐。

## 7项修复
### 客户端（bag-client-7fix + lead补2处）
1. 5按钮：BtCoin 14×14缩放12×12居中(cpp:521-552)，与其余按钮y4同高；ACTION_X未动(16px与原生一致)。
2. 弹窗文案：UIBagWindow.cpp:783用storagebag.deposit_quantity"要存入多少个？"(zh:2144/en:2108)。
3. 弹窗布局：UINotice新增field_row_y()(.h:57-60/cpp:170-178)垂直居中，UIEnterNumber构造cpp:271+update cpp:315同表达式，UIEnterString cpp:448一并收口；orange-wz实测BtOK2=47×19坐实BTN_H=19不改。
4. lead补：draw层金币按钮灰判据(cpp:520)从at_capacity改与sync同源(i==3→slot_limit>=HARD_CAP)；EXPAND_HARD_CAP 96→192(服务端game_config实测)。
### 服务端（s9）
5. wire：case2 DEPOSIT加读第4short targetBagSlot(BagWindowHandler.java:229-237)；StorageBag.storeAt(item,slot)按槽存(:213+)；client BagPackets.deposit加targetBagSlot+空槽映射(UIBagWindow.cpp:749-781)。
6. accepts改按背包类型(itemId首位1装备/2消耗/3设置/4其他/5现金,StorageBag.java:346+)：飞镖207/药水2000/子弹233等消耗品现在能进消耗栏。
7. 扩容：s9 code7主链路本就完整(DB kind4已扩到10证明)；本次修客户端灰按钮判据+hardCap漂移。

## 决策落实
①按背包类型分类 ②允许wire变更加targetBagSlot ③文案"要存入多少个？"。

## 真机未验/边界
- wire是跨端协议变更，两端都改了(一起发版)；旧客户端若只发2short，服务端targetBagSlot=-1走末尾追加零回归。
- 空槽映射：StorageBag.items紧凑list无null洞，拖到"空槽"=末尾追加(storeAt slot>=size退store)；占用槽按move语义插入。
- 数量拆栈仍按整栈(服务端case2 amount=min(qty,quantity)但removeFromSlot整件标志true)，非本轮范围。
- 2装备移不动未定死(疑似move NO-OP changed=true假象/测试残留)，需真机确认对象。
- 未git commit。live SHA实时核(本次437f368b)。

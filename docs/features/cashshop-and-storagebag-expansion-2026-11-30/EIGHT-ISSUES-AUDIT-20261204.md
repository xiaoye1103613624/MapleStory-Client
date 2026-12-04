# 扩展背包8项第二轮审计（2026-12-04 23:35）

> 用户8项：扎昆头盔2件/空槽顺延未生效/5按钮高度/同窗移动跑角色背包/吸附跟随/弹窗布局/移入数量不符。三路READ-ONLY审计，反转假设全部命中。真机未验。

## 决定性发现：上轮多处修复打偏靶子
1. **空槽顺延**：我加了targetBagSlot，但StorageBag.items是紧凑list(slot=下标无null洞)。拖到"第10格"传9，storeAt的min(9,3)=3→插第4格。数据结构无法表达"留空放到第10格"。targetBagSlot从根上无效。
2. **同窗移动跑角色背包**：本窗MOVE分支空槽`return false`(UIBagWindow.cpp:735)→UIStateGame认为本窗拒收→把图标交给角色背包窗→发WITHDRAW。拖到占用格正常、空格就"取出"，所以时好时坏。
3. **移入数量不符**：真凶是共享对象别名——整栈存入toStore=原件引用，removeFromSlot把它减到0，storeAt归一化(StorageBag.java:234)成1→N件变1件。用户猜的fromDrop参数完全打偏（第5参是fromDrop不是整件标志）。
4. **5按钮高度**：上轮缩放BtCoin到12×12没生效真因=漏看origin——BtFull等origin=(6,6)中心锚、BtCoin origin=(0,0)左上锚，DrawArgument rlt=pos-origin→三按钮画在y=-2..10、BtCoin/close在y=3..15，中心差5px。注释坐标全错。orange-wz像素实测。
5. **扎昆头盔2件**：在角色背包(type=1 position0/1)，不在扩展背包；扩展背包只开kind=4(特殊)，kind0装备tab无slotLimit行。穿戴件104393 position=-1被scanCandidates排除。
6. **扩容确认不扩容**：服务端日志23:28-23:36全action=0/1/2无action=7、无EXPAND记录；DB kind0-3无slotLimit行。代码路径全通、cap192点券足拦不住5→10→最可能客户端YES回调没发包(需真机日志)。
7. **弹窗布局**：field_row_y用bottom.height()=84居中→field落y34..49压在深色带；s_line实测白框y14..28、按钮白区y42..77。确切坐标：FIELD_H=12+return panel_bottom()+15+x19宽225；button return panel_bottom()+50。
8. **吸附跟随**：构造期anchor只算一次，update()无重锚；宿主enable_full改dimension后不跟随。方案：update检测宿主dimension变化重锚(保留用户拖动保护)。

## 构建链核查
- live SHA c1640c7d(22:54)含storagebag.deposit_quantity但不含targetBagSlot日志——外部会话覆盖，版本混乱常态。源码里我的改动全在。
- 服务端两处修复(accepts按类型/storeAt)仍是unstaged，随时被checkout回滚=残留风险。

## 待用户拍板
1. 空槽：稀疏化存储(真支持任意空槽,大改) vs 接受"空槽=追加末尾"+UI改提示(低成本)。
2. 扩容：需真机抓双端日志确认action7发没发。
3. 扎昆头盔：确认是要"存入"还是移动扩展背包已有的。

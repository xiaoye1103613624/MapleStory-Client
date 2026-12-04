# 扩展背包8项第二轮交付（2026-12-05 00:20）

> 用户8项。三路审计(反转上轮错误靶子)+三路实现。真机未验。

## 已部署
- 客户端 SHA 4763ee7b58281198a76c2f97193ab0e682957aa78da67b650b150ae96c12dc6a，T+8s一致。
- 服务端 jar a44ffe4598f34a0f（00:20，含稀疏化+V1.11.45 DDL，jar内核对V1.11.45=True）——**服务端重启由用户执行**。

## 上轮修复打偏靶子（本轮反转纠正）
1. 空槽顺延：加targetBagSlot无效——紧凑list无null洞，min(9,3)=3必然插第4格。→本轮稀疏化。
2. 同窗移动跑角色背包：本窗MOVE分支空槽return false(:735)→图标让给角色背包窗发WITHDRAW。→改空槽落末尾。
3. 移入数量不符：共享对象别名——整栈toStore=原件引用，removeFromSlot减到0，storeAt归一化成1，N件变1件。→需修(BagWindowHandler:250-251 始终copy)。
4. 5按钮高度：漏看origin锚(BtFull origin6,6中心锚 vs BtCoin 0,0左上锚)，rlt=pos-origin致中心差5px。→按origin重算pos。
5. 扎昆头盔2件在角色背包type1 position0/1，不在扩展背包。→kind0开格。
6. 扩容确认不扩容：服务端日志无action7，客户端YES回调代码完整→疑似live版本不含该代码/点取消，需真机抓日志。
7. 弹窗布局：field落y34-49压深色带，s_line白框y14-28/按钮白区y42-77。→按像素对齐。
8. 吸附跟随：构造期anchor一次，update无重锚。→检测宿主dimension变化重锚。

## 本轮实现（三路）
### 稀疏化（bag-sparse-impl，最大改造）
- 服务端StorageBag List<Item>→TreeMap<Integer,Item>(slot→Item稀疏)；store/storeAt/restore/takeOut/move/sort/merge/load/save全改按slot；load脏数据防御；PacketCreator签名List→Collection(字节零改)。
- 客户端UIBagWindow rebuild_icons按it.slot-page*25定位网格；send_icon/tooltip/double/right/page全按真实slot。
- wire零改、DB零改(文档反转假设)。4决策点按推荐A(占用槽拒绝/SORT填洞/MERGE留洞/搜索原位留空)。
- 两端编译过(蓝军自查3个P1当场修)。
### UI/头盔（bag-ui-helmet-fix）
- V1.11.45 INSERT IGNORE (1,0,5)装备tab开格(脚本未执行)。
- 5按钮按origin重算pos+ACTION_Y 3，全落y3..15同高；弹窗field_row_y/button_row_y按像素对齐(ENTERNUMBER走+50、YESNO/OK保留原段内居中零回归)；吸附update检测宿主dimension重锚。
### 扩容回调（lead自查）
- UIYesNo YES回调代码完整(UINotice.cpp:240-242→expand().dispatch():1113)，服务端无action7=真机版本/点击问题，非代码，需真机抓日志。

## 决策落实
稀疏化真支持任意空槽/头盔存入kind0/扩容查回调(代码完整待真机)。

## 真机未验/边界
- G5终裁未做：拖卷轴到空槽9双端日志(targetBagSlot=9+快照slot=9+截图)——候选完成非已验收。
- 稀疏化改SORT紧凑化会改item slot(D2=A)，影响unequip归还原槽记忆(内存态重启本就丢)。
- DDL V1.11.45待Flyway执行；未执行DML。
- 扩容action7真机未定位(需抓日志)；UIEnterString几何改动的真机裁剪未验。
- 服务端两处历史修复已commit 5478ee10防丢；本轮稀疏化改动未commit。
- live SHA实时核(本次4763ee7b)。

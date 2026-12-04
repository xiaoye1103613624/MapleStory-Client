# 扩展背包第9轮修复 + 5/6转NPE修复（2026-12-03 23:03）

> 用户截图（22:39当前端）+ 服务端NPE堆栈。真机未验，需重登+重启服务端。

## 一、5/6转打不死怪/普攻——P0真根因（有堆栈）
- 堆栈：NPE attackEffectStati is null @ AbstractDealDamageHandler.java:593。
- 根因：VSkill专用加载器漏设 monsterStatus（同moveTo模式）→getMonsterStati()返回null→:593.isEmpty()崩。
- 修复：StatEffect.java VSkill加载器加 `ret.monsterStatus=new EnumMap<>(...)` + 同类防御 `ret.statups=new ArrayList<>()`。
- 编译打包：jar db061c0c3936f1b9（22:50），**服务端重启由用户执行**。

## 二、扩展背包9项修复（客户端 SHA 15fd2c92）
### 拖拽真根因（第9轮，前3轮改路由无效）
- 实证：Icon getter判定方向本来对（扩展背包tab=NONE、角色背包tab=真实tab），前三轮改drop_icon路由是无效劳动。
- 真断点：坐标契约——拖动图标按cursor-cursoroffset画（视觉中心偏~30px），但drop_icon命中(is_in_range/get_front)与UIItemInventory::send_icon:1376落点都用未修正原始cursor，只有UIBagWindow:662修正。
- 修复3处：UIStateGame.cpp drop_icon命中判定2处改用 `icon.get_drag_drop_point(cursor)`=hit；传send_icon仍用原始cursor（各窗内部修正，避免二次偏移）；UIItemInventory.cpp:1378 send_icon落点补droppt修正。
### UI五要素（bag-ui-5fix）
1. 按钮tooltip：cpp:746-825加action_at命中+show_text悬浮说明(key storagebag.tip.*)。
2. 按钮越界/间距：ACTION_X={127,143,159,175}、12×12、中心距16、对齐原生不越界。
3. **EXPAND真生效根因**：atCapacity语义用反——服务端StorageBag:159 isAtLimit=道具装满，客户端旧:528当成扩槽到顶置灰→装满后按钮永远点不动。修：判据改 `slot_limit>=96`。
4. 确认框带tab分类名+达顶提示(capped key)。
5. 未开槽占位改原生 Item/disabled 32×32贴图（MCP实证），缺图回退自绘。
### 拖拽自动切分类：未实现（需求缺口，DEPOSIT kind取当前tab非itemId用途）——留待确认是否要做。

## 部署
- 客户端 SHA 15fd2c9247ab36dc99f4083d2bf0d0129b3b7d299943f666b1eaeaf0997520bc，T+8s一致，备份_backup_bag9fix_20261203_230346。产物23:03:08晚于所有源码，三文件均编译，error=0。
- 服务端 jar db061c0c（NPE修复），**需用户重启生效**。

## 诚实边界
- 真机未验：客户端需重登看tab tooltip/按钮/EXPAND/占位/拖拽；服务端需重启验证NPE后打怪。
- 拖拽坐标修复是代码实证的结构性缺陷，是否真机"完全不通"唯一原因需真机LOG确认（抓UIBagWindow grab/deposit、UIItemInventory withdraw三条LOG）。
- 5/6转技能数量、6转只1个是技能赋予数据问题，与NPE无关，另案。
- 未git commit。live SHA实时核（本次15fd2c92）。

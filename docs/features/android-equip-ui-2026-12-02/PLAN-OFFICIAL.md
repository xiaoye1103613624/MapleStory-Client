# 机器人官方形态开发文档（2026-12-02，用户拍板）

> 用户拍板"官方形态：装备栏Android页签"。取证坐实官方/TMS282机器人=角色第二套装备栏(7/14槽+心脏)，非独立实体。PLAN-F8.md(私服版)作废。按新准则：证据→文档→实现。真机未验。

## 一、权威证据（IDA+WZ+服务端源码，非想象）
- **IDA 192** `CAndroidTab::InitEquipItem()`@0x1202cb9：遍历bodypart **1200..1206(7槽)**，从玩家角色数据CWvsContext::GetCharacterData取值，画在UIWindow4.img/Equip/Android/Slots/%d。=装备栏tab。
- **TMS282服务端** `Android.java` extends Life但每角色单例(owner.getAndroid()==this)，7件从owner equipped读；ANDROID_VISIBLE默认关(生成地图实体会让282客户端崩溃)。无BotManager。
- **官方**：机器人本体+机械心脏两件装备才登场，走角色菜单，无独立多开。
- **结论**：s9正确形态=角色装备栏Android页签，复用EquipSlot 1200-1206+HEART(61)，零新服务端架构。

## 二、当前实现与差距（file:line）
- UIAndroidEquip.h:46-63 SLOTS=ANDROID1..7(1200..1206)+HEART(61)共8格，CELL=40×39——**槽位集合已对官方7+心脏**。
- UIAndroidEquip.cpp:30-48 shell=Equip/backgrnd2(214×256)、bg=Android/backgrnd叠层；:60-79 cells坐标全在窗口内(换算1200=(87,6)…1206=(46,170))。
- **真正根因** cpp:96-97 `if(dim.x()<=1&&dim.y()<=1) continue` 把1×1 inlink/outlink锚点槽(1200..1205)全跳过→只有1206真画布被画→"6槽无底框、图标浮着"。
- 192权威Slots：1200→Equip/Slots/1、1201→/9、1202→/2、1203→/5、1204→/6、1205→/7（全1×1锚点指向真40×39画布），1206(-55,-214)唯一真画布。背景backgrnd2 214×256 origin(-9,-44)。

## 三、实现任务（按官方形态，一次性）
1. **修槽位渲染**：cpp:96-97 对1×1锚点槽，从inlink/outlink目标(Equip/Equip/Slots/N)解析真40×39画布绘制，不再continue。资源缺失时灰框兜底不崩。
2. **14槽(可选，TMS282)**：TMS282扩到1200..1213+hair/face/skin，但用户要"官方形态"——先做7+心脏(192口径)，14槽作为扩展标注，不强行(1210..1213 x=-5越界需扩背景)。**本版按7+心脏闭环**。
3. **默认展开**：h:174 android_panel_open=false→是否默认展开(用户"看不到"的直接原因之一)——按官方tab切换逻辑，从装备栏tab进入而非默认弹出，保持toggle。
4. **资源核实**：orange-wz probe live/192 `Equip/Equip/Slots/1..12` 真40×39画布有无；无则从192跨key导入(§3.1 batch_convert_key verify)+probe。
5. 零回归：不影响现有7槽侧栏开关、角色背包。

## 四、验证门禁
两端编译(客户端独立OutDir)、resource probe、live SHA核对、真机截图验收7槽底框+图标。真机未验标注。

## 五、不做（明确边界）
- 不做BotManager/独立实体/私服F8窗(PLAN-F8.md作废)。
- 不做14槽越界扩展(本版7+心脏)。

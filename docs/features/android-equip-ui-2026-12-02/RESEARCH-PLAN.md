# 机器人装备UI槽位修复 · 取证与开发文档（2026-12-02）

> 用户截图（当前端，live SHA ca45cb23）：机器人UI大头像预览+槽位散乱/不在UI中。要求"UI定位参考高版本布局，看机器人任务涉及哪些位置"。先IDA/WZ取证（新准则），再实现。真机未验。

## 一、证据（orange-wz实取 + 权威参考文件，非想象）
### 当前实现（file:line）
- UIAndroidEquip.h:46-63：SLOTS=ANDROID1..7(1200..1206)+HEART(61)共8格，CELL=40×39。
- UIAndroidEquip.cpp:30-48 shell=Equip/backgrnd2(214×256)、bg=Android/backgrnd叠层人影，overlay_off=(38,25)。
- cpp:60-79 cells[i]=overlay_off-so+bg_o，坐标换算1200=(87,6)/1201=(128,170)/1202=(87,47)/1203=(87,129)/1204=(87,170)/1205=(87,211)/1206=(46,170)，**全在窗口内、坐标公式正确**。
- **真正根因** cpp:96-97：`if(dim.x()<=1&&dim.y()<=1) continue` 跳过所有1×1锚点槽。192/TMS里1200..1205源节点是1×1 _inlink/_outlink（指向Equip/Equip/Slots/1,9,2,5,6,7的真40×39画布），被continue全跳过；只有1206是真40×39画布被画出→用户看到"6槽无底框、图标浮着"。

### 高版本权威布局（orange-wz，零IV AAAAAA==+128B）
- 192 `UI_005.wz/UIWindow4.img/Equip/Android/Slots`：1200(-96,-50)→Equip/Slots/1；1201(-137,-214)→/9；1202(-96,-91)→/2；1203(-96,-173)→/5；1204(-96,-214)→/6；1205(-96,-255)→/7；1206(-55,-214)唯一真画布。背景backgrnd2 214×256 origin(-9,-44)。
- TMS282.5 `UI_000.wz` **扩到17槽**：1200..1213+hair/face/skin，全部1×1 outlink锚点。1210..1213 x=-5会跑出214宽色板→需扩背景或改锚。

### 两套UI不能混（关键）
- **参考文件** `E:\MXD\扩展改动\Bot UI\androidequip.cpp`（Kaentake F8独立窗）：背景 Android/backgrnd **345×295**（槽位井烤进背景），18纸娃娃槽 kSlots(:264-274)，kSlotSize=32，图标偏移kIconDX=-3/kIconBY=31。`ANDROIDEQUIP_SERVER_CHANGES_GUIDE.md`：CP_BotEquip=0x112/LP_BotEquip=0x175，BotEquipHandler OPEN/MOVE/GIVE/TAKE/SORT，穿戴用raw负position(cash≤-100)，服务端InventoryManipulator.equip/unequip验证job/level/gender。
- "机器人任务涉及的槽位"=该18个bodypart（帽/脸/眼/耳/披风/top/手套/裤/鞋/盾/武器/坠子/腰带/4戒指/勋章）的EQUIPPED负位，**不含1200..1206那套HEART/ANDROID体系**。

## 二、修复方向（待用户拍板）
- 方向A（最小）：修当前7+1槽侧栏——对1×1锚点槽从inlink/outlink目标取真40×39画布绘制，而非continue。保留跟随装备栏侧栏形态。
- 方向B（高版本）：按TMS282.5扩到17槽+改背景锚。
- 方向C（参考文件）：新建F8独立18槽窗（345×295烤背景+背包+专属协议0x112/0x175），与机器人任务槽位对应。

## 三、任务分解（确认方向后执行）
1. 资源：orange-wz probe live有无 Equip/Equip/Slots/1..12 真画布；无则从192跨key导入。
2. 代码：按方向修 UIAndroidEquip.cpp/h 槽位渲染/坐标/开关。
3. 编译：独立OutDir；真机灰框兜底+截图验收。
4. 验证门禁：live SHA核对、真机未验标注。

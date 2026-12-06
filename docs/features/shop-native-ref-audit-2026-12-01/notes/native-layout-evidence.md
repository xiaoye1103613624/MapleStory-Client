# 商店原生权威布局取证（2026-12-01，只读取证）

## 来源与规格
- orange-wz MCP `http://127.0.0.1:10012/mcp`，128B DEFAULT_KEY（tools/_gms_key_128.b64，172-char base64），IV GMS `TSPHKw==`，exclusive:false，load→query→unload_all（unload 后 rootCount=0）。
- live 资源根：`E:/MXD/BeiDou-Client-xy/Data/UI/`（Configuration.h:434 `data.dir=Data` + live_probe_params.json 实证）。加载 UIWindow.img(11.9MB) + Shop2.img(13KB) + Basic.img。
- IDA：Angel v83 IDB `E:\MXD\反编译IDA\v83\`Angel.i64`（\`Angel.exe`, base 0x400000, 55016 funcs）经 IDA MCP `127.0.0.1:13337`。
- 基准源码：MinMS `E:/project/MinMS/src/client/IO/UITypes/UIShop.cpp/.h`；现状源码：本仓 `IO/UITypes/UIShop.cpp/.h`。

## 关键分辨（避免误判对照对象）
用户截图的 16 项错位是**当前端（本仓 MapleStory-Client）**。MinMS 是编译期参考基准；"原生正确"以 Angel v83 IDB + live WZ 为准。

## live Shop 节点树（evidence/live_shop_tree.json）
10 个直接子节点：select(162×35)、meso(12×12)、token(11×12)、BtBuy/BtSell/BtExit(各 70×19，normal/pressed/disabled/mouseOver)、BtRecharge(35×19)、TabSell/TabBuy(enabled/disabled 各帧 27×16 / 26×14)、backgrnd(463×499)。**所有 CANVAS origin 均为 (0,0)** —— 布局偏移在代码，不在贴图。
- 目视（evidence/png）：backgrnd 右上烘焙了金币图标+白色输入框（约 x340-455,y65-85）；TabBuy/enabled/0 贴图本身就是"全部"文字，TabSell/enabled/0="装备"；meso=12×12 金币；select=162×35 橙条。
- **Shop2/repurchaseInfo(245×77, ARGB4444, origin(-11,-124)) 实际是"保存最近10次出售记录…"说明文字框，不是 tab 底图**。Shop2.img/Shop2/TabBuy.enabled/disabled 的 5 帧全是 1×1 + `_inlink` 指回 `Shop/TabSell/enabled/5..8` 与 `Shop/TabBuy/enabled/4`。

## Angel v83 原生坐标（反编译，evidence/angel_CShopDlg_OnCreate.txt）
`CShopDlg::OnCreate @ 0x7532ce`：
- BtExit @ (142,15)；BtBuy @ (142,35)；BtSell @ (372,35) —— 三个按钮各自显式 set_position。
- 买列 CCtrlTab @ Init(1002, 2, 5, 95, 222)，底图 `UIWindow.img/Shop/TabBuy/enabled|disabled`（0x75377b / 0x753864）。
- 卖列 CCtrlTab @ Init(1003, 2, 235, 95, 222)，底图 `Shop/TabSell/enabled|disabled`（0x753adc / 0x753bd4）。
- 买列 CCtrlScrollBar @ Init(1004, 1, 3, **210**, 127, 194)；卖列 @ Init(1005, 1, 3, **441**, 127, 194)。
- `CShopDlg::DrawMoney @ 0x755e72`：`v6 = 447 - 文本宽; DrawTextA(nLeft=v6, nTop=64)` —— 金币数字右对齐到 x=447，y=64，画在 backgrnd 烘焙的白框内。
- `DrawBuyItem @ 0x754e78` y 循环起点 148 上限 348；`DrawSellItem @ 0x75577a` 起点 146，x=238/273/279 等。

## MinMS 原生源码坐标（sc()=wz*1.3+0.5，CHROME_SCALE=1.3）
UIShop.cpp:120-122：BUY_ITEM `sc(152),sc(50)`；SELL_ITEM `sc(361),sc(40)`；EXIT `sc(152),sc(18)`。
UIShop.cpp:163/169：BUY 行 x=sc(8) y=sc(116)+sc(42)*i，dim=sc(200)×sc(36)；SELL 行 x=sc(242) 同 y。
UIShop.cpp:180/192：buyslider x=sc(214)，sellslider x=sc(445)，range(sc(115),sc(308))。
UIShop.cpp:261：mesolabel `position + Point(sc(450), sc(58))`，RIGHT 对齐。
UIShop.h:101-115：TAB_BG_W=sc(32),TAB_BG_H=sc(20),TAB_BG_Y=sc(90),TAB_BG_X={sc(242),sc(274),sc(306),sc(338),sc(370)}；tab 底图取 `Item/New/Tab0|Tab1` + 标签 `Item/Tab/enabled|disabled`（cpp:137-158）。
UIShop.cpp:117-118 注释直指根因："CMS button bitmaps use origin (0,0); without an explicit position they all stack at the window's top-left."

## 现状源码坐标（本仓 IO/UITypes/UIShop.cpp/.h）
- **:67-69** `MapleButton(src["BtBuy"/"BtSell"/"BtExit"])` **无 set_position** → 叠加左上角（对应 MinMS:120-122 有 position）。
- :130-132 item_y=124, item_height=36, item_step=40（MinMS 用 sc(116)=151 / sc(42)=55 / sc(36)=47，注意缩放域不同）。
- :134-135 buy_x=8, buy_width=218；:153-154 sell_x=236, sell_width=220（MinMS 买 sc(8)=10 宽 sc(200)=260，卖 sc(242)=315 宽 sc(200)=260）。
- :92-105 checkBox 从 `src["checkBox"][0/1]` 取，但 live Shop 树**无 checkBox 节点** → 贴图 0 尺寸，AreaButton 挂在 (abs(cb_x),abs(cb_y))=(0,0)。
- :110 OVERALL TwoSpriteButton(buydis[0],buyen[0])；:115-119 EQUIP..CASH 用 `TabSell/enabled|disabled` 的 0..4 帧（**注意 MinMS 用 `Item/New` + `Item/Tab` 作底图**）。
- :144-151 / :218-236 "全部/回购"tab：AreaButton y=94 h=24，draw 把 repurchaseInfo(245×77) 缩放到 124×24 当底图（**语义误用，实为说明文字框**），并自绘"全部/回购"文字。
- :163-166 selection=src["select"]，sell_selection=src["select2"]?select2:select。
- :171-195 slider x=226(买)/456(卖)，range(123,484)，DEFAULT_SILVER（MinMS 214/445；Angel 210/441）。
- :212 mesolabel `(452,51)`（Angel 447/64；MinMS sc(450)=585,sc(58)=75）。
- :741-746 BuyItem::draw icon(0,42)/name(40,6)/currency(38,29)/price(55,24)；:832-837 BuyState itempos(12,116+40*i), selected+(35,8)。

## 数量输入框（UINotice.cpp）
- 现状 :45-49 用 `Basic.img/Notice4`（t/c/s_line），:95-97 dimension=panel_w×panel_h（**未乘缩放**，panel_w=top.width()=266）。
- :235-281 UIEnterNumber：OK/CANCEL `BtOK2/BtCancel2`(47×19) 由 :158-163 button_row_y 计算 x=box_width()-21-47 / -10-47；:254-259 numfield pos(10, panel_bottom()+10) dim(240,16)（**无缩放**）。
- MinMS UINotice.cpp:23-33 CHROME_SCALE=1.3 sc()；:87-90 dimension=sc(266)×...；:315-339 输入框 `Rectangle(sc(19),sc(245),panel_bottom()+sc(8), +sc(18))`，按钮 :328-333 `set_position({ok_x,by})` + `scale_notice_button` 放大 1.3。→ 现状缺少整体 1.3 缩放，导致输入框/按钮与 Notice4 白框（贴图内烘焙）对不上。
- live Basic.img/Notice4 节点尺寸：t=266×21, c=266×20, s=266×78, s_line=266×84（origin 全 0）；BtOK2/BtCancel2 normal=47×19。

## 真机声明
全部为源码/配置/WZ 节点/IDA 反编译证据；**未做真机点测/截图重采**，未声明已修复。可照抄改法见主交付。

## 产物
evidence/live_shop_tree.json、live_shop2_tree.json、angel_CShopDlg_OnCreate.txt、png/（18 张关键贴图）。工具脚本 _owz_call.py / _owz_export_png.py（工作区根）。

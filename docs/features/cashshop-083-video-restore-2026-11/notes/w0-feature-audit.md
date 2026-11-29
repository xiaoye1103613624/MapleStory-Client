# W0 · 14 特性逐项审计（代码行号级，2026-11-27）

> 只读审计，未改源码。视频为参考端（083），只作校准目标；当前端截图取自 `docs/features/s9-protocol-align/evidence/real-20261116/cashshop-pixel-fixed.png`（当时状态，可能滞后于最新源码）。
> 判定：✅已实现 / ⚠️部分 / ❌缺失 / ⊘不适用（含显式预留）。

| # | 视频特性 | 当前端实现 | 判定 | 缺口 |
|---|---|---|---|---|
| 1 | 预览井立绘+梯子/地板+三态按钮 | `UICashShop.cpp:330-352` 预览井/立绘/宠物/特效；`:198-206` BtBuyAvatar/Default/Takeoff 三钮；`init_preview_sandbox():120` 沙盒 | ✅ | 三态按钮在 y=237，4模式tab在 y≈214（`:140-145,355`），需真机确认不重叠 |
| 2 | 角色ID/账户ID 两行 | `refresh_identity():1212-1232` 显示 职业+角色名（job_label/name_label）；`:364-368` 绘制 | ⚠️ | 视频第二行是「账户 ID」；本端第二行是**角色名**（非账户ID），且账户ID客户端不掌握（服务端 `CashShopHandlers.cpp:211` 仅 `skip(4) accountId` 未落地）。属语义差异，非简单缺绘制 |
| 3 | 已购道具 2×6 白格 | `UICashShop.cpp:483-504`，数据=cash_inventory（服务端权威） | ✅ | 数据语义是「已购未取」，与视频「已购道具」近似 |
| 4 | 背包 3×4 + 5分类 + 5扩栏钮 | `UICashShop.cpp:506-533`；扩栏钮 `:209-221`；`CashShop.img/CSInventory/BtEx*` 实测存在 | ✅ | 扩栏点击仅 locale 提示（`:873+`），无服务端 opcode（显式预留 `cashshop.ext_hint`） |
| 5 | 9 一级 tab（含购物车） | `UICashShop.h:210 TAB_CATEGORY[9]={8,1,2,3,4,5,6,7,-1}`；`UICashShop.cpp:358-359` 绘制；购物车走 cash_inventory（`:1713-1722`） | ✅ | 已拍板「热卖版口径」不改顺序 |
| 6 | 二级分类条（彩色烘焙带） | `draw_category_sub_tabs()`；`:160-166` SUB_ROW_Y=42 落到烘焙带（历史已修） | ✅ | 需真机回归确认落在色带内 |
| 7 | 5×2 商品格 icon+名+价+三钮 | `UICashShop.cpp:425-464` 绘制；`:250-256` BtBuy/BtGift/BtReserve 三钮；`:953-1000` BtBuy 购买链 | ✅ | WIP 已修图标二次偏移（draw_icon_in_slot），纳入基线 |
| 8 | 悬停 tooltip（期限/说明） | `UICashShop.cpp:1948-1985` show_item_at_plate/show_best_tooltip；`:1074-1091` 挂/清 | ✅ | 文案措辞需真机对照视频（走 locale，不硬编码） |
| 9 | 搜索道具钮 + 热销榜 1..5 | `UICashShop.cpp:768-783` BtSearch→UISoftKey；`:1755-1763` 本地搜索过滤；`:471-481` 热销榜5槽；`refresh_best_icons():87` | ✅ | 搜索为本地 ASCII 子串（不发明 opcode）；热销榜数据来自服务端 best_sellers |
| 10 | 页码条 1..5 | `UICashShop.cpp:1776-1795 sync_page_chrome` `<N>/[M]`；`:640-645` 前后翻页 | ✅ | — |
| 11 | 三币种余额+千分位 | `UICashShop.cpp:379-410`，数据 `:385-390` 来自 QueryCashResultHandler；`CashShopHandlers.cpp:180-204` | ✅ | — |
| 12 | 充值/点券确认/领取道具 | `UICashShop.cpp:110-126` BtChargeNX/BtCoupon/BtChargeRefresh；`:674-726` 处理 | ✅ | 部分按钮走本地提示（无服务端语义），需真机确认 |
| 13 | 返回/回到游戏界面 | `UICashShop.cpp:583` BtExit→exit_cashshop() | ✅ | WIP 改了视口恢复（ResolutionTiers），需真机回归 |
| 14 | NPC 气泡（立绘下对话） | **代码未绘制**；IMG 有 `CSWebMsg/backgrnd`、`PicturePlate/ShortcutHelp`、`GuideWords/0..3` 节点 | ❌→预留 | 视频气泡是**具体活动文案**（「我要脸牌 兽迪埃尔」），非通用功能；本端无该活动上下文，按 skill「不发明能力」显式预留，不硬塞 |

## 综合分析
- 14 特性中 **✅11 / ⚠️2（#2 语义差异、#4 扩栏无服务端）/ ❌1（#14 NPC气泡=活动专属，预留）**。
- 核心结论：**当前端原生商城功能已高度闭环**（购买回执/试穿/分类/搜索/分页/热销/余额均有真机铁证 SHA，见 `fc6e024a`/`23d82ab5` 提交说明）。用户拍板的「D2 功能闭环全做」在当前源码下**没有大面积缺口可补**——真正剩下的是：
  1. #2 账户ID行是**语义差异**（客户端不掌握账户ID，服务端 skip 掉了），需用户裁决：改显示角色名（保持现状）/ 从服务端解析 accountId 落地（要动协议，风险高）。
  2. #14 NPC气泡是**活动专属文案**，非通用商城能力，按规范预留。
  3. 一批需真机回归项（图标偏移 WIP、4模式tab重叠、二级分类带、视口恢复）。
- 由于所有 MapleStory 进程 MainWindowHandle=0（内核级僵死），本会话无法自抓当前端截图；真机点测必须由用户执行。

## 决策请求（收敛后）
- Q1：#2 账户ID行 —— （A）保持显示角色名（不动，推荐）/（B）解析服务端 accountId 落地（动 Net 层，需服务端配合）。
- Q2：#14 NPC气泡 —— （A）显式预留（推荐）/（B）按视频活动文案做 C++ 运行时气泡（仅视觉、静态文案）。

# 083 商城资源可用性 × 逻辑闭环 四方交叉审计（2026-11-27）

> 个人学习/技术研究，单机离线。参考端 083 视频仅作校准，不作本端验收证据。
> 四方 = ① live `CashShop.img`（orange-wz 实测）② Angel v83 反编译事实 ③ MinMS 源码 ④ 当前端源码。
> 证据：`evidence/cashshop_img_nodes.tsv`（1188 节点）、`cashshop_img_tree_full.json`、`docs/features/cashshop-angel-calibration-2026-11/evidence/angel-cashshop-facts.md`、`notes/r01-angel-native-cashshop-facts.md`、MinMS `src/client/IO/UITypes/UICashShop.cpp`。

## 1. 资源总览（orange-wz 实测，128B key + TSPHKw==，load OK）

24 个顶层组、1188 节点：

| 组 | 节点数 | 当前端已用 | Angel 原生用途（SP_ 证据） | 可用性判定 |
|---|---|---|---|---|
| Base | 46 | ✅ backgrnd/Preview/Tab/Tab2/line/noItem/WndBg/BtBuy/BtCart | SP_1301/1302 backgrnd/1、PreviewOnOff | ✅ 可用且已用 |
| CSTab | 11 | ✅ Tab 1..9 | SP_1216 CSTAB_TAB_D（8 大类页签） | ✅ 可用且已用 |
| CSChar | 28 | ✅ BtBuyAvatar/Default/Takeoff + Save/Inventory(缺节点回退) | SP_1206/1207/2902/3133/3134 | ✅ 可用且已用 |
| CSList | 51 | ✅ Base/BtBuy/BtGift/BtReserve | SP_1217/1218/1223-1226 | ✅ 可用且已用 |
| CSStatus | 37 | ✅ BtCharge/Check/Coupon/Exit（Wish/Mileage/Help 缺节点回退） | SP_1227-1230 | ✅ 可用且已用 |
| CSInventory | 46 | ✅ BtEx* 五钮 | SP_1210-1215 | ✅ 可用且已用 |
| CSItemSearch | 168 | ✅ backgrnd/search/BtSearch | CCtrlEdit 搜索输入 | ⚠️ 可用但只用 3/168（见 §3） |
| CSEffect | 82 | ⚠️ 全部塞进 item_labels（new/sale/hot/event/time/effect 混用） | SP_3119/3120 EFFECT_0/1 + new/sale/hot | ⚠️ 可用但语义错配（见 §3） |
| PicturePlate | 48 | ⚠️ 仅 NoItem | SP_1219/1220/1221/3524 HowTo/HowToGift/NoItem/ShortcutHelp | ⚠️ 4/48 用，3 个未用（见 §3） |
| CSNotice | 32 | ⚠️ 仅注释提及，未 draw | SP_2697 CSNOTICE_0（CConfirmPurchaseDlg 勾选框） | ⚠️ 可用未用（见 §3） |
| CSLocker | 19 | ❌ 只在注释提 | SP_1253 ItemNo（仓库数量字模） | ❌ 可用未用（见 §3） |
| CSDiscount | 35 | ❌ 未用（折扣走 Text 自绘） | SP_2879 CSDISCOUNT（折扣数字贴图） | ⚠️ 可用但本端用 Text 等价（见 §3） |
| CSIcon | 5 | ❌ 未用 | SP_2853 CSICON_D（点券/抵用券图标） | ⚠️ 可用未用（见 §3） |
| GuideWords | 10 | ❌ 未用 | SP_2508 GUIDEWORDS_D（列表引导文字） | ⚠️ 可用未用（见 §3） |
| CashItem | 9 | ❌ 未用 | 商品格小图标族 | ⚠️ 可用未用（见 §3） |
| NewItem | 13 | ❌ 未用 | NEW 角标 | ⚠️ 可用未用（见 §3） |
| PrepaidCashItem | 3 | ❌ 未用 | 抵用券图标 | ⚠️ 可用未用（见 §3） |
| CSGift | 54 | ❌ 未用（送礼走 UISoftKey） | 赠礼窗 backgrnd/BtBuddy/BtGuild/BtHide | ❌ 可用未用（见 §3） |
| CSChangeName | 15 | ❌ 未用 | 改名窗（外层 case 328/329） | ⚠️ 功能已用 handler、UI 未用此贴图 |
| CSTransferWorld | 6 | ❌ 未用 | 转区窗（外层 case 331） | ⚠️ 同上 |
| CSWebMsg | 6 | ❌ 未用 | 网页消息框 backgrnd/1 | ⚠️ 可用未用（见 §3） |
| CSMemberShop | 460 | ❌ 未用 | 会员商店协议（已判不做） | ⊘ 非本需求 |
| CS3thEvent | 3 | ❌ 未用 | 三转活动角标 | ⚠️ 可用未用（见 §3） |

## 2. MinMS 对照结论
MinMS 是 Phone-first 改写版，资源引用极少（仅 CashItem/CSTab/CSList/CSInventory/CSChar 各 1 处），**不是资源可用性权威**。权威 = Angel 反编译（§1 SP_ 列）。

## 3. 关键判定：哪些"资源在但没用"是真闭环缺口

### A. 值得闭环（有 Angel 逻辑 + 当前端有数据/入口，纯资源接线，零协议改动）
| # | 资源 | Angel 用途 | 当前端缺口 | 闭环动作 | 风险 |
|---|---|---|---|---|---|
| A1 | `PicturePlate/HowTo/HowToGift`（406×404/291） | CCSWnd_List::ChangePage case 8/9/10 显示帮助/赠礼说明 | 列表空态只画 NoItem，无 HowTo/HowToGift | 空态/快捷键帮助时画 HowTo；赠礼模式画 HowToGift | 低（纯贴图） |
| A2 | `PicturePlate/ShortcutHelp`（322×359） | SP_3524 快捷键帮助 | 未用 | BtHelp 由"本地提示"改画 ShortcutHelp | 低 |
| A3 | `CSNotice/0`（286×21..104） | CConfirmPurchaseDlg 购买确认勾选框 | 当前端购买确认用 UIOk/CSNotice 只在注释 | 购买确认窗接 CSNotice/0 贴图 | 中（需改 UICashBuyConfirm） |
| A4 | `CSEffect` 分组语义 | Draw 用 EFFECT_0/1 + new/sale/hot/event/time | 当前端把 82 节点全塞 item_labels，靠下标取 label（`:238-239,444-446`），与 Angel 的 6 语义组不对应 | 按 CSEffect 子组重建 label 映射 | 中（改 label 索引语义） |
| A5 | `CSIcon/0,1` + `PrepaidCashItem/0` | 点券/抵用券图标 | 三币种余额只有文字无图标 | 余额行左侧画 CSIcon/PrepaidCashItem | 低 |
| A6 | `CSDiscount/w,e,0..9,arrow` | 折扣数字贴图 | 折扣走 Text + `(50%)` 自绘 | 可选替换为贴图数字（视觉更原生） | 低（现有 Text 等价，优先级低） |

### B. 有资源但属"显式预留/非本需求"，不闭环
- `CSGift/CSChangeName/CSTransferWorld/CSWebMsg/CSMemberShop/CS3thEvent`：对应赠礼窗/改名/转区/网页消息/会员店/三转活动，当前端走 handler + 本地提示或已判不做（w12-cashshop.md MTS 结论）。有资源 ≠ 必须画窗，按"不发明能力"保留。
- `CSLocker/BtRebate`、`CashItem`、`NewItem`、`GuideWords`：信息展示类，当前端用 `ItemData::get_icon` + Text 等价实现，视觉略有差异但不影响闭环。

## 4. 结论（回答用户问题）
1. **083 资源本身全部可用**：`CashShop.img` 1188 节点经 orange-wz 128B key 全部解析成功，24 组无损坏，无跨客户端 key 迁移问题（同 GMS IV）。
2. **当前端已用 ~9 组核心资源**（Base/CSTab/CSChar/CSList/CSStatus/CSInventory/CSItemSearch/PicturePlate-NoItem/CSEffect-部分），主商城 UI 已闭环可用。
3. **真正未闭环且值得补的 6 项**（A1-A6）都是**纯资源接线、零协议改动、零 WZ 改动**，其中 A1/A2/A5 风险最低、收益最高；A3/A4 需改 UI 逻辑。
4. **其余未用资源**属显式预留（赠礼/改名/转区/MTS/会员店）或 Text 等价实现，不是缺陷。

## 5. 建议执行顺序（若用户要闭环 A 组）
P0：A2（BtHelp 画 ShortcutHelp）+ A5（余额图标）→ P1：A1（HowTo/HowToGift 空态）→ P2：A3（购买确认 CSNotice）+ A4（CSEffect 语义重建）。全部走 orange-wz 只读取节点 + C++ 运行时绘制，与 11-21「零 WZ 改动」拍板一致。

> 本文件为审计结论，未改源码。是否执行 A 组待用户拍板。

# Phase 0 证据摘要 · 083 商城视频还原（2026-11-27）

> 个人学习/技术研究，单机离线。本文件只记录证据，未改任何源码。

## 来源端判定（硬门禁）

- `C:\Users\11036\Desktop\正确客户端截图\083商城.mov`：用户明确标注「083 正确客户端」，且视频里是 **CMS 中文 v083** 商城（标题栏 MapleStory、界面文字为简体中文、点券/抵用券、热销榜样式），**明确是参考端/高版本正确客户端，不是当前端**。
- 按 USER.md 硬规则：参考端截图/视频**不能**当作本端验收证据；只用于「原生还原」的视觉/交互校准目标。本端验收必须用当前端截图。

## 视频解析（PyAV，18.3s / 1600×1264 / HEVC / 509 帧 / 27.8fps）

- 抽帧目录：`evidence/frames/`（0.5s 间隔 37 帧 `f_*.png` + 联系表 `grid_all.png`）。
- 内容：整段是一个**静态商城 UI 的悬停/点击演示**：
  - 左侧「预览」竖井：角色立绘（有梯子/地板背景）、「购买试穿/我的现状/原型」三钮、角色 ID/账户 ID、「已购道具」2×6 白格、「背包」3×4 白格 + 装备/消耗/设置/其他/特殊 分类 + 装备窗/消耗窗/设置窗/其他窗/仓库 五个扩栏钮。
  - 主窗一级 tab：`首页 | 热卖 | 装备 | 消耗 | 设置 | 其他 | 宠物 | 礼包 | 购物车`（第一帧选中「消耗」，子分类条「卷轴 | 通讯物品 | 天气」）。
  - 5×2 商品格：每格 icon + 商品名 + 价格（「3,000点券(11个)」）+ 购买/礼物/购物车三钮；悬停弹出 tooltip（「小魔女 15天，有效期：9999天，可以输入想说的内容。」）。
  - 右侧：粉色「搜索道具」钮 + 「热销榜」1..5（快乐百宝券/四倍经验/宿命剪刀/商店搜索器/射手村美…）+ 数字页码 1..5。
  - 底部：点券余额/信用卡/抵用券三币种 +「充值 / 点券确认 / 领取道具」+「返回 回到游戏界面」。
  - 交互动作：鼠标在商品格间移动 → tooltip 跟随；左侧「背包」分类切换；右侧页码 1↔2 切换；下方余额/按钮稳定。
- 对照：`E:\project\R_cashshop.png`（1280×720）是**同一套 CMS v083 商城 UI** 的另一张参考图（选中「热卖」，tab 文案、购物车、热销榜、三币种、三按钮、返回布局与视频一致）。

## orange-wz MCP（主路径，读证据成功）

- 端点 `http://127.0.0.1:10012/mcp`，29 工具；initialize + notifications/initialized 后调用。
- key：`tools/_gms_key_128.b64`（128B）、`ivBase64=TSPHKw==`、`exclusive:false`，收尾 `unload_all`。
- `E:\MXD\BeiDou-Client-xy\Data\UI\CashShop.img` **load OK / 解析成功**（推翻「orange-wz 对 live CashShop.img 解析失败」的历史结论；历史失败是 key 规格错配，本轮按 AGENTS.md 用 128B 解决）。
- `CashShopPreview.img` 亦 load OK（含 info/back/life/reactor/0..N 层地图结构，用于试衣沙盒背景）。
- 完整节点树落盘：`evidence/cashshop_img_tree.txt`（71KB）。顶层节点组：
  `CashItem, CS3thEvent, CSChangeName, CSChar, CSDiscount, CSEffect(new/sale/hot/event/time/effect), CSGift, CSIcon, CSInventory(BtEx*), CSItemSearch(PopUp/PopUp1/BtSearch/BtAllItem/BtBuy/BtCancel/Price), CSList(Base 200×80/BtBuy/BtGift/BtReserve/BtRemove/ItemIcon 72×72), CSLocker(BtRebate/BtRebate2), CSMemberShop, CSNotice, CSStatus(BtCharge/BtCheck/BtCoupon/BtExit), CSTab/Tab(1..9), CSTransferWorld, CSWebMsg, GuideWords, NewItem, PicturePlate, PrepaidCashItem, Base(backgrnd 800×600, Preview 0..2, Tab, Tab2, WndBg 760×495, BtBuy, BtCart)`。
- 关键：`CSStatus` **只有** BtCharge/BtCheck/BtCoupon/BtExit，无 Wish/Mileage/Help；`CSChar` 只有 BtBuyAvatar/BtDefaultAvatar/BtTakeoffAvatar，无 Save/Inventory；与 `r02-img-node-parity.md` 一致。

## 当前端源码证据（line-level）

- `IO/UITypes/UICashShop.h:42` `UICashShop : UIElement`；`:45-47` TYPE=CASHSHOP/FOCUSED=true/TOGGLED=false；`:128 MAX_ITEMS=10`；`:146-155` WND_TAB/LIST/BEST/STATUS/SEARCH 绝对坐标；`:210 TAB_CATEGORY[9]={8,1,2,3,4,5,6,7,-1}`；大量二级分类/试穿/沙盒/分页/热销榜方法（`:78-123`）。
- `IO/UITypes/UICashShop.cpp:69` `nl::nx::UI["CashShop.img"]`；`:71 Base["backgrnd"]`；`:74 CSTab`；`:79 CSStatus`；`:83 CSChar`；`:84 CSList`；`:87-93` Preview；`:110-126` 按钮映射 ChargeNX/Refresh/Coupon/Exit（无 Wish/Mileage/Help）；`:126-129` Tab 1..9；`:230 item_base=CSList["Base"]`；`:250-256` BtBuy/BtGift/BtReserve 每槽；`:325 draw()` 起点；`:357-469` 预览/tab/价格/热销榜/分页；`:484-533` 已购/背包/扩栏。
- 当前端真机截图 `docs/features/s9-protocol-align/evidence/real-20261116/cashshop-pixel-fixed.png`（800×600，当前端）：**整套 UI 结构与 083 参考图一致**，但内容是 stub/空数据（角色 ID/账户 ID 空、三币种空、商品名/价格是占位、热销榜空），并且一级 tab 选中「首页」（参考视频第一帧选中「消耗」）。
- 重要既有事实：`docs/features/cashshop-native-restore-2026-11/README.md:5-12` 用户 2026-11-21 已拍板「沿用 live 热卖版 tab 顺序与烘焙文字，不改帮助版；C++ 运行时绘制零 WZ 改动」；`W-M2 checklist` 与 `native-parity` 已实现购买链/试穿/分类/搜索/分页/热销等深度（`README:16-32`）。

## 当前工作区状态（未提交）

- `git status`：`IO/UITypes/UICashShop.cpp`、`Net/Handlers/CashShopHandlers.cpp` 等大量文件 M。
- UICashShop.cpp 未提交 diff 中已有：`draw_icon_in_slot` 去掉 `icon.get_origin()` 二次偏移（修商品图标偏出白框）、`open_window_gated` 替换 CashGachapon/RemoteGachapon 打开逻辑。
- live exe `E:\MXD\BeiDou-Client-xy\MapleStory.exe` 2026-11-27 10:07，SHA256 前缀 `325b91318e87c8ededcdca2b`（与 `seven-issues-2026-11-26/README` 记录的 `b72b6a67…` 不同 → 后续又有部署，验收前必须实时核对）。

## 结论（Phase 0.5）

1. **已证实**：视频是 CMS v083 商城参考端；当前端商城 UI 的 IMG 资源（`CashShop.img`）与代码框架已经具备与 083 同构的整套控件，且已有较深的逻辑（购买链/试穿/分页/热销/搜索等）。
2. **差异**：视频里看到的是**数据完整、交互态丰富**的 083 商城；当前端真机截图显示**空数据/stub 占位**（余额/角色 ID/商品名价格/热销榜），且先前已拍板不改 tab 版本口径。
3. **推荐**：先区分用户要的是「纯视觉还原（UI 布局/交互态）」还是「数据/功能闭环（接服务端商品/余额/购买）」；在既有 `ui.cashshop.window_mode` 双轨与「热卖版 tab 口径」前提下做增量，不推翻已拍板决策。
4. **待用户拍板（真决策点）**：见对外回复 D1–D4。

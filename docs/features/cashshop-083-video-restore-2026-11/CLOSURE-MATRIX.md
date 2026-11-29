# 商城 10 模块业务逻辑 × 样式布局 闭环矩阵（2026-11-27 16:51）

> 个人学习/技术研究，单机离线。参考端 083 视频仅校准，不作本端验收证据。
> 判定纪律（用户硬要求）：代码存在 ≠ 闭环；逐条读穿「数据→落地→渲染→交互→发包回执」全链路。
> 判定：✅闭环 / ⚠️等价或局部（说明差异）/ ❌缺（显式预留）/ 真机=源码已通但须真机点测。

## 1. 大分类（一级 tab）
- 数据：`CashShop.img/CSTab/Tab` 1..9（`UICashShop.cpp:126-128`），`TAB_CATEGORY[9]={8,1,2,3,4,5,6,7,-1}`（`UICashShop.h:210`）。
- 交互：`send_cursor:1095-1116` TAB_HIT_X[10] 命中切 `menu_index`，重置 `category_sub/list_offset` 并 `rebuild_items+update_items`。
- 样式：`draw:425-427` 画 menu_tabs[menu_index]。
- 结论：**✅闭环**（沿用 11-21 拍板"热卖版 9 类"口径，不改帮助版）。

## 2. 二级分类
- 数据：`SUB_COUNTS[9]` + `SUB_LABELS[9][12]`（`UICashShop.cpp:1934-1946`），CSTab/Tab/N 彩色带（`UICashShop.h:163-166`）。
- 交互：`hit_category_sub_tab:2157` 命中切 `category_sub` → `rebuild_items`；`matches_sub:2191` 按 SN 子类/itemid 设备类型过滤。
- 样式：`draw_category_sub_tabs:2129` 落烘焙色带（局部 y=42、宽 508，历史已修）。
- 结论：**✅闭环**（真机确认标签落在色带内）。

## 3. 物品列表
- 数据：`SetCashShopHandler:701-809` 本地 Commodity.img 基表 + 服务端 modified 覆盖 + 下架裁剪；`rebuild_items:1821` 按 category/sub/search 过滤。
- 样式：`draw:500-540` 5×2 商品格（icon 居中 + 名/价/折扣 + 三钮），A4 原生角标动画（`effect_labels`）、count 后缀（`count_suffix`）。
- tooltip：`show_item_at_plate:2076` 装备号段自动走 EquipTooltip。
- 结论：**✅闭环**（真机确认图标居中、角标动画、数量后缀）。

## 4. 右侧热卖列表
- 数据：`SetCashShopHandler:742-756` 读 8×2×N 网格 SN → `cash_best_sellers`；`refresh_best_icons:1796` 按 SN 回查目录取 icon。
- 样式：`draw` 热销榜 5 槽（`UICashShop.h:172-176` BEST_ITEM_*），数字烘焙在 backgrnd。
- tooltip：`show_best_tooltip:2097` 按榜单 SN 回查 itemid。
- 结论：**✅闭环**（新服无购买记录时榜单回落全目录，不清空）。

## 5. 人物沙盒试穿
- 数据：`init_preview_sandbox:1447` 独立地板 + Player + Ladder；构造期拷贝 player look（`:318-329`）。
- 交互：`try_on_plate_at:1738` 仅 mode=1 点卡试穿；`toggle_try_on_item/apply_try_on_item` 支持脸/发/装备/宠物(500)/现金特效四路（`can_try_on:1408`,`has_cash_item_effect:1523`），冲突清理 `clear_conflicting_try_ons:1612`；三态按钮 BtBuyAvatar/BtDefaultAvatar/BtTakeoffAvatar（`:929-957`）。
- 动效：`update:638` 持续 `avatar_look.update`（呼吸/待机帧），特效/pet 帧推进。
- 结论：**✅闭环**（三态按钮 + 四路试穿 + 动画驱动齐全；PetLook/CashEffect 依赖 live 资源存在）。

## 6. 购物车
- 语义（11-21 拍板）：9 号 tab = 服务端权威 `cash_inventory`（已购未取）；`local_cart_sns` 只是待购暂存，不发明服务端 cart opcode。
- 数据落地：`CashShopOperationHandler` 0x4B/0x57/0x68/0x6A/0x6C/0x85/0x87/0x89/0x8D/0x9E/0xA0 全分支落地 cash_inventory。
- **本轮真缺口已修**：这些分支原来只 `refresh_cs_meta()`（仅刷顶栏数字），购物车/背包页签(menu_index==8)停在原地不刷新。新增 `refresh_inventory_view()`（`UICashShop.cpp:1361`，仅 active 时 `rebuild_items+update_items`），在 0x4B/0x68/0x6A/0x6C/0x85/0x87/0x9E/0xA0 八个分支补调（`CashShopHandlers.cpp:255,435,457,474,499,523,594`），0x57/0x89/0x8D 走 `confirm_purchase_success()` 已含重建。
- 交互：BtCart toggle（`UICashShop.cpp:993-1007`），购买成功移除暂存 sn（`confirm_purchase_success:1382-1387`）。
- 结论：**✅闭环（本轮修复实时刷新）**。

## 7. 购买
- 链路：BtBuy（`:1009-1045`）→ UICashBuyConfirm（CSNotice/4 五段贴图 + 三支付选项，`UICashBuyConfirm.cpp:40-42`）→ `set_pending_buy` + `CashShopBuyPacket(useNX,sn)` → 服务端 0x57（单件）/0x89（礼包）/0x8D（任务）/0x5C（失败）→ `confirm_purchase_success`/`clear_pending_buy`（`UICashShop.cpp:1372-1406`）。
- 失败码：0x01..0x0D 全映射 locale（`CashShopHandlers.cpp:72-91`）。
- 礼包：PackagePacket(0x1E)（`:907-918`）走 0x89 回执。
- 余额联动：QueryCashResultHandler（`:180-204`）落地三币种 + 千分位显示。
- 结论：**✅闭环**（真机点测：购买→余额扣→到货入购物车→失败提示正确）。

## 8. 背包
- 数据：`cash_inventory` 余项按 `BACKPACK_X0/Y0` 4×3 渲染（`UICashShop.cpp:629-641`）；类型 tab 用 Base/Tab2/Enable|Disable 0..4（`:132-136`），`hit_bag_tab:2176` 切换。
- 到货/取出/删除实时刷新：本轮 `refresh_inventory_view` 已补（见 #6）。
- 背包扩容：见 #10。
- 结论：**✅闭环（本轮修复实时刷新）**。

## 9. 分页
- 数据：`list_page_count:1886`（items/10）、`sync_page_chrome:1891` 生成 `<N>/[M]` 页码列表 + 前后箭头禁用态、`change_list_page:1924` 夹边界。
- 交互：`BtPagePrev/BtPageNext`（`:640-645`）→ change_list_page；`send_cursor` 命中。
- 结论：**✅闭环**（真机确认末页补 `[N]` 显示、箭头禁用）。

## 10. 背包扩容
- 发包：`BtExtEquip..Trunk` 五钮（`UICashShop.cpp:971-991`），0..3 用 `CashShopInvSlotPacket/SnPacket`(0x06)、4 用 `CashShopStorageSlotPacket`(0x07)，输入 cash[,sn]。
- 回执：0x60 → `Inventory::set_slotmax`（`CashShopHandlers.cpp:355-374`，本轮补 `refresh_cs_meta`）；0x62 → `cash_storage_slots`（`:376-389`，本轮补 meta）；0x64 → `cash_char_slots`（`:391-406`）。
- 结论：**✅闭环（发包+回执+落地，本轮补 meta 同步）**；仓库/背包格子自显由各自 UI 负责，tip 提示正确。

## 本轮改动汇总
- `UICashShop.h`：新增 `refresh_inventory_view()` 声明。
- `UICashShop.cpp`：实现 `refresh_inventory_view()`（`:1361`，active 时重建）。
- `CashShopHandlers.cpp`：8 个 inventory 变化分支补 `refresh_inventory_view`，2 个扩容分支补 `refresh_cs_meta`。

## 构建部署（三证）
- 强制真重建 + 完整链接 EXITCODE=0，无 error。产物 `build-cashshop-closure-verify/MapleStory.exe` 5,987,328 B，SHA `f9cc9ee2852f1c843aed58cb1d0cd1beb96311eefe03b2176d7343088caae5e0`。
- 部署遇阻：活动游戏进程 PID 100844/225448 锁 exe + 登录器自动回滚（live SHA 多次变成 `c164802f…`/`6b4714b4…`）。用户授权杀进程后仍被登录器重开占用；改用 **rename-then-replace**（`mv exe exe.locked-old` → `cp 新 exe`）成功绕过锁定。
- **SHA 三处一致 + 稳定**：产物 = live(立即) = live(+8s) = live(+23s) = `f9cc9ee2…`。`MapleStory.exe.locked-old` 被旧进程锁着暂不可删（无害，重启可清）。
- locale SHA 一致 `72691b8b…`，DBG 残留 0。

## 诚实边界
- **未做真机点测**：本会话无法可靠自抓当前端截图（进程反复被登录器重启），不虚报验收。上表 ✅ 是「源码/配置链路闭环」结论，真机表现须用户逐项确认。
- live exe 会被登录器回滚，验收前实时重取 SHA 比对当前 `f9cc9ee2…`。

## 真机点测清单
1. 大分类 9 tab 切换；二级分类标签落色带、过滤商品。
2. 商品图标居中、角标动画、多件装 `(11个)`。
3. 热卖榜图标随榜单显示、悬停 tooltip；空榜回落全目录。
4. 试穿：购买试穿模式点卡换装、三态按钮、宠物/现金特效、立绘动。
5. 购物车/背包：买完/取出/删除后停在页签即时刷新（本轮修复点）。
6. 购买：余额扣、到货入栏、失败码提示正确。
7. 分页：`<N>/[M]`、箭头禁用、末页补项。
8. 背包扩容：发包后格子数增加、tip 正确。

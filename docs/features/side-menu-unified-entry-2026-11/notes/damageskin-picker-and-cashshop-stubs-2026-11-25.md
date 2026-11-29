# 伤害皮肤独立UI完善 + 窗口商城降级桩修复（2026-11-25）

## 用户诉求
1. 伤害皮肤有独立 UI，不集成进商店；按文档完善并确认已挂左侧按钮。
2. 商店其余降级桩先修复。

## 一、伤害皮肤独立 UI（已挂侧栏，本轮完善）
### 集成状态（证据）
- `Util/FeatureRegistry.cpp:82`：`add("damageskin", ..., emplace<UIDamageSkinPicker>)` —— 已挂。
- 服务端全链：`DamageSkinCatalog/Inventory` + `DamageSkinApply/PurchaseHandler` + opcode（Recv 0x3746/0x3747、Send 0x3746..0x3749）+ DB（characters.damage_skin / xy_damageskin_catalog/inventory）—— 上轮已建。
- catalog 原只有示例 id 1/2。本轮新增 `tools/_scan_damage_skin_ids.py` 从 live `Effect/DamageSkin.img` 扫出 **680 个完整皮肤**（含 NoRed0/NoRed1/NoCri0/NoCri1 四字形），写入 `xy_damageskin_catalog`（实测 680 行）。

### 本轮完善 picker（对照契约 damageskin-contract.md:100-104）
`UIDamageSkinPicker.h/.cpp` 从单列文本重写为：
- 顶部实时预览：`Charset(DamageSkin.img/<id>/NoRed0|NoCri0, LEFT).draw("12345")`，选中即变；无字形显示提示。
- 双栏 MY / SHOP（各 3×3=9 项/页）+ 翻页（我的/商店各独立页码）。
- 暴击切换（BtCrit）、购买二次确认（BtPurchase 连点两次）、APPLY/PURCHASE/关闭。
- 数据源 DamageSkinState（服务端下发），不发假数据；result 回来刷新列表+提示。
- 共用原生窗体底图 UIWindowCN/CN_50100（延续既有方案）。

## 二、窗口商城降级桩
### 已修：坐骑 WZ 扫描灌货
- `WindowCashShopService.seedMountCatalog()`：从 S10 移植完整实现 + 4 个辅助方法（collectTamingMobItemIds / collectMountUseItemIds / upsertMountItem / unlinkMountIdsFromForeignCategories / serverWzRoots / scanTamingMobDir）。s9 已具备 ClientDataPath / saveItem / linkItem / CashShopTaxonomy helpers / java.nio，故可移植。
- **实测**（JWT POST `/windowCashShop/v1/seedMountCatalog`）：mountIds=713、saddleIds=703、useIds=1、saved=1417、linked=1417、catalogReloaded=true；DB `xy_cashshop_item` remark='mount-seed' 1417 行。

### 核对后保持（非缺陷）
- `CashShopClickType.SEND_PACKET/RUN_NPC/WARP` 标注"占位"：`clickCategory`（Handler:87-103）遇 SEND_PACKET 仅 log。**S10 原版同样只是 log**（S10 Handler:92-93），是原生约定"客户端处理"，照抄无意义，保持不动。
- `seedDefaults()` 跳过"伤害皮肤本体 SKU / XY 玩法入口"：用户明确伤害皮肤走独立 UI，不进商店，故保持跳过正确。

### 商城闭环判定（实测）
- DB：category 25 全启用 / item 1843 全启用 / link 1843（`dbx` 实查）。
- API：`categories`=25、`itemsGrouped`=25、`clickTypes`=2，全 code=20000。
- 三层代码齐全：客户端 UIWindowCashShop（分类绘制/点击/按需请求/购物车）、服务端 Handler（catalog/category/buy/buyCart/expand）、Web 管理（分类/商品/批量/reload）。

## 三、构建与部署
- 客户端 build `EXITCODE=0`；服务端 `mvn package` EXIT=0；gms-ui vue-tsc sideMenu/windowCashShop 0 错。
- 客户端 live SHA `CCC7B2A47D4FEBE6498E735D5829267B2E6D55649170C044A8482DFB5D83D546`（备份 `MapleStory.exe.bak-before-dskinv2-20261125`），延迟复核无回滚。
- 服务端重启为打包 jar（PID 283596），8686 监听，启动无错误；期间停掉了旧 classpath 进程 PID 228924（占 8686）。

## 四、真机状态（如实）
- 编译/接口/DB 全部实测通过；**真机未验收**：picker 双栏预览翻页效果、坐骑商城分类显示需用户启动客户端验证。
- 视觉后端本轮限流，未看图。

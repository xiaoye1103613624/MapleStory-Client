# 083 商城视频还原 · 完整开发计划（2026-11-27）

> 个人学习/技术研究，单机离线。
> 来源端：083 正确客户端视频（参考端，**不作本端验收证据**）。
> 用户拍板（2026-11-27）：D1 原生商城 UICashShop / D2 功能闭环全做 / D3 我构建部署+用户真机点测 / D4 保留工作区 WIP 为基线。
> 既有约束（2026-11-21 拍板，不推翻）：沿用 live 热卖版 tab 顺序与烘焙文字，不改帮助版；C++ 运行时绘制，零 WZ 改动；s9 协议优先。

## 0. 证据基线（已落盘，逐条带行号）

见 `notes/phase0-evidence.md`、`evidence/cashshop_img_tree.txt`、`evidence/frames/`。核心一手：
- 视频：CMS v083 商城，14 类 UI/交互特性（预览井三态、角色ID、已购2×6、背包3×4+5扩栏、9一级tab、二级分类条、5×2商品格三钮、tooltip、搜索+热销榜、页码1..5、三币种、充值/确认/领取、返回、NPC气泡）。
- orange-wz MCP：live `CashShop.img` load OK（128B key + TSPHKw==），节点树完整，推翻历史「解析失败」结论。
- 当前端源码（行号级）：
  - `UICashShop.h:42/45-47/128/146-155/210/285-321`：独立真窗、10槽、绝对坐标、TAB_CATEGORY[9]、按钮枚举（含 BtCart/BtSearch/BtExt*）。
  - `UICashShop.cpp:325-535 draw()`：预览井/立绘/4模式tab/一级tab/二级分类/三币种(千分位)/商品格/热销榜/已购/背包扩栏全绘制。
  - `UICashShop.cpp:1706-1768 rebuild_items()`：购物车(cash_inventory)、热卖榜(SN回查)、全目录分类+二级分类+搜索过滤、页码列表。
  - `UICashShop.cpp:1212-1230 refresh_identity()`：职业/角色名接真实数据；`:1948-1985` tooltip（商品/热销榜）；`:953-1000` BtBuy 购买链（含 CSNotice 确认窗 + pending_buy）。
  - `CashShopHandlers.cpp:140-177`：本地 `Etc/Commodity.img` OnSale==1 目录基表（live 有 783KB）；`:180-204` 三币种落地；`:701-802` SetCashShop（modified 覆盖 + best_sellers）；`:811+` 进店视口锁 800×600。
  - 历史闭环：`fc6e024a`（购物车空列表根因 available()→length()、购买回执状态机、试穿四路）、`23d82ab5`（二级分类栏重定、热销榜刷新、Commodity.img 目录、购买确认窗、退出黑屏根治）均有真机铁证 SHA。
  - 工作区未提交 WIP（D4 保留）：`UICashShop.cpp` draw_icon_in_slot 去 icon.get_origin() 二次偏移（修商品图标偏出白框）+ open_window_gated；`CashShopHandlers.cpp` 进店视口改 ResolutionTiers。

## 1. 目标与判定

把当前端原生商城从「代码已闭环、视觉/交互态与 083 视频仍有偏差」收敛到「按视频可逐项对照、真机点测通过」。**不动已拍板的热卖版 tab 口径、不改 opcode、不裸拷 WZ**。

## 2. 任务分解（有序，含依赖）

### W0 · 基线核对（前置，只读，不写码）
1. 实时核对 live exe SHA（当前 `325b91318e87c…`，登录器可能回滚，每次验收前重取）。
2. 从当前端进商城截一张**本端**图（用户配合或 tools/capture），与视频逐项对照，标出真实偏差点——**这一步决定 W1-W3 的精确范围，避免改错**。
3. 用 orange-wz 抽样 `CashShop.img/Base/backgrnd`、`CSTab/Tab`、`CSList/Base`、`CSStatus`、`CSEffect`/`CSNotice` origin，与代码常量（`UICashShop.h:146-205`）核对。
- 交付：`notes/w0-baseline-diff.md`（14 特性对照表 + 本端截图路径 + 偏差清单）。

### W1 · P0 功能性偏差（若 W0 确认为真缺口才动）
- 逐链路核实「发包→回包→落地→渲染」：商品目录（Commodity.img+modified）、三币种、购买回执（pending_buy 0x57/0x89/0x5C）、试穿三态、热销榜、搜索、分页。每链路给行号级「通/断」结论；只在断处补。
- 购物车语义：本端 cash_inventory 是服务端权威「已购未取」，与视频「购物车」是否同义——若不同，保留本端语义并写清差异，不强行改。
- 交付：`notes/w1-chain-audit.md` + 必要最小代码补丁。

### W2 · P1 视觉/交互态对齐（视频校准，C++ 运行时绘制，零 WZ 改动）
按 W0 偏差清单逐项，仅改 `UICashShop.cpp/.h` 常量与绘制：
- 预览井背景/立绘脚底对齐、4 模式 tab 与三态按钮不重叠（`:140-145, 354-366`）。
- 商品格图标居中（WIP 已修二次偏移，纳入基线）、名称/价格/折扣三行基线（`:449-463`）。
- 二级分类条落在烘焙色带（`:160-166`，历史已修，回归验证）。
- 三币种千分位右对齐、热销榜 5 槽、页码 `<N>/[M]`（`:399-410, 471-481, 1776-1795`）。
- tooltip 期限/说明文案（`:1948-1985`）与视频措辞对齐（走 locale，不硬编码）。
- NPC 气泡：视频立绘下有对话气泡；本端若有 `GuideWords`/`CSNotice` 节点则用 C++ 绘制，否则列显式预留（不发明资源）。
- 交付：改动点清单 + 前后本端截图对比。

### W3 · P2 收口与验证
1. 全量 Rebuild（MSBuild `D:/software/Microsoft Visual Studio/18/Community/MSBuild/Current/Bin/MSBuild.exe`），强制失效相关 obj（touch 源文件 + 删 obj，核对 obj mtime > cpp、exe SHA 变化）——防 MSBuild 假通过。
2. 部署到 `E:\MXD\BeiDou-Client-xy\MapleStory.exe`（用户 D3 授权），实时核对 live SHA = 产物 SHA；告知用户登录器回滚风险。
3. 清理临时 DBG 日志，保留上线级节点日志与完整注释。
4. 交付真机点测清单（14 特性逐项，本端截图为准）；**我不声称已验收**。
5. 产物归档：README（最终实现逻辑）+ notes/evidence + 原子 commit（若用户授权）。

## 3. 资源 / 跨版本 / 编码
- 资源读取一律 orange-wz MCP（已验证可用）；跨客户端迁移强制 batch_convert_key + 本端 probe（本计划不新增资源，不触发）。
- 编码：源码 UTF-8；locale zh-CN.ini 保持原编码；游戏内字符串走 Locale，禁 UTF-8 中文直塞 GBK 封包。

## 4. 验证门禁
- 构建：Rebuild EXITCODE=0、error C/LNK=0、obj 真重建、exe SHA 变化。
- 资源：orange-wz 抽样节点 origin 与代码常量一致。
- 真机（用户执行）：进商城 14 特性逐项点测，本端截图验收；声明「已部署」前实时核对 live SHA。

## 5. 风险与回滚
- 风险：视频是参考端，直接照搬会与已拍板「热卖版口径」冲突 → 以 W0 本端截图为唯一偏差依据。
- 回滚：exe 由上一版备份恢复；WIP 已在基线，改动文件小且可 git checkout。
- 不碰：s9 opcode、Commodity.img 数据、服务端 DB（D2「全做」以核实闭环为准，非重写服务端）。

## 6. 明确预留 / 不做
- MTS/现金交易房：既有结论「缺 UI+复杂 c2s，非本需求」（w12-cashshop.md），不做。
- 多分辨率自适应：既有结论进店锁 800×600，本版不改。
- NPC 气泡若缺资源：显式预留，不发明贴图。

> **状态更新（2026-11-27 15:24）**：用户要求「先把客户端逻辑、布局都实现了」，不等截图。已完成 3 处实缺口修复 + 构建部署闭环，详见 `README.md`。下面 W0-W3 计划作为审计基线保留，实际落地以 README 为准。

## 7. 用户拍板补充（2026-11-27 收敛轮）
- Q1 账户ID行：**保持显示角色名，不改**（`UICashShop.cpp:1212-1232` 不动；账户ID被服务端 `CashShopHandlers.cpp:211 skip(4)` 丢弃，属语义差异，改需动协议，收益低）。
- Q2 NPC气泡：**显式预留，不做**（活动专属文案「我要脸牌 兽迪埃尔」非通用商城能力，按「不发明客户端能力」规范预留，不画 CSWebMsg/GuideWords）。
- Q3 下一步：**用户先重启客户端并截当前端商城图，AI 按真实偏差一次性精修**。在此之前不改代码（避免拿参考端视频盲改）。
- 因此 14 特性实际收敛：✅11 保持、⚠️2 接受为语义差异（#2/#4）、❌1 显式预留（#14）。真正待办只剩 W0 真机对照 + WIP 回归项（图标偏移/4模式tab/二级分类带/视口恢复）。
- 截图纪律：用户重启的客户端截图 = **本端**，可作验收证据；083 视频/R_cashshop.png 始终是参考端，只作校准。验收前实时核对 live exe SHA（当前 `325b91318e87c…`，登录器可能回滚）。

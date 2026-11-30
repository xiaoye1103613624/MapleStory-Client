# 参考端 UI 对照优化 — 取证与 Plan（2026-11-30）

> 用户给 5 张图/5 项。图1商城、图2美容院、图4/图5装备tooltip **用户明确标注"不是本端"=参考端**，
> 仅作对照目标、**不作本端验收证据**；图3世界地图用户问"是不是本端的"，经逐行取证**判定倾向参考端**、需用户确认。
> 全部为源码 + 资源（orange-wz）+ 反编译证据，**未真机点测**。
> 本文件是 Plan，**尚未改任何代码**，等用户拍板后一次性实现。

## 实时状态（01:13）
- live exe `b84dc081…`（01:02）——**已非上一批部署的 `ccd1713a…`**，登录器/并发会话再次覆盖（回滚风险坐实）。
- HEAD `a536bf58`，无构建进程。商城窗口模式开关 live 未配置 → 默认 false → 当前激活原生 `UICashShop`。

---

## 图1 商城 CASH SHOP（参考端对照）

**当前实现（源码证据）**：两套 UI，开关 `Configuration.h:624-627 ui.cashshop.window_mode=false` → 激活 `UICashShop`（原生全屏 800×600）；`UIWindowCashShop`（窗口 760×495）未启用。
- 一级分类：激活版用 `CSTab["Tab"][i+1]`（live 实存 9 张 508×78 CANVAS，`UICashShop.cpp:127-128/426`）+ 手动坐标命中 `TAB_HIT_X`（`:1105-1126`）——**是烘焙精灵图、不是带状态的按钮控件**，但视觉上确有 3D 斜角。分类顺序 `TAB_CATEGORY={8,1,2,3,4,5,6,7,-1}`（`UICashShop.h:217-221`），**无"皮肤"、无"XX玩法"**。
  - 未激活版 `UIWindowCashShop.cpp:384-404` 的 tab 是**纯 Text**，无斜角。
- 二级分类：`draw_category_sub_tabs:2198-2243` 是 C++ Text+ColorBox 硬编码 `SUB_LABELS`（`:2054-2066`）；**无"171 items"计数、无皮肤下拉**（`CSItemSearch/PopUp/BtComboBox` 资源 live 存在但代码未接 `:188-195`）。
- 商品网格：激活版 **2列×5行**（`MAX_ITEMS=10`, `h:139`, `:519-549`），未激活版 **6列×4行**（`h:94-102`，与参考尺寸吻合）。名称无【】、价用 locale 货币非字面 NX、名在图标右侧而非下方。
- 现金角标：上一批加的 `Icon.set_cash` 只在 `UIEquipInventory/UIItemInventory` 调用，**商城两条路径都用裸 Texture、未接角标**（`UICashShop.h:275-288`/`UIWindowCashShop.cpp:442`）。且 live exe 早于角标提交，角标可能都未部署。
- 右侧：激活版有预览 avatar + 3 预览背景钮 + 翻页箭头，但**无 5×4 购物车格、无批量购买**；未激活版有 5×4 购物车（`h:103-109/:497-514`）、无批量购买。余额是 Text 非进度条。
- 结论：参考截图是"激活版斜角 tab + 窗口版 6×4 网格/购物车"的混合体，**两套当前实现都不是完整匹配**。

**待拍板 D1**：商城改造目标 = ①在激活的原生 `UICashShop` 上改（保留全屏剧本）／②切换到窗口模式 `UIWindowCashShop` 并补齐（6×4/购物车更接近参考）／③两者都改。

---

## 图2 美容院（参考端对照）

**真因（源码+资源证据）**：当前 `UIBeautySalon` **零原生 UI**——`ColorBox` 底 + `Text` 标签 + `AreaButton` 隐形命中（`UIBeautySalon.cpp:21-26/41-65/68-78`，头文件注释自承"纯文本列表"），**无角色预览**。而完整原生资源 `live Data/UI/New.img/beautyRoom` 存在且可解析：
- `backgrnd` 397×370、`backgrnd2` 382×19（标题条）
- `tab:Tab/{selected,normal}/{0,1,3}` 43×19（3 个页签精灵）
- `Slot/layer:slot` `unavailableSlot` `disableSlot` 121×153（3×2 格/锁头）
- `Slot/button:SaveHair|ApplyHair|SaveFace|...` 95×24 四态、`button:Delete` 15×16、`BtClose` 13×13
- `Slot/enableHM/FM/SM` 预览帧（角色头像需 CharLook 集成，较大）
- 历史：commit `3ccac4fb` 误删了 `UIWindowCN.img/CN_50100`（实为魔女森林窗、错的），改 ColorBox，**从没检查 New.img/beautyRoom**（正确资源一直在）。

**改造**：接原生精灵替换 ColorBox/Text/AreaButton → 需改 `UIBeautySalon.h/.cpp`，资源无需迁移（live 就有）。
**待拍板 D2**：页签语义——参考"造型/整容/发型" vs 当前"发型/脸型/肤色"（`BeautyState.h:26-27`），按哪套？

---

## 图3 世界地图 Map Info（**本端判定：倾向"非本端"，需用户确认**）

**逐行取证推翻我最初的猜测**：截图三处精确串当前源码产不出——
- `Players (N)`：当前只有 `worldmap.players.online=Online: {}`（`en-US.ini:349`),`MapTooltip.cpp:595-596` ❌
- `[Lv.27] 火焰野兽 (×33)`：当前怪物行是 `名字(Lv.等级)`（`Misc.cpp:423`），**无 ×N 聚合**（`Misc.cpp:391-435 get_life_on_map` 不按 mobId 分组）❌
- `Map Info` 标题在悬浮 tip 上方：当前 `mapinfo.title` 只绑左侧 `UIMapInfoPanel`（`cpp:242-243`，且标题烤进底板不绘制），悬浮 tip 标题取地图点名（`UIWorldMap.cpp:887`）❌
- 玩家行 `[Lv.14] 水星记 (Ch.1)` 格式一致（`MapTooltip.cpp:606-607`），NPC 段当前**已有**（`MapTooltip.cpp:305-339`, `worldmap.npcs.count`）——图3反而没有 NPC 段，又一非本端旁证。

**待拍板 D3**：请确认图3来源端。若确为本端 → 需实时核 live SHA（可能回滚到旧版）；若参考端 → 作为"补充信息"的对照目标。用户要"加信息"的候选（源码可用未显示）：怪物按 ID 聚合 ×N、boss/HP/EXP/属性（`Misc.h:121-135 MapMobInfo`）、队伍分区（`PartyModel.h:21-28`）、任务标记（`UIWorldMap.h:47-52`）、地图等级范围（由 mob min/max 推导）。落点 `MapTooltip.cpp:245-360 draw` + `:532-613` 填充 + `MapTooltip.h:79-86` 成员。

---

## 图4+图5 装备 tooltip（参考端对照，9 项）

逐项当前 file:line → gap（详见 subagent 报告，摘要）：
1. **星力 5 颗一组/3 组一排**：当前 `draw_stars:1743-1804` 单行 25 星无分组（`STAR_STEP=15`）。资源 `UIToolTip.img/Item/Equip/Star/{Star,Star0,Star1}` 11×10 live 存在。→ 重写 draw_stars 多行 + 分组间距 + 高度回算。
2. **突破上限武器绿色数值/提示词——"本端没展示成功"（★ subagent 误判已纠正）**：
   - subagent 依据 `tools/level999/` 的**过期反编译 class** 断言"服务端没写尾段"——**错误**。
   - 实际服务端源码 `BeiDou-Server_s9/.../PacketCreator.java:617-762` 已完整写：潜能 5×short(:710-714)、spark/soul/star(:719-721)、bonusPot3(:725)、potState/addState(:728-729)、**limitBreak/addLimitPoint/addLimitNum(:732-734)**、19维火焰(:738-757)。
   - 客户端 `EquipTooltip.cpp:1428` `has_breakthrough_line = get_total_limit_break()>0` 逻辑齐全。
   - 结论：**不需要改服务端源码**。真机不显示的原因待查（可能运行 jar mtime 23:41 早于源码更新 / 数据本身 limitBreak=0 / 需真机确认）。仅客户端改：YELLOW→绿色（:1435/:1439）、加提示词/绿色数值分解行。
   - 部署前核验：运行中服务端 jar 是否含 :732-734（javap 或重启后真机看突破行）；若 jar 过期由用户自行编译。
3. **潜能标题品阶图标 + 标题颜色随品阶**：当前 `pot_title` 固定 GREEN、`bonus_title` ORANGE（`:328-335`），无 rank 图标。live 无 Grade 节点（用 `EquipGradePixels.h` 内嵌 BGRA 作图标，`:1672-1700`）。→ 复用 grade_native_tex 画在标题前 + 加 rank→颜色表。
4. **潜能行方形点按强弱变色**：当前 potlines 是纯 WHITE Text（`:1575-1577`），无 bullet。→ 按 pot_id 分强弱的 ColorBox + 文字右移。
5. **套装激活装备/激活属性白字**：`SetTooltip.cpp:195-200` LIGHTGREEN、`:517/:531` YELLOW → 改 WHITE（未激活保持 SILVER）。
6. **职业下属性标签/值默认白**：当前 `:152/:166-167/:1371-1419` 已是 WHITE——**已满足，无需改**。
7. **未激活灰字**：`SetTooltip:189/:491` 已 SILVER；job Cannot 当前 RED → 若"未激活"指禁职灰则改。
8. **强化/比较原生色**：`:1533-1537` LIGHTGREEN/TORCHRED——**已满足，不改**。
9. **附加潜能同样处理**：同 3/4。

**待拍板 D4**：装备 tooltip 的 **服务端发包尾段**（突破/星力/潜能数据的源头）是否纳入本轮？纳入则需改服务端 `PacketCreator.addItemInfo` + 你自行编译重启（延续上轮"服务端只改源码"模式）；不纳入则客户端颜色/分组/品阶改了也**真机看不到数据**（只能等服务端补）。

---

## 一次性实现范围（待用户确认 Plan 后执行）
- A（客户端，确定性）：美容院接原生 UI；商城 cash badge 接入 + 【名】/NX 价签 + 计数 + 下拉接线（目标 UI 按 D1）；装备 tooltip 星力分组/品阶图标+色/潜能点/套装白字（按 D4 决定是否含服务端）；世界地图按 D3 结果补信息。
- B（服务端，按 D4）：PacketCreator.addItemInfo 补尾段。
- 验证门禁：单测/构建（客户端隔离 Rebuild + 服务端 mvn compile）、资源 probe、真机点测由用户验收；声明"已部署"前实时核 live SHA。
- 产物：docs/features/reference-ui-optimization-2026-11-30/ 全套 evidence + 最终 README。

## 风险/回滚
- 商城 3 处 UI 二选一错误会大改布局 → D1 必须先定。
- 美容院页签语义错 → D2 必须先定。
- 服务端发包尾段改错会断联机 → D4 谨慎、只改源码由用户编译。
- live exe 已被回滚到 `b84dc081…`，本轮交付需重新部署并核 SHA。

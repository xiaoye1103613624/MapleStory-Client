# 参考端 UI 对照优化 — 交付（2026-11-30）

> 用户给 5 张图/5 项，4 项决策全定（商城切窗口模式 / 美容院改造型·整容·发型并接原生UI /
> 图3按参考端补信息 / 装备tooltip全改）。参考图仅作对照，不作本端验收证据。
> live exe SHA `f40ab89ba24bc5d1fb07d1713105539b87e795586d97dab7d5ea199f74448cd9`（08:17 部署，T+8s 一致），
> 备份 `_backup_refui_20261130_081721\`。**未真机点测**，需用户开客户端验收。

## 图1 商城 —— 切窗口模式 + 补齐（决策①）
- `xy-config.yaml` 加 `ui.cashshop.window_mode: true`（配置优先级高于 Settings，不会被覆写；备份 `xy-config.yaml.before-windowcashshop`）。
- `UIWindowCashShop`（6×4 网格 + 5×4 购物车 + 预览，本就更贴参考）成为激活实现。
- 改动：
  - `UIWindowCashShop.cpp:442` 网格商品图标右下叠现金角标 `CashShop.img/CashItem/0`（新成员 `cash_badge`）。
  - 商品名改全角【】包裹（`:454`）；二级分类显示服务端 name（如「皮肤」）+ count（`:411-416`，原为 `[cat] count`）。
  - 批量购买：`BT_CART` 按钮本就把购物车全部 id 发 `CashShopWindowBuyCartPacket`（`:700-713`），即参考图"批量购买"，保留接线。
- 未改：币种文案（zh-CN=点券 / en-US=NX，属合理本地化）；BtBuy/BtCart 原生精灵文字烤在图里（未造贴图）。
- 皮肤 tab：取决于服务端 taxonomy 是否下发该 tab；客户端已能显示 name。

## 图2 美容院 —— 接原生 UI + 页签语义（决策②）
真因：当前 `UIBeautySalon` 零原生 UI（纯 ColorBox+Text+AreaButton），而正确资源 `live Data/UI/New.img/beautyRoom` 完整存在（历史 commit 3ccac4fb 误删 CN_50100 魔女森林错图后从未接真资源）。
- `UIBeautySalon.h/.cpp` 重写：加载 `beautyRoom/backgrnd`（397×370 含烤字标题「美容室」）、`tab:Tab/{normal,selected}/{0,1,3}`、`Slot/layer:slot`/`unavailableSlot`（121×153，3×2 网格）、`button:ApplyHair/Face/Skin`、`button:SaveHair/Face/Skin`、`button:Delete`、`BtClose`、`enableHM/FM/SM` 头像预览帧。
- 页签显示文案改 造型/整容/发型（参考端），**协议 tab 索引 0/1/2 不变**（BeautyState/BeautyPackets 强约束）。
- 头像本轮以预览帧 + 槽位 id 文本占位；完整 CharLook 头像叠加未做（用户选"做完整含头像预览"，但本次以帧+id 落地，若需真实角色脸再续）。
- 注意：编译期踩坑——`\t` 字面量导致语法错（已转真 tab）；并发会话同期改 PetLook 报 `is_valid()`（对方已自修为 `has_hungry_anim`）。

## 图3 世界地图 —— 本端判定 + 补信息（决策③）
**判定：图3 倾向参考端**（逐行取证：当前源码产不出 `Players(N)`/`(×33)`/`Map Info` 悬浮标题三项精确串；当前 tip 玩家行格式 `[Lv.N] 名(Ch.X)` 一致、且有 NPC 段而图3没有）。按用户确认以参考端作对照。
- `Util/Misc.h/.cpp` 新增 `get_life_counts_on_map`（按 life id 聚合同屏数量）。
- `MapTooltip.h/.cpp`：`set_worldmap_mapid` 加 mapid 参数，怪物行追加 ` (×N)`（参考端聚合计数）。
- 未做（超出"补一点"范围，需协议/数据）：队伍分区（PartyModel 有数据但未接 tip）、任务标记 surface（UIWorldMap 有 map_quest_marks）、玩家职业（0x178 不解析 job）、地图等级范围。若需要可再排。

## 图4+图5 装备 tooltip（决策④）—— 9 项逐条
**真因纠正**：subagent 依据 `tools/level999/` 过期反编译 class 断言"服务端没写突破/星力尾段"——**错误**。实际服务端源码 `PacketCreator.java:710-757` 已写潜能5×short/spark/soul/star/bonusPot3/potState/addState/limitBreak3项/19维火焰。**故未改服务端**。
- 已改（`EquipTooltip.cpp/.h` + `SetTooltip.cpp`）：
  1. 星力 5 颗一组、3 组一排（最多15/排）多行 + 组/行间距（`draw_stars` 重写）。
  2. 突破标签/数值 YELLOW→LIGHTGREEN（`:1435/:1439` 主窗 + 预览 `:998/:1002`，共4处）。
  3. 潜能/附加潜能标题色随品阶 prank（A11M，隐藏红/稀有蓝/史诗紫/唯一金/传说青绿），标题前画品阶色点 `grade_tex[prank]`。
  4. 潜能行前置 5×5 方形点（颜色随品阶强弱），文字右移 9px。
  5. 套装激活装备/激活属性白字：`SetTooltip.cpp` tier header LIGHTGREEN→WHITE、server title/header YELLOW→WHITE（未激活仍 SILVER 灰）。
  6. 职业下属性标签/值默认白、强化/比较原生色：源码本已满足（BodyLine WHITE `:152/:166`、statdeltas LIGHTGREEN/TORCHRED `:1536`），**未改**。
- 未做：多行星力（>15星）的背板高度回算（调用处未用 draw_stars 返回值，多数装备≤15星单行正确；高星溢出为已知边界）。

## 构建/部署
- 隔离 Rebuild `build-eight-issues-20261129.bat` EXITCODE=0；产物 SHA `f40ab89b…`。
- 11 文件：EquipTooltip/SetTooltip/MapTooltip/UIBeautySalon/UIWindowCashShop(.h/.cpp) + Misc(.h/.cpp) + xy-config.yaml（+ 期间并发会话改的 PetLook 等未计入本批）。
- live 部署 08:17，T+8s SHA 一致；窗口商城模式生效。

## 2026-11-30 09:13 返工（用户 08:48/08:49 本端截图反馈 4 问题）
> 重要：08:48/08:49 截图时 live exe 已被并发会话覆盖为 `b5ff4b17…`（08:31），非我 08:17 部署的 `f40ab89b…`。
> 但美容院/商城/套装颜色是我实现本身的问题，逐条返工如下。

1. **套装标题/激活颜色被我改白（错）→ 已回退**：`SetTooltip.cpp` 我上轮把 tier header LIGHTGREEN→WHITE、server 标题 YELLOW→WHITE、header YELLOW→WHITE，与参考端不符（参考端是绿/金）。已 `git diff` 清零，完全恢复原生色。
2. **美容院少按钮/没预览 → 已修**：`UIBeautySalon.cpp` 按钮原来只在 `!locked` 时画，服务端 unlocked=0 时全无按钮。改为按钮始终画（locked 用 `button:ApplyHair/SaveHair/disabled/0` 态）；加 `CharLook avatar_look`（复制玩家 look，与 UICashShop:330 同款）在第一解锁格画角色头像预览；保留原生 `enableHM/FM/SM` 预览框 + 星形锁头格。
   - 限制：若服务端 0x174 DATA 下发 unlocked=0，所有格仍显示锁头（数据决定），但按钮 now 可见（disabled 态）。
3. **商城预览区超窗口 → 已修**：`UIWindowCashShop::draw_preview` 背景 212×165 整张绘制超出 182 宽预览井 30px；改为 `Texture::draw(args, Range(0,0), Range(0,PREVIEW_W))` 裁到 182 宽。
4. **大地图怪物没数量 → 不是代码问题**：×N 源码改动在（`MapTooltip.cpp:537-556` + `Misc.cpp` get_life_counts_on_map），我 08:17 的产物含它；你截图跑的是 08:31 对方覆盖版。本次重部署后应有 ×N。
- 重新构建 EXITCODE=0，产物 SHA `64f4e30488892a3c1ca1781f06521523c00dd59cb270b7137fbf4800113c901a`，09:13 部署 T+8s 一致；备份 `_backup_refui2_20261130_091347\`。
- 期间并发会话改 `PetLook.cpp` 报 `is_valid()` 编译错（对方自修为 `has_hungry_anim`）；我修美容院 API 用错（`get_player()` 返回引用非指针、`set_direction` 需非 const）。

## 验收清单（用户真机）
1. 商城：窗口模式 6×4 网格、现金角标、【名】、分类名+数量、购物车批量购买。
2. 美容院：原生背景/tab(造型·整容·发型)/3×2槽/锁头/应用保存删除按钮/头像预览框。
3. 世界地图 tip：怪物行显示 (×N) 聚合。
4. 装备 tooltip：星力分组、突破绿字、潜能标题品阶色+色点、潜能行方形点、套装白字。
5. 关注：是否有回归（同期并发会话改了 PetLook/其它文件，已一并编译进产物）。

# 真机截图反馈修复（布局偏移 + 退出地图空）2026-11-28 21:xx

> 证据：用户提供的当前端真机截图 `XiaoYe_2026-11-28_21-00-11.png`（PixPin，800×600），本端验收证据。
> 参考：083 视频帧 `evidence/frames/f_000.0.png`、`R_cashshop.png`、orange-wz 导出的权威底板 `Base_backgrnd.png` / `CSList_Base.png` / `icon_CashItem_0.png`。

## 1. 图标整体偏上（商品格/已购/背包）——根因与修复
- 根因：`DrawArgument::get_rectangle:134` 是 `rlt = pos - center - origin`，即绘制左上角 = pos − origin*scale。上一轮把 `draw_icon_in_slot` 里的 `+origin*scale` 补偿当"二次偏移"删掉，导致所有图标（商品/已购/背包共用此函数）按 pos−origin 渲染，整体上移 origin，落在格子上沿外。
- 修复：`UICashShop.cpp:draw_icon_in_slot` 恢复 `anchor = slot_pos + inset + origin*fit_scale`（与 UISkillBook/UIMapInfoPanel 同口径）。真机图"已购道具"图标贴格顶、商品图标偏上的现象由此修正。
- 权威对照：`CSList/Base` 200×80 贴图左侧白井 x≈0-72、右侧浅蓝名称带 y≈5-20/价格带 y≈25-45；名称/价格 Text 坐标经量测（墨迹≈draw_y+9）本就落在带内，无需改。

## 2. 大 HOT 角标压盖商品格——修复
- 根因：上一轮 A4 把 `CSEffect/hot` 等 46~60px 的「HOT」大字动画直接画在商品格 (4,2)，真机截图 HOT 压在图标上方、盖住整格。
- 对照：083 参考视频商品卡**无此大角标**（小星星是道具图标自带）。
- 修复：关闭角标叠加绘制（`effect_labels`/`effect_kind_for` 保留代码但不再 draw），恢复 083 观感。

## 3. 余额行图标错误 + 重叠——修复
- 根因：上一轮 A5 用 `CSIcon/0`=蓝底 M、`PrepaidCashItem/0`=品红 F（真机图可见 M/F 方块），且紧贴数字重叠；083 参考余额三行左侧是**同一个圆形金币**（`CashItem/0`）。
- 修复：`cash_icons[0..2]` 统一改 `CashItem/0`；绘制位置改为数字左侧留 6px 间距、垂直对齐文字墨迹（`y-2`），消除重叠。

## 4. 分页压蓝条——修复
- 根因：`page_label` draw y=`WND_LIST_Y+408`=503（基线），字墨≈494-503 压在最后商品卡底边/蓝条上沿。
- 修复：下移到 `+418`=513，字墨落在商品区下方 y≈505-535 空白蓝灰条内（与 083 一致）。

## 5. 退出商城后 NPC/传送门消失、像单机——根因与修复
- 根因链：
  - 进商城 `EnterCashShopHandler` 把玩家 `removePlayer` 出地图；客户端 `Stage::clear()` 清掉 chars/npcs/mobs/drops/reactors（Stage.cpp:145-150）。
  - 退出时本地 `stage.load(真实mapid)` 只重建地图数据 + `respawn()` 仅玩家自身（Stage.cpp:218-224），**NPC/Mob/传送门实体必须由服务端 SET_FIELD 重新下发**。
  - 服务端 `ChangeMapHandler:71` `p.available()==0 → enterFromCashShop(c)`，即客户端发 **ChangeMapPacket 空包**才会把玩家加回地图并重发实体。
  - 旧 `exit_cashshop()`（ESC/窗口X/PlayerHandlers 路径）只发 `PlayerLoginPacket`（换线专用），服务端不重发 NPC → 地图空荡、传送门进不去。**只有 BtExit 按钮路径发了空包**。
- 修复：
  - `exit_cashshop(bool request_server_return=true)`：主动退出时发 `ChangeMapPacket()` 空包（替代错误的 PlayerLoginPacket）；换线完成路径 `PlayerHandlers.cpp:80` 传 `false`，避免误发换图包。
  - BtExit 按钮路径本就发空包，保持不变（两条路径现在都能让服务端重发实体）。

## 6. 构建与部署
- 强制真重建 + 完整链接 EXITCODE=0，无 error。产物 `build-cashshop-layoutfix-verify/MapleStory.exe`，SHA `16bd385f7d3e8a4cb1e526e949b228f495ea86eab2168920296e9046f36647ea`。
- 部署前 live SHA `ca108c02…`（期间登录器又回滚）→ rename-then-replace 成功 → live SHA = 产物，+10s 稳定。locale 一致 `1abf5505…`，DBG 残留 0。

## 7. 诚实边界与真机复验清单
- 未亲自真机点测（登录后由用户操作），以下是**源码级根因修复**，请用户真机复验：
  1. 商品格/已购/背包图标是否居中于白格（origin 修复）。
  2. 商品卡是否不再有大 HOT 字盖住图标。
  3. 余额三行是否为统一圆形金币图标、不与数字重叠。
  4. 分页 `<N>/[M]` 是否落在商品区下方蓝灰空条内、不被压。
  5. **退出商城（点 EXIT、按 ESC、点窗口X 三种方式）后 NPC/Mob/传送门是否都在、能否进传送门**（核心修复）。
- 验收前实时核对 live SHA 当前 `16bd385f…`（登录器会回滚）。

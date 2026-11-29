# A 方案定点校验 · 商品链路 × tooltip × IMG origin（2026-11-27 17:15）

> 个人学习/技术研究，单机离线。参考端 083 视频仅校准，不作本端验收证据。

## 1. orange-wz 一手 origin/size 对照（128B key，load OK）
| 节点 | 尺寸 | origin | 代码用法 | 结论 |
|---|---|---|---|---|
| Base/backgrnd | 800×600 | 无 | 主底图，视口锁 800×600 | ✅ 与代码常量一致 |
| CSTab/Tab/1 | 508×78 | 无 | WND_TAB_X=272/WND_TAB_Y=17、SUB_STRIP_W=508 | ✅ 尺寸一致 |
| CSList/Base | 200×80 | 无 | PLATE_W=200/PLATE_H=80 | ✅ |
| CSList/BtBuy/Gift/Reserve normal | 37×19 | 无 | 三钮 plate+(80/119/148,53) | ✅ |
| CSChar/BtBuyAvatar normal | 60×19 | 无 | (16,237) | ✅ |
| CSStatus/BtCharge normal | 41×41 | 无 | (248,13) | ✅ |
| CSInventory/BtExEquip normal | 64×21 | 无 | 竖排 x=196 dy=22 | ✅ |
| PicturePlate/HowTo / HowToGift | 406×404 / 406×291 | 无 | 空态图居中 get_dimensions()/2 | ✅ |
| PicturePlate/ShortcutHelp | 322×359 | (161,181) | 帮助图居中 get_dimensions()/2=(161,179.5) | ⚠️ y 差 1.5px，肉眼无感，可接受 |
| CSNotice/4/0 | 266×21 | (0,0) | UICashBuyConfirm 五段贴图 | ✅ |
| CSEffect/new/sale/hot | 40×13/55×13/46×15 | (-8,-3)/(-8,-2)/(-4,-2) | Sprite draw(plate+(4,2))，Sprite 内部按 origin 定位 | ✅ 角标落商品格左上，与视频吻合 |
| CSIcon/0 / PrepaidCashItem/0 | 15×14 / 16×14 | (0,0) / (8,7) | 余额图标 Texture::draw(DrawArgument(左上角)) | ✅ Texture::draw 以左上角定位，origin 不叠加，两图标按左上角对齐无误 |

**重要澄清**：`Texture::draw` 用 `args.get_rectangle(origin,dimensions)`，传入 position 即左上角，内部按素材 origin 处理；`Sprite::draw(Point,alpha)` 才以 origin 为锚。所以余额图标（Texture）与角标（Sprite）用了正确的定位口径，此前的"Prepaid origin 不对齐"担心不成立，无需修。

## 2. 商品图片 / 名称 / 价格链路核查
- 图片：`draw_icon_in_slot`（`:344`）等比缩放居中填 64×64 白框；WIP 已修 icon.get_origin() 二次偏移。
- 名称：`item_name[i].change_text(name)` + `format_with_ellipsis(...,116)`（`:2028-2033`），超长省略号。
- 价格：`split_number` 千分位 + `cashshop.currency`（点券）+ count>1 追加 `({}个)`（`:2009-2021`）。
- 折扣：`discount_text/percent_text` 分支（`:1996-2007`）依赖 `item.discount_price`，但该字段**从未被赋值**——
  - s9 `CommodityFlag.BONUS`(bit3) 是「属性奖励」，非折扣价，`decode_modified_cash_item:114` 丢弃它；
  - Angel `CSDiscount` 贴图对应的是买赠点券返还（PB_CASH/PB_POINT/PB_GIFT），不是简单百分比。
  - **诚实结论**：折扣显示分支是"未接数据源的预留"，按"不臆造"原则保持不触发，不强行接 BONUS（会显示错误折扣）。视频中若有折扣商品，本端不会显示——这是有证据的已知差异，非本轮可安全闭环项。

## 3. tooltip 全链路（用户问"商城内 tooltip 都支持吧"）
- 底层：`UIStateCashShop.cpp:124-177` clear/show_item/show_equip/show_text 与 GAME 态同构；装备号段（1xxxxxx）走 EquipTooltip，其余走 ItemTooltip；`:183-186` 每帧派发先清 tooltip。
- 已支持（改前）：
  - 货板商品卡 `show_item_at_plate:2086`（send_cursor:1188）；
  - 右侧热销榜 `show_best_tooltip:2107`（:1193）。
- **本轮补齐真缺口**：已购道具 2×6 与背包 4×3 两区原本渲染了 icon 但无 tooltip。新增 `show_inventory_tooltip`（`:2136`），按 PURCH_X0/Y0 与 BACKPACK_X0/Y0 的 31×31 白格命中 `cash_inventory` 条目，装备/道具自动分流；在 send_cursor 挂载（`:1195`）。
- 结论：**商城内所有道具图标区（货板/热销榜/已购/背包）tooltip 现已全覆盖**。

## 4. 构建部署
- 强制真重建 + 完整链接 EXITCODE=0，无 error。产物 SHA `5ae4ac6c5039423b05f8febacf4af039900df6845988b66f94fa45f78a5f3989`。
- 部署：活动客户端 PID 225448 锁 exe，rename 失败但 cp -f 成功（加载间隙）；live SHA=产物，+10s 稳定。
- locale 一致 `72691b8b…`，DBG 残留 0。

## 5. 诚实边界
- 未做真机点测，不虚报验收。tooltip 全覆盖是源码链路结论，真机表现须用户确认。
- 折扣分支未接真实数据源（有证据的已知差异），不宣称支持折扣显示。

## 6. 真机点测清单
1. 商品卡/热销榜悬停 tooltip（改前已有，回归）。
2. 已购道具/背包格子悬停 tooltip（**本轮新增**）。
3. 商品图标居中、名称省略号、价格千分位 + `(N个)`。
4. 帮助图（BtHelp）、空态图观感（origin 差 1.5px 级别）。

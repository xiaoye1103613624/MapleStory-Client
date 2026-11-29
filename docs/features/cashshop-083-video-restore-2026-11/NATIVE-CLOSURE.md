# 083 商城资源原生闭环实现（2026-11-27 15:51）

> 个人学习/技术研究，单机离线。参考端 083 视频仅作校准，不作本端验收证据。
> 承接 `RESOURCE-AUDIT.md`：用户拍板「一定要原生闭环」，把值得闭环的资源项全部实现。

## 1. 审计修正（行号级复核后）
- **A3 CSNotice 购买确认**：审计误判为"仅注释"。实为**已闭环**——`IO/UITypes/UICashBuyConfirm.cpp:40-42` 已用 `CSNotice/4` 的 0..4 五段贴图 + Basic.img/CheckBox，购买确认窗已接。无需改。
- **A6 CSDiscount 折扣数字**：CSDiscount 是 `w/e/0..9/arrow/Line/total/bonus` 数字贴图族；本端 `UICashShop.cpp:update_items` 用 Text（A13B + split_number + `(N%)`）语义等价呈现，无坐标回归风险，按"最小改动"保留 Text，不贴图化（避免引入越界回归）。定性为**等价闭环**。

## 2. 本轮实现（A1/A2/A4/A5）
| # | 资源 | 实现 | 落点 |
|---|---|---|---|
| A4 | CSEffect 6 语义子组角标动画 | 旧实现把 82 节点塞扁平 `item_labels[]` 再按 `Label+1` 索引（NEW=14/HOT=5/SALE=17 全越界，角标从不显示）。改为按子组名 new/sale/hot/event/time/effect 建 6 个 `Sprite`（内含多帧动画），商品 label 经 `effect_kind_for()` 映射子组播放；`update()` 推进帧 | `UICashShop.h:213,378,419`、`UICashShop.cpp:245-258,370-395,528-532,652-654` |
| A5 | CSIcon/0,1 + PrepaidCashItem/0 余额图标 | 三币种余额文字左侧画原生图标（点券/枫叶点/抵用券） | `UICashShop.h:386`、`UICashShop.cpp:259-266,468-488` |
| A1 | PicturePlate/HowTo + HowToGift 空态图 | 商品列表空时画 406×404/291 原生说明图（购物车页签 menu_index==8 用 HowToGift），贴图缺失才退文字 | `UICashShop.h:394-395`、`UICashShop.cpp:279-284,489-498` |
| A2 | PicturePlate/ShortcutHelp 帮助图 | BtHelp 由"本地文字提示"改为切换 322×359 原生快捷键帮助图（覆盖层），ESC 先关图再退商城 | `UICashShop.h:396-397`、`UICashShop.cpp:281-284,632-636,816-825,1231-1238` |

## 3. 资源可用性总结
- `CashShop.img` 24 组 1188 节点经 orange-wz 128B key 全部解析成功，无损坏、无跨端 key 问题。
- 已用/闭环：Base/CSTab/CSChar/CSList/CSStatus/CSInventory/CSItemSearch/CSEffect(A4)/PicturePlate(A1/A2)/CSIcon+Prepaid(A5)/CSNotice(A3 既有)。
- 等价闭环或显式预留：CSDiscount(A6 Text 等价)、CSLocker/NewItem/GuideWords/CashItem（Text+IconData 等价）、CSGift/CSChangeName/CSTransferWorld/CSWebMsg/CSMemberShop/CS3thEvent（赠礼/改名/转区/会员店/MTS 非本需求，按"不发明能力"预留）。
- **结论：083 商城资源在商城功能中已最大程度原生闭环，剩余未用均为等价实现或明确预留，非缺陷。**

## 4. 构建与部署（铁律三证）
- touch 源 + 删 `x64/obj-Release/UICashShop.obj` 强制真重建。
- 临时 OutDir `build-cashshop-native-fx-verify/` 完整链接 **EXITCODE=0**，无 error；warning 均为既有（ex/stance 未引用等），无新引入。
- 产物 `MapleStory.exe` 5,986,304 B，SHA `c94006c00b5b5d43ea32fffba4df0725b8f484ccdc45b5e50eac10a70895f8d0`。
- 覆盖前 live SHA `34037531…`（期间登录器又替换过 exe）→ 备份 `MapleStory.exe.bak-nativefx-<时间戳>` → `cp -f` 覆盖。
- **SHA 三处一致**：产物 = live(立即) = live(+8s) = `c94006c0…`。
- **额外修复**：发现 live 的 `locale/zh-CN.ini`/`en-US.ini` 是旧版（缺上一轮的 `cashshop.count_suffix`），会导致 `(11个)` 后缀在真机显示异常；已同步仓库最新 locale 到 live，两边 SHA 一致 `72691b8b…`，`count_suffix` 均存在。

## 5. 诚实边界
- **未做真机点测**：进程僵死无法自抓截图，不虚报验收。
- live exe/locale 会被登录器替换，验收前实时重取 SHA 比对。

## 6. 真机点测清单（本端截图为准）
1. 商品角标：热卖/新品/折扣商品左上角出现原生 CSEffect 动画角标（NEW/HOT/SALE），且会动。
2. 余额行：点券/枫叶点/抵用券数字左侧有原生小图标。
3. 空商品列表：显示原生 HowTo 说明图（购物车页签空态为 HowToGift）。
4. BtHelp：点帮助钮弹出原生 ShortcutHelp 图，再点或 ESC 关闭（ESC 不直接退商城）。
5. 购买确认窗：仍为 CSNotice 五段贴图 + 支付勾选（回归项，未改）。
6. 折扣商品：`(...点券 (N%)` 显示正常（依赖已同步的 locale），count>1 显示 `(N个)` 后缀。

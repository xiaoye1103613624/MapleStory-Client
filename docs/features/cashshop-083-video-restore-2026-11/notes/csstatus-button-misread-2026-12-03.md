# 商城底部第三钮翻案 + CSItemSearch 取证（2026-12-03）

## 背景
用户纠正："按参考端截图为准，资源都一套所以说是支持的"。此前我曾把商城底部第三钮读成"首页"并让用户拍板"保留优惠券 vs 改首页"。

## 翻案1：第三钮根本不是"首页"——我读图错了（已实证）
- 参考端截图 `商城.png`（sha256 c5303951…，用户标参考端）底部放大 crop（region 690,590-1030,660）：四钮依次为 **充值 / 点券确认 / 领取道具 / EXIT**。
- 本端 WZ（orange-wz 10012，128B key + TSPHKw== + autoParse:true，root `Data/UI/CashShop.img`）：`CSStatus` 仅 4 子节点 `BtCharge/BtCheck/BtCoupon/BtExit`；导出 normal/0 目视：
  - BtCharge 41×41 = 充值
  - BtCheck 41×41 = 点券确认
  - BtCoupon 41×41 = **领取道具**
  - BtExit 168×49 = EXIT
- 结论：参考端第三钮与本端 BtCoupon 完全一致（都是"领取道具"），**不存在"首页 vs 优惠券"缺口**。此前让用户拍板的问题基于错误前提，撤销。本端无需改动。
- 教训：像素文字必须放大 crop 后再下结论，不能凭缩略预览猜字。

## 翻案2：我说"另一套WZ/资源不支持"措辞错误
- 用户"资源都一套"成立：orange-wz 实测本端 `CashShop.img/CSItemSearch`（265×135 PopUp / PopUp1 264×274 / BtAllItem 61×17 / BtBuy 38×17 / BtCancel 38×17 / Price 档位 0-1000/1000-3000/3000-5000/5000-50000）节点**均有**。
- 我之前"资源不支持/残留"的说法不严谨，更正为：资源确实支持，问题是原生逻辑入口未定位到。

## 未决（不再凭猜下结论）
- IDA（Angel.i64，13337）查证：
  - `CCashShop` 共 67 函数，无 OnSearch/SearchItem/RemoveCart 一类 handler；
  - 字符串 `p.img/CSItemSearch/Price` @0xaf286c 存在，但 `XrefsTo` 为空（无代码直接引用），不足以证明原生走这套搜索面板；
  - 全库 `func_query` 按 CashShop/CSItem 命名搜无搜索类结果。
- 因此"原生083是否实际显示 CSItemSearch 搜索面板"目前**证据不足**：资源在 ≠ 原生用它。按 skill 门禁5（禁止想象开发），不据资源存在就接控件。
- 下一步取证方向：GBK 字符串（中文客户端）搜"搜索"相关 UI 文案；按 `CSItemSearch/backgrnd` 等节点名全字符串表搜引用；必要时 REA 挂 IDA provider 追 UI 创建链。

## 真机/验收
全部为 orange-wz + IDA 静态取证，**未真机点测**。本轮未改任何业务代码（ UICashShop.cpp 的 M 状态来自此前赠礼P0改动，已部署 SHA c9998e17）。

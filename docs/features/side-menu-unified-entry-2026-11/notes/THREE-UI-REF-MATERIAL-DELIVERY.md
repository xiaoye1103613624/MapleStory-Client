# 三 UI 真素材返工交付（2026-11-30 23:18）

> 用户指出前序"用文字兜底/借 ItemProtector"是错的——参考包 `E:\MXD\扩展改动\` 自带完整素材。三块全用参考包原生资源返工。源码+编译证据，未真机点测。

## 已部署
统一全量 Rebuild EXITCODE=0，产物 `fb474f7af4c8c36ecd94facbf4b149c78f7ae4d75ac1efe69d890188089aa2b4`，live SHA T+8s 一致，备份 `_backup_3ui_ref_20261130_231804\`。

## 资源导入（同 key，独立 img 零破坏）
- 用户指路后确认三套参考包都是 GMS key(TSPHKw==)，与 live 同 key。
- 参考 `收纳背包/storagebag.zip/UI.wz` 的 `Bag/BtOreBag` 四态 + `融合外观/Anvil WZ/UI.wz` 的 Synthesizing 窗，用 create_img_file(GMS)+copy_paste+save_as 导出为独立 `Bag.img`(26458B)/`Synthesizing.img`(197199B) 导入 live Data/UI（probe 真PNG）。
- 美容院 `beautyRoom` 资源本就在 live New.img（前序已确认），无需导入。
- 关键教训：`save_as` 直接往 live UIWindow.img 根写会丢原有 12MB 内容——改独立 img 方案（V技能/HEXA窗验证过），零破坏。

## 三块落地
### 1. 扩展背包按钮（bag-btn-ref）
- `UIItemInventory.cpp` BT_BAG 两处（展开/折叠）改用 `nl::nx::UI["Bag.img"]["BtOreBag"]` 四态 MapleButton，位置按参考 `storagebag.cpp:1157-1183` 的 **(97,6)**（BtFull 左边一格，间距28px）。
- 删除前序"扩展背包"文字兜底块。点击 emplace<UIBagWindow> 逻辑未动。tab 保留 i18n 文字（用户拍板）。
- 字节安全编辑（GBK/UTF-8混合+CRLF），CRLF 2319→2315、size 83109→83242。

### 2. 美容院对齐图4（beauty-refine）
- 三 tab 文案「造型/整容/发型」→「发型/脸型/皮肤」（原始缺陷，非 beauty-impl 回归）；新增顶部「120x120」标识（.h:123 成员 + cpp:87/328/390 两分支绘制）。
- 2行3列6槽/头像(CharLook)/名字/应用发型+删除按钮（四态互斥/Delete二次确认/空槽保存）——前序 beauty-impl 已实现，本次核对符合图4，未改。

### 3. 融合外观 Synthesizing 原生窗（anvil-refine）
- `UIAnvilDialog.{h,cpp}` 资源从借 ItemProtector 改为 `nl::nx::UI["Synthesizing.img"]["Synthesizing"]`：backgrnd 186×195、BtOk/BtCancel/BtExit 四态、Effect/0..11 12帧动画（100ms循环）。
- 保留双槽命中矩形/图标基线/四类校验/拖放+点选/cashSlot从CASH find_item(5900000)/0x4F发包/结果提示。
- 未碰 ItemParser（lead 已回退到 HEAD——服务端 PacketCreator.java:788-790 明确不下发 anvilItemId，多读4B会导致进不去游戏；视觉替换走独立 FUSION_ANVIL_SYNC 包，未实现）。

## 诚实边界
- 全部源码+编译证据，**未真机点测/未抓包**。需用户当前端截图验收：扩展背包右上角 BOLSA 按钮位置/观感、美容院 120x120 标识位置与头像布局、融合外观 Synthesizing 窗渲染/拖放/动画、服务端扣道具+换线重登。
- 服务端仍需用户 mvn package + 重启（收纳背包 BAG_WINDOW 协议 + 融合外观扣道具）。
- live exe 部署后注意并发会话可能覆盖，验收时实时核 SHA。

# 美容院 甲方案道具拦截 + tab 贴图澄清

日期：2026-12-11 · 分支：feature/dev_0.0.1。用户选甲方案 + 问"分类 tab 两个都是发型？发型外观和颜色区分吗？"
所有结论 file:line 级 + orange-wz 导出的贴图字节证据。

## 一、甲方案（道具使用拦截）——已实现

### 文档语义（权威）
文档包 `beautyshop.cpp:1221-1249` hook `SendConsumeCashItemUseRequest`/`SendEtcCashItemUseRequest`/
`get_consume_cash_item_type`：玩家消费 5920000 → 吞原生包 → `SendUnlockSlot(pos)` 发 `[0x174][4][pos]`。
本端无 Detours，改用 CASH 道具双击链拦截（等价语义：吞原生 USE_CASH_ITEM、改发 unlock）。

### 本端实现（改动）
- `IO/UITypes/UIItemInventory.cpp:49` 新增 `#include "../../Net/Packets/BeautyPackets.h"`。
- `UIItemInventory.cpp:1104-1111`（`doubleclick()` 的 `case CASH:` 内，紧跟 5900000 拦截之后）：
  ```
  if (item_id == 5920000) {
      LOG(... "beauty unlock dblclick" ... cashSlot=slot);
      BeautyUnlockPacket(static_cast<int16_t>(slot)).dispatch();
      break;   // 吞掉原生 USE_CASH_ITEM，避免与私有 unlock 双扣
  }
  ```
- `slot` = `slot_by_position(cursorpos - position)`（:912），CASH tab 栏位，与服务端
  `BeautyHandler.handleUnlock`（Java:66-70 从 CASH 栏 pos 校验 id 并 removeFromSlot 扣 1）语义一致。
- `BeautyUnlockPacket`（BeautyPackets.h:49-58）发 `[0x174][4][short cashSlot]`。
- 编码注意：UIItemInventory.cpp 是 GBK/混合编码，用 Node 按 latin1 字节保真插入纯 ASCII 代码，
  GBK 中文注释字节未改动（全量构建通过佐证）。

### 旧入口处理
美容室窗口内的隐形 `BtUnlock`（AreaButton，不可见）保留但不依赖——甲方案主入口是背包双击道具。
无冲突：服务端 unify 于 handleUnlock 扣道具，不再有第二处扣减。

## 二、tab "两个发型" 澄清——是 WZ 素材缺陷，非代码错误

### 铁证（orange-wz 从 live New.img/beautyRoom 导出，GMS key + TSPHKw==）
- `tab:Tab/normal/0`、`normal/1`、`normal/3` 三张贴图各 43×17。
- 放大识别烘焙文字：**节点0 = 「发型」、节点1 = 「整容」、节点3 = 「发型」**。
- `cmp` 字节比对：**normal/0 与 normal/3 完全相同（IDENTICAL）**，normal/1 不同；
  selected 三态同理（0 与 3 identical）。
- 文档 README:98-100 声称 0=Hair、1=Face、3=Skin，但 WZ 里 0 和 3 贴图都是"发型"——
  文档包自带素材缺陷：Skin tab 错用了 Hair tab 的贴图。

### 本端 tab 映射（代码）
- `TAB_LABEL[3]={发型,脸型,皮肤}`（cpp:29）、`TAB_NODE[3]={0,1,3}`（cpp:31）。
- 逻辑上三 tab 是 发型(Hair)/脸型(Face)/皮肤(Skin) 三部位，语义正确、无重复。
- 但**视觉上**用户看到节点0(发型) 和节点3(同一张发型图) 长得一样 → "两个发型"的观感成立。

### "发型外观和颜色区分吗？"
文档三 tab = Hair(发型款式)/Face(脸型)/Skin(肤色)：
- 发型外观保存在 Hair tab（id = 发型 id），脸型在 Face tab，肤色在 Skin tab；
- **文档没有"发型 vs 发型颜色"的区分**，也没有 HairColor/FaceColor 对应的 tab。
- live WZ 里确实有 `Slot/HairColor/0-7`、`Slot/FaceColor/4-7`（11×11 色块）节点，
  但文档 §4 素材清单和 v83 源码都没有引用它们——是扩展包附带的未使用素材，
  不是文档功能的一部分。
- 结论：按文档，造型区分是"三个部位"（发型/脸型/肤色），不是"外观 vs 颜色"；
  "两个发型 tab"是 Skin tab 贴图误用 Hair 贴图所致，纯素材问题。

### 修复选项（待用户拍板，本轮未改素材）
- **甲**：用 Photoshop 重绘 Skin tab 贴图（节点3 normal/selected 改成"皮肤"字样），走 orange-wz 换图门禁；
  需 Photoshop MCP + 用户确认"从文档观感还是原生"。
- **乙**：代码层在 tab3 上叠加一个自绘 Text「皮肤」（A12M 白字）盖住原"发型"烘焙字——
  改动小但不改 WZ，可能与烘焙底字叠影。
- **丙**：保持现状（逻辑正确，仅视觉重复），不改。
素材改动属 UI 位图重绘，爆炸半径与授权面大于代码，本轮不擅动，等用户定甲乙丙。

## 三、验证
- 全量 Rebuild：build-beauty-itemhook-20261211.bat，MSBuild v142 /t:Rebuild，**EXITCODE=0**，
  `_xy_test_temp/build-beauty-itemhook-20261211/out/MapleStory.exe` 生成（6,469,632 B，17:00）。
- build.log 中 UIItemInventory.cpp 编译通过（403 次引用），GBK 字节未损坏。
- 真机未点测、未核对 live SHA，不声称"已部署/已修复"。

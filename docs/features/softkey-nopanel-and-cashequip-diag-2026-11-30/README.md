# 喇叭软键盘 + cash 时装穿戴失败 取证与实施（2026-11-30）

## 一、喇叭双击弹软键盘 —— 已修（编译部署）

### 根因（源码行号级）
- 双击链路：`UIItemInventory.cpp:858 doubleclick` → `:1140 prefix==507` → `:1142-1148` 打开 `UIMegaphoneBasic`/`UIItemMegaphone` 背景窗 → 构造末尾 `open_softkey()`（UIMiscShells.cpp:2899/:2700）→ `emplace<UISoftKey>`（:2925/:2740）。
- `UISoftKey::draw`（UISoftKey.cpp:180-189）的 `UIElement::draw` 画背景 + 全部键帽按钮（软键盘面板）+ textfield。所以喇叭双击出现"输入框 + 软键盘面板"两个 UI 叠加。
- 主流输入框（UIChatBar:244、UIMessenger:54-66、UILogin:373、UIItemInventory 页码:413）都是内嵌 Textfield + 物理键/IME，无软键盘面板。喇叭属于 `emplace<UISoftKey>` 家族（全库 ~38 处），与"默认物理键"体验不一致。

### 改法（`Mode::TextNoPanel`）
- `UISoftKey.h:39-43` 枚举加 `TextNoPanel`。
- `UISoftKey.cpp`：构造期 no_panel 时不画键区托盘 + 功能键 + 37 键帽（:90-112），保留 frame/title/BtClose 关闭钮；`min_text_len`（:68）、文本 tip（:169）、`end_ascii_text_input` 物理键通道（:213）、提交门禁（:289）四处把 `mode == Text` 改为 `mode != Pic`，让 TextNoPanel 与 Text 同为文本输入模式。
- 两个喇叭调用点（UIMiscShells.cpp:2932/:2747）emplace 时传 `UISoftKey::Mode::TextNoPanel` —— 只弹输入框（标题栏+关闭钮），物理键盘输入，不再弹键帽面板。
- 编译 0 error，SHA `475990fb`，已部署 live。

### 原生口径（诚实）
本端喇叭从设计笔记（r37/r52/r60 等）起就走 SoftKey，V17.7 有 SoftKeyboard 素材，倾向"原生用软键盘"；但 REA 因 GBK 编码搜索 n=0，无一手反汇编铁证。用户诉求（纯物理键输入框）属体验优化，是否偏离原生无法定论，真机未验。

## 二、cash 时装穿戴失败 —— 根因分析（未修，缺 itemid 无法 WZ 级验证）

### 真机报错（用户提供）
```
Chr Admin tried to equip 褐短鞋 into slot -107
Chr Admin tried to equip 白棉T恤 into slot -112
Chr Admin tried to equip 上古神器Ψ耳钉 into slot -111
Chr Admin tried to equip 尖兵尼奥手套 into slot -107
... 黄金铠甲 into slot -111 / 灰修炼服 into slot -112 ...
```
dst = -107/-112/-111 是现金镜像槽（=-(100+BP)）。

### 校验链（源码行号级）
- 服务端 `ItemInformationProvider.java:1987 canWearEquipment` → `:1996 EquipSlot.getFromTextSlot(islot).isAllowed(dst, isCash(id))`。
- `EquipSlot.java:126-142 isAllowed`：cash 镜像只认 `allow > -100 && slot == allow - 100`（:135）；明文禁止恢复 `return cash && slot < 0` catch-all（会出"帽子装备到宠物"事故）。
- `getEquipmentSlot`（ItemInformationProvider:603-657）：prefix 115/116/118/119/120/166/167/1712/1713 强制覆盖 islot，其余读 WZ `info/islot`（:654）。
- `isCash`（:1863-1874）：itemType==5→true；itemType==1→查 WZ `info/cash`==1。
- 客户端 `EquipData.cpp:76 cash = src["cash"].get_bool()`、`:153 from_islot(src["islot"])` 映射 eqslot。

### 根因判定（基于报错的确定性分析）
把报错 dst 与装备正确 BP 对照：
| 装备 | 正确槽(BP) | 正确 cash dst | 实际 dst | 判定 |
|---|---|---|---|---|
| 褐短鞋/菖蒲木屐 (SHOES) | -7 | -107 | -107 | **dst 正确但仍失败** |
| 白棉T恤/灰修炼服 (TOP) | -5 | -105 | -112(RING) | **客户端 eqslot 算错** |
| 上古神器耳钉 (EARACC) | -4 | -104 | -111(WEAPON) | **客户端 eqslot 算错** |

两条独立根因：
1. **客户端 eqslot 映射 bug**：部分 cash 时装的 `from_islot`（EquipData.cpp:153）没识别其 WZ islot，fallback 到按 index 的号段表（:222-260）算错槽（T恤→RING -12、耳钉→WEAPON -11）。需这些装备的 itemid + WZ islot 才能定位是哪类 islot 字符串没被 from_islot 覆盖。
2. **服务端 isCash 与客户端不一致**：鞋的 dst=-107 是正确的 cash 镜像位，但仍被拒绝——说明服务端 `isCash(id)=false`（:1873 读 WZ info.cash 失败或该装备 itemType 判定问题），导致 :135 的 `cash && ...` 不成立。

### 为什么未修（诚实边界）
- 报错只有装备名、无 itemid；反查 live `String/Eqp.img` 的 name 值需逐节点遍历（search_node 只搜路径名），subagent 因 node_impl.hpp 编码问题失败。缺 itemid 就无法用 orange-wz 验证这些装备的 WZ islot/cash 字段，无法区分"客户端 islot 表缺项"还是"服务端 cash 判定差异"。
- 服务端 `isAllowed` 是全局安全校验（注释明令禁止 catch-all，防止"帽子装宠物"事故），盲改会造成经济/装备错配回归。
- 结论：**已定位到两条根因方向 + 精确校验链，但因缺 itemid/WZ 证据未落地代码**，非"已修复"。

### 补充取证（WZ 实证，推翻部分假设）
用 orange-wz 查到报错装备的 live WZ（String/Eqp.img 反查 id + Character/大类/0104xxxx.img 查 info）：
- 黄金铠甲=1040000，islot=Ma（TOP，正确），**WZ 无 cash 节点**
- 白棉T恤=1040002 islot=Ma（TOP）、灰修炼服=1040017 islot=Ma、褐短鞋=1072008 islot=So（SHOES）
- 这些是**普通装备**（无 cash 标记），islot 均正确。

推翻的假设：不是"客户端 from_islot 映射错"（islot 都对）、不是"服务端 isCash 差异"（这些本就不是 cash 装）。

新判定（更可能）：`EquipItemPacket:79` 的 dst = `-(wire_bodypart + (cash?100:0))`。报错 -111(wire11=WEAPON)/-112(wire12=RING) 与装备正确槽（TOP=5/SHOES=7）不符 → **是穿戴时目标槽选错**（拖拽落到错误格 / 自动穿戴选错），服务端 `canWearEquipment` 正确拒绝了"T恤→武器位、衣服→戒指位"——**这类日志是反作弊正常工作的证据，不是 bug**。
- 唯褐短鞋 dst=-107（SHOES 正确位）仍失败需要单独看：其 cash 标记、wire(SHOES=7) 与服务端 isAllowed 对照；但报错时刻玩家可能拖到了 cash 镜像位而该装备非 cash。

### 下一步（需用户给真机操作细节，避免继续在错误假设打转）
1. 明确"哪件装备、拖到哪个格子、是双击自动穿戴还是手动拖拽"，我据此定位是 UI 槽位命中（UIEquipInventory.slot_by_position）还是自动穿戴（find_equipslot）的问题；
2. 若只是"日志刷 WARN 但装备实际能穿"，那属于反作弊提示文案/日志级别问题，可单独降噪，不是功能 bug。

## 三、真机复验（软键盘，待用户）
1. 双击普通喇叭/道具喇叭：只弹输入框（标题栏+关闭钮），不弹 37 键软键盘面板；物理键盘可输入、回车发送。

## 四、诚实声明
软键盘修复为源码+编译+部署证据，真机未验；穿戴问题仅根因分析，未改码、未验证，明确不宣称修复。

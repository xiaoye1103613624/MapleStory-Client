# step4 布局/交互与频道页木牌：MinMS 原生 vs 当前端对照（2026-11-28 只读）

> 证据口径：MinMS 源码（E:/project/MinMS）+ 当前端源码 + 用户当前端真机截图（2 张，视为当前端证据）。
> **本轮只读，未改代码，未做真机点测**。用户截图用于判定当前端实际表现，不作原生权威。

## 1. 「设定角色」面板(charSet) 在左还是右？

**MinMS 原生 = 右侧**：
- `UICharCreation.h:82` `LAYOUT_OFFSET{283,76}` 把 800×600 锚点放进 1280×720。
- `UICharCreation.cpp:56` `charSet` at(450,115) → 屏幕 **(733,191)**。
- `:57-65` 9 行 avatarSel at(461,217..369) → 屏幕 x≈744（右侧）。
- `:500-508` 名称标签 facename..gendername at(591,214..366) → 屏幕 x≈874（更右）。
- `:496` 角色预览 newchar at(360,348) → 屏幕 ≈(643,424)（中间偏左）。
- 即：原生是「角色预览在左/中，设定角色面板+9行+名称标签在右」。

**当前端 = 左侧**：`UICommonCreation.cpp:707` `classic_charset_pos=(323,150)`，面板在 x=323..548（左），角色 `newAvatarPos=(627,430)`（中）。**左右与 MinMS 原生相反**。
- 历史 `native-step4-layout.md:77` 已明确标 `(323,150)` 是"几何避让推导、低置信度、无 exe 立即数/img pos/原生截图"——现在 MinMS 源码给出了原生锚点，证明推导方向与原生相反。

## 2. 「确定/取消」是否与设定角色面板一体、在下方？

**MinMS 原生 = 与面板一体，且随阶段下移**：
- 构造 `:67-68`：OK/Cancel at(482,292)/at(555,292) → 屏幕 (765,368)/(838,368)。
- 命名态 draw `:267-268` 回到该位置；外观态(`:433-434`) 下移到 at(486,445)/at(560,445) → 屏幕 (769,521)/(843,521)。
- `native-step4-layout.md:58-59` 位图实测：charSet 底部小板 x≈22..200,y≈323..377（板内）放 BtYes/BtNo/BtCheck/dice——即按钮属于 charSet 面板底部区域。

**当前端**：`UICommonCreation.cpp:555-556` BtYes/BtNo 固定在 (748,333)/(822,333)（命名页锚点），step4 通过 `set_classic_yes_no(1)`(`:911`) 只换坐标到 `classic_yes_avatar/no_avatar`（`:711-714` 仍等于命名页锚点 `classic_yes_name/no_name`）→ **按钮不随阶段下移到面板底板**，与原生不符。

## 3. 四维属性摇骰子 vs 设置穿戴 是否分开？

**MinMS 原生 = 不分开**：
- `:194-203` `randomize_look()` 一次随机 hair/face/skin/haircolor/top/bot/shoe/weapon 全部项。
- `:435-450` 命名确认后一次性激活 9 行左右箭头逐项微调，没有"骰子阶段/穿戴阶段"两次切换。
- MinMS 没有 statTb/dice/BtCheck 节点引用（grep 零命中）。

**Angel(v083) 资产**：`native-step4-layout.md` 有 `dice/0..3`、`statTb`(力量/敏捷/智力/运气)、`BtCheck`(重复检测)、`charAlert`——Angel 084 精简包里有这些资产，但布局/显示时机 **无 exe xref 可钉**（native-evidence.md:121-124）。当前端把 dice 当随机动画、statTb 当属性展示、BtCheck 当"重复检测/更新"，属**基于资产的合理实现，非 MinMS 源码可证**。

**诚实边界**：用户问"从 angel/minms 查清楚了吗"——
- MinMS：查清了（三态同窗、面板在右、按钮随阶段下移、一次随机全项）。
- Angel：exe 强壳，IDA 只钉到 step4 存在（`:103-106`），**拿到不第二个窗口布局立即数**；dice/statTb/charAlert 的显示时机无 xref。不能宣称"查清"。

## 4. 频道页为何只剩一个牌子？

**MinMS 原生**：`UIWorldSelect.cpp:133-150` 按服务端 `worlds` 列表逐个建牌（一个世界一个 `BtWorld/{wid}` 或 `button:{wid}`）；`:115-120` `worlds.empty()` 时打印日志直接 return，**不建背景空牌**。
- 即：原生也是"有几个世界几块牌"，没有"无地区也画一排空背景木牌"的逻辑。

**当前端**：`UIWorldSelect.cpp:1186-1194` 空列表分支会画 `WS_MAX_WORLDS` 个空牌（`BtWorld/e`），但当前 live `Login.img/WorldSelect` 无 `e` 节点 → 空 Texture → 实际不显示；有 1 个世界时（截图 SCANIA 蓝蜗牛）`draw_world()` 只建 1 块有效牌，其余空牌源缺失 → **只剩一个牌子**。
- 结论：牌子数量=服务端世界数，符合 MinMS 语义；"一排背景木牌"在当前精简资源包里没有对应资产，属资源约束，非代码丢失。

## 结论汇总（逐条对应提问）
1. charSet 原生在**右**，当前端在**左**（与 MinMS 反）——布局偏差，需按 MinMS 锚点重排。
2. 确定/取消原生与面板一体、随阶段下移到底板；当前端固定命名页坐标——交互偏差。
3. 原生不区分骰子/穿戴阶段（一次随机+逐项微调）；Angel 资产有 dice/statTb 但显示时机无 xref——"分开设置"未被源码证实。
4. 频道页牌子数=服务端世界数，原生也不画空背景牌；当前端缺 `BtWorld/e` 资产导致空牌不显示——资源约束。

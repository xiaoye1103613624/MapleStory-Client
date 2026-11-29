# 魔女森林(CN_50100) 隐藏资源/逻辑线索只读调研报告

> 调研日期：2026-11-24　|　性质：**只读**，除本报告外未改任何业务文件
> 目标：在 192 客户端 WZ 中找齐本端漏掉的 4 类资源/逻辑线索（抽奖历史滚动列表 / 评级文字与金边 / 奖励格物品图标 / 抽奖动画与倒计时位置）
> 证据口径：所有结论带 `file:line` 或 WZ 节点路径；截图来源端为本端 192 客户端资源解包（非参考端实机截图），仅作像素取证。

## 0. 取证方法与工具链

- WZ/IMG 解析一律走 orange-wz MCP（符合 `AGENTS.md §1/§3`）：端点 `http://127.0.0.1:10012/mcp`，`load_files` 用 128 字节 key（`tools/_gms_key_128.b64`，`ivBase64=AAAAAA==`），`exclusive=false`，`load → query → unload_all` 收口。
- 临时脚本（本次新建，均为只读用途，产物写入 `tools/_audit_hidden_out/`）：
  - `tools/_audit_hidden.py`（WZ canvas PNG 导出）
  - `tools/_audit_hidden_string.py` / `_audit_hidden_broadcast.py` / `_audit_hidden_bc2.py`（String_000.wz 文案搜索）
  - 导出 PNG 由 `get_node_tree_json(includePng=true)` 的 `png` 字段 base64 解码得到（关键：字段是纯 base64，无 data-uri 前缀）。
- 静态证据：`docs/features/ui006-cn-port-2026-11/evidence/uicn_full_tree.json`（UIWindowCN.img 全节点树，20418 行）、`evidence/canvas_manifest.txt`（315 行）、`evidence/imgs/*.png`。
- 全树数据：CN_50100 子树共 **1074 节点**（LIST 75 / CANVAS 263 / VECTOR 250 / INT 219 / STRING 267），直接子节点 28 个（`notes/wz-deps.md:58-91`）。

---

## 1. 任务1：CN_50100 下 rank/grade/A/SS/rare/gold/frame/board/record/log/list/scroll/history/notice/$ 关键词节点

对 `uicn_full_tree.json` 的 CN_50100 子树逐节点按名匹配（大小写不敏感，`A` 按独立 token，`pressed` 中的 “ss” 属误命中已剔除），结果如下（完整 nodePath / 类型 / 尺寸 / origin / value）：

| nodePath | 类型 | 尺寸 | origin | value / 备注 |
| --- | --- | --- | --- | --- |
| `UIWindowCN.img/CN_50100/Grade` | LIST_PROPERTY | — | — | 5 帧 CANVAS（详见 §2/§5） |
| `UIWindowCN.img/CN_50100/Grade/0..4` | CANVAS_PROPERTY | 23×13 / 32×13 / 33×13 / 32×22 / 42×22 | 无 origin 子节点（默认 0,0） | 每帧仅 `_hash` STRING |
| `UIWindowCN.img/CN_50100/Type` | LIST_PROPERTY | — | — | 5 帧 CANVAS（详见 §2） |
| `UIWindowCN.img/CN_50100/Type/0..4` | CANVAS_PROPERTY | 20×20 / 20×20 / 26×26 / 38×38 / 41×41 | 无 origin 子节点 | 每帧仅 `_hash` STRING |
| `UIWindowCN.img/CN_50100/Result/layer:frame` | CANVAS_PROPERTY | 803×713 | (0,0) | 结果层金边/装帧覆盖图 |
| `UIWindowCN.img/CN_50100/Result/EffectSS` | LIST_PROPERTY | — | — | 65 帧（详见 §2） |
| `UIWindowCN.img/CN_50100/button:Notice` | LIST_PROPERTY | — | — | 4 state×1 帧，14×15，帧 origin (-683,-51)（`canvas_manifest.txt:290-293`） |
| `UIWindowCN.img/CN_50100/Notice` | LIST_PROPERTY | — | — | 子结构详见 §3 |
| `UIWindowCN.img/CN_50100/Notice/button:Close/class` | STRING_PROPERTY | — | — | `value='CloseWindowButton'` |
| `UIWindowCN.img/CN_50100/Notice/$scroll` | LIST_PROPERTY | — | — | enabled/disabled 两组滚动条图（详见 §3） |
| `UIWindowCN.img/CN_50100/Notice/$slot_contents` | LIST_PROPERTY | — | — | `lt=(16,34)` / `rb=(399,622)` 向量（**可滚动内容矩形**） |

**未命中**：`rank`、`rare`、`gold`、`board`、`record`、`log`、`list`（节点名层面）、`history` 这些词在节点名上**均无直接命中**；唯一与“历史记录”相关的是 `Notice/$scroll` + `$slot_contents`（见 §3）。`A` 独立 token 无命中——评级文字不是单独节点，而是烧在 `Grade/0..4` canvas 位图里（§5）。

CN_50100 下 **非 hash 的 STRING 共 32 条**，全部是 UOL 引用（`_inlink`/`_outlink`）加 1 条 `class=CloseWindowButton`，**没有任何评级/广播文案字符串**（证据：`tools/_audit_hidden.py` 对全树 STRING 的 dump；`notes/wz-deps.md:93-107` 的链接清单）。

---

## 2. 任务2：Result 节点全部子节点、rewardSlot / rewardBg / Grade / Type / 动画帧数

`UIWindowCN.img/CN_50100/Result` 是独立 LIST，含 **155 个 CANVAS**（静态树 dump 见 §取证脚本；manifest `canvas_manifest.txt:135-289`）。分组（不只前 16 个）：

### 2.1 Result 直属 16 个 canvases（`canvas_manifest.txt:135-150,279-289`）

| 节点 | 尺寸 | origin | 说明 |
| --- | --- | --- | --- |
| `Result/backgrnd` | 803×713 | (0,0) z=-5 | 结果层底板 |
| `Result/layer:backgrnd` | 1×1 | (0,0) | `_inlink → Result/backgrnd` |
| `Result/layer:frame` | 803×713 | (0,0) z=5 | 结果层装帧/金边覆盖 |
| `Result/layer:title50` | 194×30 | (-304,-128) | 普通池结果标题 |
| `Result/layer:title100` | 243×29 | (-280,-129) | 高级池结果标题 |
| `Result/layer:rewardBg0` | 1×1 | (-226,-229) | `_inlink → Result/rewardSlot/0` |
| `Result/layer:rewardBg1` | 1×1 | (-349,-229) | `_inlink → Result/rewardSlot/0` |
| `Result/layer:rewardBg2` | 97×98 | (-472,-229) | 实体槽底 |
| `Result/layer:rewardBg3..7` | 1×1 | (-164,-330)/(-287,-330)/(-410,-330)/(-532,-330)/(-226,-429) | 均 `_inlink → layer:rewardBg2` |
| `Result/layer:rewardBg8/9/10` | 1×1 | (-349,-429)/(-472,-429)/(-349,-330) | `_inlink → rewardSlot/0` |

### 2.2 `Result/rewardSlot/0..4`：5 个 97×98 CANVAS，**均无 origin 子节点**（默认 0,0）

证据：`uicn_full_tree.json` 原始 dump，`rewardSlot/0` 只有 `_hash` 一个子节点（`tools/_audit_hidden.py` 的 `tree_rewardSlot.json`）。PNG 导出显示是**深色渐变空槽底**，物品图标由运行时叠加（`ItemData::get(id).get_icon()`）。

### 2.3 `Result/Effect` 与 `Result/EffectSS`：各 **65 帧**（0..64）

- `Effect/0..61`：665×624，org (-70,-60)（帧 0 为 (-69,-60)/(-70,-60) 微差）。
- `Effect/62`：617×590 org (-100,-94)；`Effect/63`：624×591 org (-97,-93)；`Effect/64`：612×581 org (-109,-103) —— 收束帧尺寸递减。
- `EffectSS/0..51`：665×624（多数 org (-70,-60)）；`EffectSS/52` 为 1×1 `_inlink → Effect/52`；`EffectSS/53..61` 实体 665×624；`EffectSS/62/63/64` 为 1×1 `_inlink → Effect/62/63/64`。
- 结论：**普通/SS 两套抽奖动画均已完整存在于 WZ；每套 65 帧**（与 `README.md:48`、`notes/ida-192.md:122` 的“65 帧”一致）。

### 2.4 Grade/Type 图集（**就是 A/A+/AA/S/SS 评级图 + 稀有度框**）

- `Grade/0..4`：尺寸如上表；PNG 导出（`tools/_audit_hidden_out/Grade_tree_children_{0..4}_png.png`）逐帧肉眼确认：
  - `0` = **A级**（灰蓝字，23×13）
  - `1` = **A+级**（土黄字，32×13）
  - `2` = **AA级**（金黄字，33×13）
  - `3` = **S级**（橙红发光，32×22）
  - `4` = **SS级**（蓝色发光，42×22）
  - 即评级文字（A/A+/AA/S/SS）**烧进 PNG 位图**，不是 String 文案（详见 §5）。
- `Type/0..4`：20×20 / 20×20 / 26×26 / 38×38 / 41×41，PNG 为**渐变三角/皇冠样式徽记**（灰 → 黄 → 金 → 金冠），与 Grade 帧一一对应，是稀有度边框/类型徽记图集，同样无 origin 子节点。
- `specialRewardCover0`：159×123，`evidence/imgs/special0.png` 实测为**暖金色发光边框**（内透明白），即“金边”覆盖层；`specialRewardCover1`：109×119（`special1.png`）。

---

## 3. 任务3：`CN_50100/Notice` 是否就是“右侧玩家抽奖历史记录”？

**结论：结构上是可滚动列表面板，但 WZ 内没有任何“玩家获奖历史”的数据/文案节点；它只是一个空的可滚动公告/通知容器（`410×641` 底板 + `$scroll` + `$slot_contents` 矩形），内容是运行时注入的。** 参考截图中的聊天框 `[XX] 玩家在魔女森林获得了 [A+/SS级] 道具` 属于 ChatLog 消息，不是这个 Notice 面板（详见 §4）。

Notice 子树完整 100 节点（`uicn_full_tree.json` dump）：

| 节点路径 | 类型 | 尺寸 | origin | 说明 |
| --- | --- | --- | --- | --- |
| `Notice/backgrnd` | CANVAS | 410×641 | (0,0) z=-4 | 右侧面板底板 |
| `Notice/button:Close` 4 state | CANVAS×4 | 16×15 | (-386,-14) | 关闭按钮；`class='CloseWindowButton'` |
| `Notice/$scroll/enabled/prev0..2`, `next0..2` | CANVAS×6 | 1×1 | (0,0) | `_outlink → UI/StatusBar3.img/chat/common/scroll/enabled/{prev0..2,next0..2}` |
| `Notice/$scroll/enabled/base_t/base_c/base_b` | CANVAS×3 | 11×3 / 11×1 / 11×3 | (0,0) | 滚动条实体（ARGB8888） |
| `Notice/$scroll/enabled/thumb0..2` | CANVAS×3 | 1×1 | (0,0) | `_outlink → .../enabled/thumb0` |
| `Notice/$scroll/disabled/prev`, `next` | CANVAS×2 | 1×1 | (0,0) | `_outlink → .../disabled/{prev,next}` |
| `Notice/$scroll/disabled/base_t/base_c/base_b` | CANVAS×3 | 11×3 / 11×1 / 11×3 | (0,0) | 禁用态滚动条实体 |
| `Notice/$slot_contents/lt` | VECTOR | — | (16,34) | 内容区左上（相对面板） |
| `Notice/$slot_contents/rb` | VECTOR | — | (399,622) | 内容区右下（相对面板） |

- `$slot_contents lt=(16,34) rb=(399,622)` 定义出 **383×588 的可视内容矩形**，配合 `$scroll` 明确是“滚动列表”契约（`canvas_manifest.txt:294-315`；`wz-deps.md:91`）。
- WZ 内 **不存在** `list` / `board` / `record` / `history` 子节点，也没有预置条目文本；所有显示内容需运行时注入（服务端下发或本地构造）。
- 本端当前实现：`UIWitchForest.cpp:71-73` 只取了 `notice_bg`，`UIWitchForest.cpp:229-237` 在 Notice 层画的是一段**硬编码说明文字**（“魔女森林：消耗点券探险…”），**没有滚动列表、没有 `$scroll`、没有 `$slot_contents` 矩形使用、没有玩家历史记录**。这是本端漏掉的第 ① 类线索的落点。

---

## 4. 任务4：参考截图“右侧聊天框滚动历史”——服务端是否有对应下发？

### 4.1 192 String_000.wz 文案证据（orange-wz `search_node(searchIn=value)`）

- “魔女森林”精确命中 **3 条**（均为道具描述，**不是**广播模板）：
  - `Cash.img/5220034/desc`：「在布满珍贵宝物的神秘魔女森林中帮助探险的向导妖精…」
  - `Consume.img/2630806/name`：「魔女森林地图」；`Consume.img/2630806/desc`：「布满珍贵宝物的神秘魔女森林的地图…」
  - 与既有 `notes/wz-deps.md:174-193` 一致。
- “A级”命中 203 条、“SS级”命中 131 条，均为**道具/潜在能力描述**（如 `Cash.img/5062002/desc`、`Consume.img/2003578/desc`），无一条是“[XX] 玩家…获得了 [A+/SS级] 道具”这类广播模板。
- 启发式复核（`同时含 获得/玩家/#h0#/级/道具`，`tools/_audit_hidden_bc2.py`）：仅 7 条，全是宝箱 `desc`（`Consume.img/2630646..2630649`）、勋章 `desc`、卷轴 `desc`，**无玩家名占位符 + 获奖广播模板**。
- 结论：**192 String_000.wz 里没有抽奖广播文案**。这类聊天框文字若有，来自服务端 `serverNotice` 字符串（客户端只负责显示），而非 WZ 静态文案。

### 4.2 s9 服务端（`E:/project/BeiDou-Server_s9`）证据

- 魔女森林主逻辑：`gms-server/src/main/java/org/gms/net/server/handlers/WitchForestHandler.java`（108 行）：
  - `:39-83` DRAW 分支只做：扣券 → 逐抽 → 加道具 → `c.sendPacket(PacketCreator.witchForestResult(...))` → `log.info`（仅服务端日志，非游戏内广播）。
  - `:89-94` `sendState()` 只 `c.sendPacket(witchForestState(...))`。
  - **全文件无 `broadcast` / `serverNotice` / `getChatText` / 获奖通知调用**（`ops_grep` 结果：仅 `:2` 注释含“魔女森林”）。
- 发包定义：`gms-server/src/main/java/org/gms/util/PacketCreator.java:399-427`：
  - `witchForestState`：`byte respType=0, long nx, int draws, int seconds, byte miracle`。
  - `witchForestResult`：`byte respType=1, byte drawType, byte count, count×{int itemId,int qty,byte grade}, long nxAfter, byte special`。
  - **包里没有玩家名字段、没有历史记录数组字段、没有广播文本字段**。
- 全库 grep：`broadcastMessage` / `serverNotice` / `serverMessage` 在 s9 中大量存在（GM 命令、CoconutHandler、ItemRewardHandler 等），但**没有任何一处与 WitchForest / 魔女森林 / grade 获奖关联**（`ops_grep` 全 `src/main/java` 304 命中逐项复核，WitchForestHandler 0 命中）。
- **结论：本端 s9 服务端没有“抽奖广播/获奖历史下发”逻辑，客户端也没有对应 UI 通道。参考截图中的滚动历史消息，在本端无服务端下发来源**——这是第 ① 类线索的根本缺口（既无 WZ 静态文案，也无服务端包字段，需要在服务端新增 `serverNotice`/广播 + 客户端 ChatLog 或 Notice 列表消费）。

> 说明：参考截图是**参考端/正确客户端**画面，本报告不把它当本端验收证据；只用它描述“应有形态”，本端现状一律以 WZ/源码取证为准。

---

## 5. 任务5：A级/A+/AA/S/SS 文字是烧进图还是 String 文案？

**明确结论：烧进 WZ canvas 位图。**

- 直接证据：`Grade/0..4` 的 PNG 像素导出（§2.4，`tools/_audit_hidden_out/Grade_tree_children_0..4_png.png`），逐帧可见中文“级”字与 A/A+/AA/S/SS。
- 反证：`uicn_full_tree.json` CN_50100 全部 32 条非 hash STRING 均为 `_inlink`/`_outlink` 或 `class`，无一条为 `"A级"`/`"SS级"`（§1）。
- `String_000.wz` 的 “A级/SS级” 命中全部是道具描述文本（§4.1），与 UI 评级图标无关。
- 本端实现：`UIWitchForest.cpp:54` 加载 `grade_icon[i] = Texture(root["Grade"][i])`，`UIWitchForest.cpp:208-211` 按 `result_grades[i]` 把Grade/Type图叠加到奖励槽——**资源已用上**，但叠加坐标是硬编码 `(110,20)/(20,50)`（相对 slot），与 WZ 中 Grade/Type 无 origin 的原生定位语义是否一致需 Layout QA 复核（本报告不做改动）。

---

## 6. 任务6：backgrnd 是否烧了“剩余时间”标签位置？倒计时应放哪里？

### 6.1 背景图像素取证

`evidence/imgs/CN_50100__backgrnd.png`（803×713，从 192 `UI_006.wz` 导出）**确实烧了“剩余时间”四个字**，位于标题栏右侧（见 `docs/features/ui006-cn-port-2026-11/evidence/imgs/CN_50100__backgrnd.png` 及本报告 §6.2 裁图）。

像素测量（脚本：亮度阈值 `r>170,g>150,b>110,|r-g|<70`，限定标题栏右区 x 580..740 / y 108..124，排除边框线）：

- 文字（4 字）像素包围盒：**x = 633..706（w=74，中心 x≈669.5），y = 108..124（h=17，中心 y≈116）**。
- 4 个字符列分组：`633-644`、`648-660`、`663-675`、`679-689` —— 对应「剩/余/时/间」四字，字宽约 11–13 px、字距约 3–4 px。

### 6.2 与本端当前位置对比

- 本端当前：`UIWitchForest.cpp:224` → `draw_timer(org + Point<int16_t>(648, 148), fade)`（相对窗口 `(648,148)`）。
- WZ 背景烧图标签中心：约 `(669.5, 116)`；文字顶 y≈108、底 y≈124。
- **`Timer` 图集本身**（`canvas_manifest.txt:72-82`）：11 帧，数字 8~18 px 宽、**高 20 px**，origin 全为 (0,0)（无独立锚点），所以本端代码注释 `UIWitchForest.cpp:222` 说“WZ 无独立 anchor 节点，位置按背景烧图推定”是准确的。
- 差异：本端 `y=148` 比烧图文字中心 `y≈116` **低约 32 px**，肉眼会看到倒计时落在标题栏下缘/内容区，而“剩余时间：”标签留在标题栏上——与参考截图“时间显示在标题栏右侧”不符。**正确的绘制起点应让 20px 高的计时数字垂直居中于 y≈116 的标签行，即 y≈106~110 一带；x 从标签末尾（≈690）之后起画，或对 `(669.5,116)` 做整体对齐**（具体以 Layout Contract 复核为准，本报告只给像素证据不落改动）。

> 背景图属于本端资源的解包导出（evidence 目录），非参考端截图；像素坐标可直接作为本端 UI 布局证据。

---

## 7. 四类线索汇总表（本端漏项对照）

| # | 线索 | WZ/资源层证据（本端 192 客户端） | 本端实现现状 | 缺口判定 |
| --- | --- | --- | --- | --- |
| ① | 右侧玩家抽奖历史滚动列表 | `Notice/backgrnd 410×641` + `$scroll` 11 图 + `$slot_contents lt=(16,34) rb=(399,622)`（§3） | `UIWitchForest.cpp:71-73,229-237` 只画 `notice_bg` + 硬编码说明文字；无列表/滚动/历史 | **WZ 容器在，数据通道缺**：s9 无广播包字段（§4），String 无文案模板 |
| ② | A级/A+/AA/S/SS 评级文字 + 稀有度金边 | `Grade/0..4`（A/A+/AA/S/SS 烧图）、`Type/0..4` 徽记、`specialRewardCover0`（金框 159×123）（§2.4、§5） | `UIWitchForest.cpp:54,65,208-217` 已加载并叠加 | **资源齐**；坐标硬编码需 Layout QA，非“漏资源” |
| ③ | 奖励格子物品图标 | `Result/rewardSlot/0..4` 97×98 空槽底 + `layer:rewardBg0..10` + `ItemData::get_icon`（§2.2） | `UIWitchForest.cpp:82,203-211,263-270` 已叠加物品图标 | **资源与逻辑齐**；仅结果层 slotXY 7 槽与主界面 5 槽为硬编码 |
| ④ | 抽奖动画 + 倒计时位置 | `Result/Effect` 65 帧 + `EffectSS` 65 帧（§2.3）；`backgrnd` 烧“剩余时间”标签 x≈633..706/y≈108..124（§6） | `UIWitchForest.cpp:86-92,272-275` 已接 65 帧；`UIWitchForest.cpp:224` timer 放 (648,148) | **动画齐**；倒计时 y 偏低约 32px，需按烧图标签校正 |

---

## 8. 证据文件索引（可复核）

- 本报告：`docs/features/ui006-cn-port-2026-11/notes/wz-hidden-features.md`
- 静态树：`evidence/uicn_full_tree.json`（`UIWindowCN.img/CN_50100/*`）
- canvas 清单：`evidence/canvas_manifest.txt:51-315`（CN_50100 全段）
- 背景图：`evidence/imgs/CN_50100__backgrnd.png`（剩余时间标签像素）
- 金边图：`evidence/imgs/special0.png`（159×123 暖金框）
- 临时导出（只读产物）：`tools/_audit_hidden_out/`：`tree_Grade.json` / `tree_Type.json` / `tree_Notice.json` / `tree_rewardSlot.json` / `tree_backgrnd.json`、`Grade_tree_children_0..4_png.png`、`Type_tree_children_0..4_png.png`、`rewardSlot_tree_children_0..4_png.png`、`atlas_stack.png`、`title_crop.png`、`broadcast_strings.json`
- 服务端：`E:/project/BeiDou-Server_s9/gms-server/src/main/java/org/gms/net/server/handlers/WitchForestHandler.java:39-94`、`.../org/gms/util/PacketCreator.java:399-427`
- 本端 UI：`IO/UITypes/UIWitchForest.cpp:54,71-73,82-92,208-224,229-237,258-275`、`IO/UITypes/UIWitchForest.h:56,62-63,78-81`

## 9. 限制与边界说明

- 本报告为**只读调研**；除本报告外仅新建了 `tools/_audit_hidden*.py` 只读脚本与其导出目录，未改任何业务代码/WZ/服务端文件。
- 未启用 REA/IDA 二进制逆向（本任务限定 WZ 资源/服务端下发层）；“原生如何触发广播”无二进制证据，故**不臆测协议 opcode 或客户端 handler**。
- 参考截图仅作形态描述，未当本端验收证据；本端所有判定来自 192 WZ / s9 源码 / 本端 UI 代码。
- 倒计时校正值、Notice 列表内容来源属于“下一步计划”范畴，本报告只给证据与缺口，不在此落地实现。

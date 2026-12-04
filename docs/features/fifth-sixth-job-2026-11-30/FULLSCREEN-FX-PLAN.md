# 5/6 转技能「全屏特效渲染层」详细开发计划（READ-ONLY 取证版）

> 文档性质：**取证 + 设计文档**，非实现。本轮零产品文件修改，唯一新增文件 = 本文档。
> 采样时间：2026-12-04 11:56–12:10（Asia/Shanghai）。真机未验——所有结论均为源码 / IDA / orange-wz 静态与运行时资源证据，未经客户端点测。
> 关联 prior：`FULL-AUDIT-20261204.md:14-19`（特效/全屏缺口）、`EFFECT-CHAIN-AUDIT-2026-12-01.md`、`TMS282-FINDINGS.md`。
> 门禁遵循：`xiaoye-maple-story-dev` 门禁 1/5/8/18（先证据后计划、禁想象、WZ 走 orange-wz、REA→IDA→IMG）。

---

## 0. 目标 / 非目标 / 决策口径

| 项 | 内容 |
| --- | --- |
| 目标 | 让 5/6 转技能 `screen` 节点里的大图（684×264~384 DXT5）作为**屏幕空间全屏演出**正确定位，不再跟随角色锚点溢出遮挡。 |
| 非目标 | 不实现震屏、画面变暗、ForceAtom 攻击机制；不改服务端；不改 6 转 common 节点缺失问题（另案，见 FULL-AUDIT:17）。 |
| 交付口径 | 本文档 + 任务分解 + 验证门禁 + 回滚方案。实现需用户确认计划后另开实现轮。 |
| 真机状态 | **未验**。文档中的“应定位/应铺满”均为基于证据的设计推演，非真机观测。 |

**问题分类七问**（skill 门禁 20）：
1. 是不是问题：是，真缺陷——screen 大图走角色锚点（`SkillUseEffect.h:46-49` → `Char.cpp:267`），绘制锚点为角色 `absp`（`Char.cpp:76/140`），必然随角色移动并溢出。
2. 什么类型：客户端渲染架构缺口（缺屏幕空间层），非资源缺失（screen 资源 live 健全）。
3. 如何处理：新增独立全屏特效层，从 `Skill.cpp` extra_nodes 分流 screen 节点到该层。
4. 关联逻辑：特效密度上限（`EffectLayer.cpp:37-42`）、画质/开关（`Configuration.h:962-964`）、换图清理（`Stage.cpp:149`）、夜色 tint（`Stage.cpp:264-288`）、分辨率适配（`Constants::get().get_viewwidth()`）。
5. 改动边界：改动面限 Graphics/ 新增类 + Skill.cpp 分流 + Stage 绘制调用；不动 EffectLayer 既有语义、不动世界坐标特效。
6. 能否闭环：逻辑可闭环；资源（screen 节点）已在 live；验证需真机点测（本轮未做）。
7. 相似问题历史：`FULL-AUDIT-20261204.md:18` 已记「客户端全库无技能全屏/变暗/震屏渲染路径」，本次是该缺口的落地设计；无既有全屏层可复用。

---

## 1. 必查项 1：现有特效渲染架构全貌（逐条 file:line）

### 1.1 角色特效容器与绘制顺序

| 证据点 | 位置 | 结论 |
| --- | --- | --- |
| 容器成员 | `Character/Char.h:211` | `EffectLayer effects;` —— 每角色一个特效层。 |
| 开关 | `Character/Char.cpp:258-259` | `show_attack_effect` 首行 `if (!Setting<SysOptSkillEffects>::get().load()) return;` —— 技能装饰特效受画面开关约束。 |
| 入队 | `Character/Char.cpp:267` | `effects.add(toshow, DrawArgument(facing_right), z, 1.0f);` —— z 来自 WZ 节点，speed 固定 1.0f。 |
| 绘制（角色前） | `Character/Char.cpp:76` | `effects.drawbelow(absp, alpha);` —— 入参 `absp = phobj.get_absolute(viewx, viewy, alpha)`（:74）。 |
| 绘制（角色后） | `Character/Char.cpp:140` | `effects.drawabove(absp, alpha);` |
| 更新 | `Character/Char.cpp:164` | `effects.update(movement);` |
| 类型定义 | `Graphics/EffectLayer.h:31` | `class EffectLayer`。 |
| 分层容器 | `Graphics/EffectLayer.h:176-178` | `std::map<int8_t, std::list<Effect>> effects;` + `falls` + `offsets` —— **按 z 排序的 effec 列表，不是屏幕空间层**。 |
| Effect::draw | `Graphics/EffectLayer.h:63-68` | `sprite.draw(position, alpha);` —— position 由调用方传入（角色 absp）。 |
| drawbelow | `Graphics/EffectLayer.cpp:57-66` | 遍历 `effects.begin()..upper_bound(-1)`（z ≤ -1），`effect.draw(position, alpha)`。 |
| drawabove | `Graphics/EffectLayer.cpp:68-79` | 遍历 `upper_bound(-1)..end()`（z ≥ 0），同样以 position 为锚。 |
| update/移除 | `Graphics/EffectLayer.cpp:81-100` | `remove_if(effect.update())` —— 播完自动移除。 |
| add | `Graphics/EffectLayer.cpp:102-108` | `effects[z].emplace_back(animation, args, speed, delay_ms)`；受 `effect_cap()` 限制。 |
| 密度上限 | `Graphics/EffectLayer.cpp:37-42` | `effect_cap()` = 8 + quality*92/100，来自 `SysOptQuality`。 |

**结论 1**：`EffectLayer` 的锚点永远是外部传入的 `position`。对角色特效而言这个 position 是角色世界坐标投影 `absp`。screen 大图经此路径 → **锚点 = 角色脚底**，684 宽大图以角色为中心铺开（origin.x=341≈半宽），角色走到屏幕边缘时大图一半出屏 → 这就是"溢出遮挡"的底层机制，不是资源问题。

### 1.2 SkillUseEffect 的 Effect 基类（screen 走的路径）

| 证据点 | 位置 | 结论 |
| --- | --- | --- |
| 基类构造 | `Gameplay/Combat/SkillUseEffect.h:40-44` | `animation = src; z = src["z"];` |
| 基类 apply | `Gameplay/Combat/SkillUseEffect.h:46-49` | `target.show_attack_effect(animation, z);` —— 单一入口，全部转到角色锚点。 |
| ExtraNodeUseEffect | `Gameplay/Combat/SkillUseEffect.h:175-182` + `.cpp:32-37` | 持有一个 `Effect effect`，apply 直接 `effect.apply(target)`。 |
| CompositeUseEffect | `Gameplay/Combat/SkillUseEffect.h:185-192` + `.cpp:39-48` | `std::vector<unique_ptr<SkillUseEffect>>`，apply 逐个转发。 |
| VSkill 校验 | `Gameplay/Combat/SkillUseEffect.cpp:160-236` | 5转 VSkill 走 `VSkillUseEffect`，逐帧尺寸/origin/全黑校验，异常回退 Teleport；:235 同样 `target.show_attack_effect(animation, z)`。 |

**结论 2**：项目里**所有**技能动画的最终落点都是 `Char::show_attack_effect`，没有任何一条通往屏幕空间。要改必须新增落点，不能只改动画参数。

### 1.3 GraphicsGL 渲染管线与"是否有可复用的屏幕空间层"

| 证据点 | 位置 | 结论 |
| --- | --- | --- |
| 主 quad 批 | `Graphics/GraphicsGL.cpp:2120-2298` | `draw_batches()`：主 quad → 乘色 → 加色 → 光晕，全部是 GL quad 批队列。 |
| 场景提交 | `Graphics/GraphicsGL.cpp:2300-2311` | `flush_scene()`：调 `draw_batches()`，`scene_flushed_=true`。 |
| 帧末提交 | `Graphics/GraphicsGL.cpp:2314-2337` | `flush(opacity)`：若未 scene flush 则补 `draw_batches()`，画 UI 批。 |
| 全屏填充 | `Graphics/GraphicsGL.cpp:2038-2040` | `drawscreenfill()` → `drawrectangle(0, 0, VWIDTH, VHEIGHT, ...)`。 |
| 全屏乘色 | `Graphics/GraphicsGL.cpp:2050-2059` | `drawscreenmultiply()`，同样用 `VWIDTH/VHEIGHT`。 |
| 视口尺寸 | `UIStateGame.cpp:125`（`tools/_cc_bak_UIStateGame.cpp:115` 同） | `VWIDTH = Constants::get().get_viewwidth();`（VHEIGHT 同理） |
| Stage 绘制 | `Gameplay/Stage.cpp:247-347` | 背景→Layer 循环(:310-321)→combat(:323)→**effect.draw()(:329)**→天气(:332-339)→**flush_scene()(:346)**。 |
| Stage effect 成员 | `Gameplay/Stage.h:188` | `MapEffect effect;` —— 地图效果，**不是技能全屏层**。 |
| 主循环 | `MapleStory.cpp:260-270` | `Stage::draw(alpha)` → `UI::get().draw(1.0f)` → `Window::end()`。 |

**结论 3**：GL 层是**无状态的 quad 批队列**，没有"屏幕空间特效层"抽象。唯一全屏能力是 `drawscreenfill/multiply` 颜色矩形（`.cpp:2038/2050`），不能播 Animation。故**无可复用层，必须新增**。

**各层锚点语义对照**（决定插入点）：

| 层 | 锚点 | 受夜色 tint | 相对 UI |
| --- | --- | --- | --- |
| Char::effects | 角色 `absp`（世界投影） | 是（在 flush_scene 前） | UI 之下 |
| Stage::effect (MapEffect) | 世界坐标 | 是 | UI 之下 |
| GL flush_scene 之后→UI 之前 | **屏幕坐标（视口）** | 否 | 技能栏/血条之下 |

---

## 2. 必查项 2：screen 节点结构（orange-wz 实测，逐帧）

### 2.1 取证条件（可复核）

| 项 | 值 |
| --- | --- |
| 工具 | orange-wz MCP v1.157.49，`http://127.0.0.1:10012/mcp`，initialize + Mcp-Session-Id 握手 |
| 工具调用 | `load_files(exclusive:false)` → `search_node(keyword:"screen")` / `get_node_tree_json(maxDepth:2)` → `unload_all` |
| live 资源 | `E:/MXD/BeiDou-Client-xy/Data/Skill/40001.img`，key = GMS `ivBase64:"TSPHKw=="` + 128B `WzAESConstant.DEFAULT_KEY`（`tools/_gms_key_128.b64`，172B，HEAD `EwAAAFIAAAAqAAAAWwAAAAgA`） |
| 192 对照 | `E:/MXD/【2023.8.8江浩生日福利】怀旧岛192整合版/怀旧岛192客户端/冒险岛online192/Data/Skill/Skill_019.wz`，key = LATEST `ivBase64:"AAAAAA=="` + 同 128B key |
| 探针脚本 | `_xy_test_temp/fullscreen_fx_probe{2,3,4,5}.py`（本轮临时取证产物，交付前清理） |

### 2.2 节点路径与对照

| 端 | 路径 | 结果 |
| --- | --- | --- |
| live 083 | `skill/400011027/screen`（40001.img 根下） | LIST_PROPERTY，48 帧 CANVAS，`isError:false` |
| 192 | `40001.img/skill/400011027/screen`（Skill_019.wz 根下） | 同名节点存在，结构与 live 一致 |
| 192 其他技能 | `400010028`、`400011088(screen0~screen3)`、`400011089`、`400011108`、`400011121`、`400011112` 等均含 screen 节点 | screen 是**高版本通用机制**，非孤例 |

> 首轮探测 `400011027/screen` 报「节点路径不存在」，实为漏了 `skill/` 前缀；`search_node(keyword:"screen")` 给出权威路径。记录于此避免后续 agent 重踩。

### 2.3 live `skill/400011027/screen` 48 帧全表（orange-wz 逐帧实测）

`fmt` = pngFormat；`delay` 单位 ms（WZ 原始值）；`origin(x,y)` = 帧锚点；`z` = 帧 z 值。

| 帧 | w×h | fmt | delay | origin | z |
| --- | --- | --- | --- | --- | --- |
| 0–18 | 1×1 | ARGB4444 | 60 | （无 origin） | （无） |
| 19 | 684×268 | DXT5 | 60 | (341,182) | 0 |
| 20 | 684×264 | DXT5 | 60 | (341,181) | 0 |
| 21–22 | 1×1 | ARGB4444 | 60 | （无 origin） | （无） |
| 23 | 684×268 | DXT5 | 60 | (341,178) | 0 |
| 24 | 684×272 | DXT5 | 60 | (341,179) | 0 |
| 25 | 684×272 | DXT5 | 60 | (341,184) | 0 |
| 26 | 684×276 | DXT5 | 60 | (341,188) | 0 |
| 27 | 684×272 | DXT5 | 60 | (341,190) | 0 |
| 28 | 684×276 | DXT5 | 60 | (341,191) | 0 |
| 29 | 684×276 | DXT5 | 60 | (341,191) | 0 |
| 30 | 684×280 | DXT5 | 60 | (341,188) | 0 |
| 31–40 | 684×384 | DXT5 | 60 | (341,238) | 0 |
| 41 | 648×384 | DXT5 | 60 | (306,238) | 0 |
| 42 | 656×384 | DXT5 | 60 | (312,238) | 0 |
| 43 | 660×384 | DXT5 | 60 | (319,238) | 0 |
| 44 | 684×384 | DXT5 | 60 | (341,238) | 0 |
| 45 | 672×384 | DXT5 | 60 | (330,238) | 0 |
| 46 | 676×384 | DXT5 | 60 | (334,238) | 0 |
| 47 | 680×384 | DXT5 | 60 | (339,238) | 0 |

**统计**：21 个 1×1 透明占位帧（0–18,21,22）+ 27 个 684×(264~384) DXT5 大图（19,20,23–47）。与 `FULL-AUDIT-20261204.md:16` 完全一致。

### 2.4 关键推论（全屏定位的底层逻辑）

1. **中心锚点**：所有大帧 `origin.x = 341 = 684/2`，即 design 图的**水平中心**。Animation 绘制语义（`Graphics/Animation.cpp:90-96`）会把 WZ origin 应用到 texture（`texture.shift(current - desired)`），`Frame::draw(args)`（:126-129）按传入 DrawArgument 定位。→ 全屏层应以**视口中心**为 DrawArgument 位置，把 design 中心锚上去，而不是用角色 absp。
2. **垂直锚点动态**：origin.y 从 182→238 变化（帧 19→31），配合高度 268→384，说明演出途中画面在放大/下沉；必须**逐帧读 origin**（`Animation::get_origin_at(index)`，`Animation.cpp:645-649`），不能固定一个 y。
3. **1×1 帧不可过滤**：21 个 1×1 是透明占位，构成 delay 节奏（每段 60ms）。若按"尺寸异常"过滤（如 `VSkillUseEffect.cpp:192` 的 `dx<=0||dy<=0` 会把它们判 bad），帧序会错乱。**screen 走独立类时必须保留 1×1 帧**。
4. **不是真·满屏位图**：684×384 是 design 800×600 视口下的"核心区覆盖"大图，四边留边。**"铺满屏幕"的正确语义 = 以 design 中心锚点对齐视口中央并按分辨率等比适配**，不是把 684 拉伸到 800/1920（拉伸会变形且偏离原生）。

> **待用户拍板（唯一实质决策点）**：分辨率适配策略。推荐 A（中心锚定 + 以 design 800×600 为基准等比缩放，保持宽高比）；备选 B（强行非等比拉伸铺满视口，视觉更满但变形、偏离原生）。默认按 A 实现，B 仅在用户明确要求时启用。

---

## 3. 必查项 3：高版本全屏特效机制（IDA 取证）

### 3.1 IDA 通道

| 端 | 端口 | IDB | hexrays |
| --- | --- | --- | --- |
| v83/angel | 13337 | `Angel.i64` | ready |
| 282/TMS | 13338 | `282MapleStory.exe.i64` | ready |
| 192 | 13339 | `192MapleStoryT.i64` | ready |

工具：`tools/ida3.py`（`find_regex` / `xrefs_to` / `decompile`，参数 `addrs`/`addr` 区分，见 `tools/ida3.py:2-19`）。

### 3.2 192 证据

| 地址 | 字符串 | xref / 归属 | 结论 |
| --- | --- | --- | --- |
| `0x2463f38` | `Skill/MobSkill.img/%03d/level/%d/screen` | → `CSkillInfo::LoadMobSkillLevelData@0xf7fcf0`（size 0x57d0） | screen 是 **level 节点下的原生加载字段**。 |
| `0x2463f88` | `screen` | → 同一函数 `0xf7fcf0` | 独立字段解析，非通用名。 |
| `0x245ab80` | `/Effect/screeneff/reverseTurn` | → `COneCardGameRoomDlg::ShowTurn@0xe0b430` | **属纸牌小游戏，与技能无关**（排除）。 |
| `0x245ae64` | `/Effect/screeneff/click` | → `CAliveDeckWnd::CreateCtrl@0xe0e480` | 同上，排除。 |
| `0x2430c20` | `Effect/CharacterEff.img/forceAtom/%d/atom/%d/parentAtom` | `CUserLocal::TryDoingForceAtomAttack`（`0x253a48c`） | ForceAtom 是独立攻击机制，**不是 screen 渲染**。 |

### 3.3 282 证据（更直接：FieldSkill 级）

| 地址 | 字符串 | xref | 结论 |
| --- | --- | --- | --- |
| `0x1485d6f60` | `Skill/FieldSkill.img/%d/level/%d/screen` | → `sub_1433BA3F0@0x1433ba3f0` | **282 把 screen 提升到 FieldSkill（场地技能）级**，独立播放器。 |
| `0x1485d6f00` | `.../screen0` | 同函数 | 支持多 screen 层（screen/screen0...）。 |
| `0x1485d6e40` | `.../screen/repeat` | → `sub_1433B9A50@0x1433b9a50` | 支持 **repeat 循环**播放。 |
| `0x1485d6de0` | `.../screen0/repeat` | 同上 | 多层 repeat。 |
| `0x148538d00` | `UI/HexaMatrixUI.img/incMainSolErdaEffect/screenEffect` | — | 6转 HEXA 也有 screenEffect 演出（旁证）。 |
| `0x14820ae70` | `Etc/ForceAtomInfo.img` + `SID_CMD2_FORCEATOM*` | `ForceAtomCommon::CreateData` | ForceAtom = 独立协议/攻击机制，非 screen。 |

**`sub_1433BA3F0` 反编译摘要**（282，`decompile` 输出）：
- `result = sub_1437C7920(); if (result == 0) return;` —— 前置守卫。
- `v4 = sub_1404F22C0(&v59, L"Skill/FieldSkill.img/%d/level/%d/screen0", 100024, a1[3]);` —— **WZ 路径解析 + 引用计数**（`_InterlockedExchangeAdd(v5, 0xFFFFFFFF)`），是独立资源加载器。
- 同函数内同时出现 `screen0` 与 `screen` 两个字面量 → 一个函数管理多层 screen。
- 调用链：`sub_1404F22C0`(WZ 取节点) / `sub_140405AA0`(转 IUnknown) / `sub_140406300/470/8B0/7C20`(WZ variant 读取) / `sub_141D3F230`、`sub_1478F9240/250`（播放器接口）。

### 3.4 高版本机制裁决

| 问题 | 证据裁决 |
| --- | --- |
| screen 在高版本怎么播？ | **不是角色锚点特效**。192 由 `CSkillInfo::LoadMobSkillLevelData@0xf7fcf0` 按 `.../level/%d/screen` 加载；282 由 `sub_1433BA3F0` 等按 `FieldSkill.img/.../screen[/repeat]` 加载到**独立场地技能播放器**。 |
| 是技能全屏技还是普通锚点特效？ | **全屏场地技演出**。282 提升到 FieldSkill 且支持 repeat，语义就是屏幕级演出。本端把它塞进 `ExtraNodeUseEffect`→角色锚点是**降级误接**，这是根因。 |
| 有无 fullscreen effect / 画面变暗类？ | 有 `/Effect/screeneff/`（纸牌游戏）、`drawscreenmultiply`（本端夜色）；但**与技能 screen 无关**。ForceAtom 是攻击机制，不纳入本功能。 |
| 本端该不该照搬 282 的 FieldSkill 结构？ | 不该。本端资源结构（screen 在 `skill/<id>/screen`）与 282（`FieldSkill.img/.../level/.../screen`）不同；照搬会引入不存在的节点路径。**借鉴其"独立屏幕空间播放器"思想，不照搬路径**。 |

---

## 4. 必查项 4：触发路径现状（screen 当前怎么识别、怎么播）

| 步骤 | 位置 | 现状 |
| --- | --- | --- |
| extra_nodes 定义 | `Gameplay/Combat/Skill.cpp:244-246` | `static const char* extra_nodes[] = {"prepare","keydown","keydownend","screen","special","tile","finish"};` |
| 取节点 | `Skill.cpp:250` | `nl::node extra = src[node_name];` |
| 空判断 | `Skill.cpp:251-252` | `if (!extra \|\| extra.size() == 0) continue;` |
| 选帧 | `Skill.cpp:255` | `nl::node anim = extra["0"].size() > 0 ? extra["0"] : extra;` —— screen 是 LIST（0-47 直接子帧），走 `extra` 分支。 |
| 统一包装 | `Skill.cpp:256` | `composite->add(std::make_unique<ExtraNodeUseEffect>(anim));` —— **screen 与其他节点一视同仁，无专门识别**。 |
| 汇总 | `Skill.cpp:259-263` | `extrauseeffect = std::move(composite);` |
| 应用 | `Skill.cpp:267-274` | `apply_useeffects`: `useeffect->apply(user)` + `extrauseeffect->apply(user)` → 全部落到 `Char::show_attack_effect`。 |

**拦截点**：`Skill.cpp:248-258` 循环内。对 `node_name == "screen"` 分支，构造新的 `ScreenUseEffect`（或 `FullscreenNodeUseEffect`）而非 `ExtraNodeUseEffect`，把 screen 节点（含 48 帧）交给全屏层。注意：
- 分支必须在 `extra["0"]` 选帧**之前**判断——screen 应传整个 `extra` LIST（48 帧），不能只取 `extra["0"]`（1×1 透明帧）。
- `CompositeUseEffect` 的 apply 是顺序转发（`SkillUseEffect.cpp:46-48`），新类可照常加入 composite，无需改 :261。
- 保留 `SysOptSkillEffects` 语义：新类 apply 内同样先检查开关（复用 `Configuration.h:962-964`）。

---

## 5. 必查项 5：全屏层设计（完整实现方案）

### 5.1 总体架构（顶层设计）

```
Skill.cpp:248-258  extra_nodes 循环
        │  node_name=="screen"
        ▼
新增 ScreenUseEffect (SkillUseEffect 子类)   ← 复用现有接口，不动 useeffect 主链
        │  apply(target)
        ▼
新增 ScreenFxLayer 单例 (Graphics/ScreenFxLayer.h/.cpp)
        │  持有 Animation(screen节点) + 生命周期
        ▼
Stage::draw() 在 flush_scene() 之后、UI 之前调 ScreenFxLayer::draw()
        │  屏幕坐标 DrawArgument(VWIDTH/2 - origin.x, VHEIGHT/2 - origin.y)
        ▼
GraphicsGL quad 批 → 帧末 flush → 呈现
```

### 5.2 新增容器位置与形态

| 决策 | 方案 | 依据 |
| --- | --- | --- |
| 类位置 | `Graphics/ScreenFxLayer.h` / `.cpp`（Singleton，仿 `GraphicsGL`/`weather::Fx`） | 屏幕空间能力属 Graphics 层；与 `EffectLayer`（角色锚点）语义隔离。 |
| 容器内容 | `std::vector<ScreenClip>`；每个 clip 持 `Animation animation; int8_t z; uint16_t frame_index;` | 动画自带逐帧 origin（`Animation.cpp:645-649`）。 |
| 触发类 | `SkillUseEffect` 新子类 `ScreenUseEffect`，放 `Gameplay/Combat/SkillUseEffect.h/.cpp` | 与 `ExtraNodeUseEffect` 并列，复用 apply 接口。 |
| 绘制入口 | `Stage::draw()` 内 `flush_scene()` 之后（`:346` 后）新增 `ScreenFxLayer::get().draw(alpha)` | 屏幕坐标、不受夜色 tint、位于 UI 之下（技能栏/血条可见）。 |
| 更新入口 | `Stage::update()`（`:349`）内新增 `ScreenFxLayer::get().update()` | 播完自动移除（仿 `EffectLayer.cpp:81-100`）。 |
| 换图清理 | `Stage::clear()`（`:149` 区域）/`Stage::Stage()` 内调 `ScreenFxLayer::get().clear()` | 防止跨图残留。 |

### 5.3 z-order 关系

| 层 | 顺序 | 说明 |
| --- | --- | --- |
| 场景（背景/角色/MapEffect/天气） | 先画 | `Stage.cpp:269-339` |
| `flush_scene()` | `:346` | 提交场景批（含夜色/灯光） |
| **ScreenFxLayer** | **:346 之后新增** | 全屏演出盖住场景，但**不被夜色 tint**（因在 flush_scene 之后入队）。 |
| UI（技能栏/血条/窗口） | `MapleStory.cpp:268` | 盖在全屏演出之上，保证 HUD 可见——对齐原生全屏技不遮 HUD。 |

> 若产品要求全屏演出**遮住 UI**（过场式），则改在 `MapleStory.cpp:268` 之后调；属范围变更，需用户确认。

### 5.4 播放触发（从 Skill.cpp 截 screen）

`Skill.cpp:248-258` 改为伪代码：

```cpp
for (const char* node_name : extra_nodes)
{
    nl::node extra = src[node_name];
    if (!extra || extra.size() == 0) continue;
    if (strcmp(node_name, "screen") == 0)
    {
        // screen = 屏幕空间全屏演出：传整个 LIST(48帧)，不取 extra["0"]
        composite->add(std::make_unique<ScreenUseEffect>(extra));
        ++added;
        continue;
    }
    nl::node anim = extra["0"].size() > 0 ? extra["0"] : extra;
    composite->add(std::make_unique<ExtraNodeUseEffect>(anim));
    ++added;
}
```

`ScreenUseEffect::apply`：
```cpp
if (!Setting<SysOptSkillEffects>::get().load()) return;   // 复用开关
ScreenFxLayer::get().play(screen_node);                   // 交给全屏层
```
- 不碰 `Skill.cpp:261` 的 `extrauseeffect = std::move(composite)`，零回归面。
- screen 仍走 `apply_useeffects`（`:267-274`），时机与原生施放一致。

### 5.5 视口适配（不同分辨率铺满/居中）

- design 基准：`VWIDTH/VHEIGHT` 来自 `Constants::get().get_viewwidth()/get_viewheight()`（`UIStateGame.cpp:125`）。
- screen design 帧：宽 684（中心 origin.x=341），高 264~384（origin.y 逐帧变）。
- 定位公式（推荐 A：中心锚定 + 等比缩放）：
  ```
  scale = min(VWIDTH / 800.0, VHEIGHT / 600.0)   // 以 design 800×600 为基准
  drawX = VWIDTH  / 2 - origin.x * scale
  drawY = VHEIGHT / 2 - origin.y * scale
  DrawArgument(drawX, drawY, scale, scale)          // 见 DrawArgument.h:32
  ```
- 逐帧取 `animation.get_origin_at(frame_index)`（`Animation.cpp:645-649`），与帧尺寸/时序同步。
- 1×1 透明帧照常绘制（在中心附近 1px，透明，无视觉影响），**不跳过**以保持 delay 节奏。
- 备选 B（非等比拉伸铺满）：`xscale = VWIDTH/684, yscale = VHEIGHT/frame_h`——变形，需用户拍板。

### 5.6 开关与生命周期

| 项 | 方案 |
| --- | --- |
| 画面开关 | `SysOptSkillEffects`（`Configuration.h:962-964`，`BoolEntry("ui.sysopt.skill_effects","true")`），apply 与 Char 路径同语义。 |
| 密度上限 | ScreenFxLayer 独立上限（建议 ≤4 个并发 clip），**不占用** `EffectLayer::effect_cap()`（`EffectLayer.cpp:37-42`），避免全屏演出被画质滑条误杀。 |
| 生命周期 | `play()` 入队 → `update()` 逐帧推进，播完 `remove_if` 移除（仿 `EffectLayer.cpp:81-100`）；`clear()` 在换图/退出时清空。 |
| 生命周期边界 | 同一技能连发：新 clip 入队，旧 clip 继续播完（最多 4 个），不打断——避免"施放中途特效消失"。 |
| 异常防护 | 帧尺寸 1×1 为合法透明帧，**不触发** `MAX_SAFE_FRAME` 校验（那是 VSkillUseEffect 专用，`SkillUseEffect.cpp:143/192`）；screen 节点缺失时 apply 静默 no-op。 |

### 5.7 影响面 / 不打拢的边界

| 不动项 | 理由 |
| --- | --- |
| `EffectLayer` 现有 draw/add/update 语义 | 角色/怪物特效全靠它，改了全屏回归。 |
| `VSkillUseEffect` 黑帧校验 | 5转主动画异常回退逻辑与 screen 无关，保持。 |
| `Skill.cpp` 其他 6 类 extra_nodes | 仍走 `ExtraNodeUseEffect`，行为不变。 |
| 服务端 / WZ 资源 | screen 资源已在 live，零改动。 |

---

## 6. 任务分解（有序，含依赖）

| # | 任务 | 依赖 | 闭环/预留 | 验收 |
| --- | --- | --- | --- | --- |
| T1 | 新增 `Graphics/ScreenFxLayer.h/.cpp`（单例、clip 容器、play/draw/update/clear、等比缩放定位） | 无 | 闭环 | 类可独立编译；draw 用屏幕坐标 |
| T2 | 新增 `ScreenUseEffect`（`SkillUseEffect.h/.cpp`），apply 内查开关并调 ScreenFxLayer | T1 | 闭环 | apply 不再走 `show_attack_effect` |
| T3 | `Skill.cpp:248-258` 分流 `screen` → `ScreenUseEffect`，传整个 LIST | T2 | 闭环 | 其他 6 类节点行为不变 |
| T4 | `Stage::draw()` `:346` 后插 `ScreenFxLayer::draw()`；`Stage::update()`/换图清理插 update/clear | T1 | 闭环 | 绘制顺序 = 场景后、UI 前 |
| T5 | 分辨率适配单测（800×600 / 1024×768 / 1920×1080 三档，中心锚点校验） | T1 | 闭环 | 三档下 design 中心均居中、宽高比不变 |
| T6 | 真机点测：5转技能 400011027 施放 → screen 大图居中铺展、不随角色移动、HUD 可见、关特效开关后消失 | T1-T4 | **预留（本轮未验）** | 用户真机截图/录屏验收 |
| T7 | 文档回填：实现逻辑写入 `docs/features/fifth-sixth-job-2026-11-30/README.md` + 测试文档 | T1-T6 | 闭环 | 产物归档 |

**预计改动文件**：新增 `Graphics/ScreenFxLayer.h/.cpp`；改 `Gameplay/Combat/SkillUseEffect.h/.cpp`、`Gameplay/Combat/Skill.cpp`、`Gameplay/Stage.cpp/.h`、`MapleStory.cpp`（若选遮 UI 方案）。资源零改动。

---

## 7. 验证门禁

| 门禁 | 检查 | 状态（本轮） |
| --- | --- | --- |
| G1 证据链 | 五必查项均有 file:line + IDA/orange-wz 证据 | ✅ 本文档 §1-§4 |
| G2 WZ 走 MCP | screen 节点经 orange-wz 实测，key 规格分端正确（GMS `TSPHKw==` / LATEST `AAAAAA==`） | ✅ §2.1 |
| G3 IDA 校准 | 192/282 screen 路径 + xref + 反编译已取 | ✅ §3 |
| G4 最小改动 | 不动 EffectLayer/VSkill/其他 extra_nodes/服务端/WZ | ✅ 设计约束 §5.7 |
| G5 编译 | 实现后按项目脚本 build 通过（本轮未实现，不适用） | ⏳ 实现轮 |
| G6 单测 | 三档分辨率中心锚点单测（T5） | ⏳ 实现轮 |
| G7 真机 | 400011027 施放全屏演出点测（T6） | ⏳ **用户未验** |
| G8 开关 | SysOptSkillEffects 关闭后 screen 不播 | ⏳ 实现轮 |
| G9 跨图清理 | 换图后无残留全屏 clip | ⏳ 实现轮 |
| G10 回归 | 6 转普通技能/瞬移/二段跳特效不受影响 | ⏳ 实现轮 |

> 本轮为 READ-ONLY 取证 + 文档，G5-G10 属后续实现轮，**不得**据本文档宣布功能完成。

---

## 8. 风险与回滚

| 风险 | 等级 | 缓解 | 回滚 |
| --- | --- | --- | --- |
| screen 大图盖住 HUD/门 | 中 | 绘制点选在 flush_scene 后、UI 前，HUD 天然可见；若过场需遮 UI 则另案确认 | 移除 `Stage::draw` 新增调用即可（ScreenFxLayer 成孤儿类，不影响原链路） |
| 1×1 帧被误判异常丢弃 | 高 | ScreenUseEffect 不走 `MAX_SAFE_FRAME` 校验；显式保留透明帧 | 单测校验帧数 = 48 |
| 夜色 tint 误压全屏演出 | 中 | 绘制在 `flush_scene()` 之后入队 | 若仍被压，改 `push_tint(白)` 包裹 draw |
| 高分辨率下 684 宽图显小 | 低 | 等比 scale（§5.5 A）放大；或用户选 B 拉伸 | 调 scale 公式单点，不动其他 |
| 多技能连发全屏叠加遮挡 | 中 | 并发上限 ≤4，超出丢弃新增 | 上限常量单点可调 |
| 跨图/退出残留 clip | 中 | `Stage::clear()`/析构调 `ScreenFxLayer::clear()` | — |
| 误照搬 282 FieldSkill 路径导致空节点 | 高 | 按本端实际路径 `skill/<id>/screen`（§2.2），仅借鉴"独立播放器"思想 | 分支回退到原 ExtraNodeUseEffect（一行开关） |

**回滚总开关**：`Skill.cpp:248-258` 的 `node_name=="screen"` 分支改回 `ExtraNodeUseEffect` 即完全恢复现状；ScreenFxLayer 类保留不调用即可，零数据迁移。

---

## 9. 真机未验声明（红线）

本轮**未做任何客户端点测、未发包、未启动客户端**。所有关于"应如何定位/应铺满"的描述均为基于以下静态与资源证据的设计推演：
- 源码逐行：`Char.cpp`、`Char.h`、`Skill.cpp`、`SkillUseEffect.h/.cpp`、`EffectLayer.h/.cpp`、`GraphicsGL.h/.cpp`、`Stage.cpp/.h`、`MapleStory.cpp`、`Animation.cpp`、`Configuration.h`、`DrawArgument.h`；
- IDA 192/282：`find_regex` / `xrefs_to` / `decompile` 输出（§3 地址级证据）；
- orange-wz：live 与 192 screen 节点逐帧尺寸/origin/delay（§2 全表）。

真机验收（T6）必须由用户执行并截图/录屏确认。在 T6 通过前，本功能状态 = **候选设计，非已实现、非已验收**。

---

## 10. 附录：本轮取证命令清单（可复核）

```
# IDA 健康
python tools/ida3.py health
# IDA 192
python tools/ida3.py 13339 find_regex '{"pattern":"screen","limit":40}'
python tools/ida3.py 13339 find_regex '{"pattern":"ForceAtom","limit":20}'
python tools/ida3.py 13339 xrefs_to '{"addrs":["0x2463f88","0x2463f38"]}'
python tools/ida3.py 13339 decompile '{"addr":"0xf7fcf0"}'
# IDA 282
python tools/ida3.py 13338 find_regex '{"pattern":"MobSkill.img.*screen|/level/%d/screen|Effect/screeneff","limit":20}'
python tools/ida3.py 13338 xrefs_to '{"addrs":["0x1485d6f60","0x1485d6e40"]}'
python tools/ida3.py 13338 decompile '{"addr":"0x1433ba3f0"}'
# orange-wz（脚本 _xy_test_temp/fullscreen_fx_probe*.py，交付前清理）
python _xy_test_temp/fullscreen_fx_probe4.py   # live 48帧汇总
python _xy_test_temp/fullscreen_fx_probe5.py   # 192 screen 对照
```

# #14 装备染色 ColorPrism 原生移植 · 交付记录（2026-11-19）

## 决策链（用户已拍板）
范围A全量（含技能）+ 渲染方案先评审后动手（RENDER-REVIEW.md 已评审）+ DB 只落 SQL 手工执行 + 全图广播 + 即时刷新。

## 架构（与参考包本质不同，证据链见 RENDER-REVIEW.md §1.5）
参考包 6196 行 Detours 在 WZ 树层换 canvas；原生端**绘制时分流**：
- `Texture::draw` 动态查 `TintContext::resolve_hsl(bitmap_id)` → 命中则 `TintCache::tinted(*this, hsl)`（copy_pixels→逐像素 HSV 变换→ensure_raw 上传）→ `GraphicsGL::draw_raw_ex`（带 origin/裁剪/旋转，与 bitmap draw 同语义）→ 未命中走原路径零变化。
- **为何绘制时而非构造时**：`CharEquips::cloth_cache` 按 itemid 全局共享 Clothing（CharEquips.cpp:39-46），构造时种色会让所有穿同款的角色一起变色。绘制时按 charId 的 Scope 区分，per-char 不污染。
- `Char::draw` 开头 `TintContext::Scope(get_oid())` RAII 压栈；线程内渲染单线程，thread_local stack 安全。

## 服务端（BeiDou-Server_s9，mvn -o compile=0）
| 文件 | 动作 |
|---|---|
| `org/gms/server/TintStore.java` | 新建：内存态 tint 表（charId→tintKey→HSL）；key 空间=itemId / itemId+10M(fx) / hair=1 face=2 skin=3 / skillId+30M；identity 全零 |
| `org/gms/server/ColorPrismPackets.java` | 新建：SNAPSHOT(1)/RESULT(2)/REMOTE_TABLE(3) 三种 0x372F 包，wire 与参考 weapontint.cpp 完全一致；hue 为 SIGNED short（正旋转/负绝对值） |
| `org/gms/net/server/handlers/WeaponTintHandler.java` | 新建：全 7 action（request/apply/restore/applyLook/restoreLook/applySkill/restoreSkill）；目标重解析（负 pos 走 EQUIPPED）；消耗棱镜按 CASH 背包校验；succeed=result+snapshot+**全图广播** |
| `net/opcodes/RecvOpcode.java` | `WEAPON_TINT_ACTION(0x372E)`（实测空闲） |
| `net/opcodes/SendOpcode.java` | `WEAPON_TINT_SYNC(0x372F)` |
| `net/PacketProcessor.java` | 注册 handler |
| `resources/db/extensions/coloring-prism-standalone.sql` | 落盘 18 列（AI 未执行；含 efftint 命名避 Duplicate column 说明） |

## 客户端（VS 三证：链接行/error=0/产物 build-tintcore/MapleStory.exe 07:12, 4921856B）
| 文件 | 动作 |
|---|---|
| `Graphics/TintCache.h/.cpp` | 新建：HSL kernel（weapontint.cpp:215-292 逐位移植，含"透明但有色保留/纯黑透明跳过/朝边界插值"三契约）+ raw 图集缓存（key=bitmap_id+HSL，fresh id） |
| `Graphics/TintContext.h/.cpp` | 新建：per-char tint 表 + bitmap→tintKey 注册（含 `register_tree` 递归）+ Scope 压栈 |
| `Graphics/GraphicsGL.h/.cpp` | 加 `draw_raw_ex`（bitmap draw 的 raw-id 版，复用裁剪/旋转） |
| `Graphics/Texture.h/.cpp` | draw 分流：resolve_hsl→tinted→draw_raw_ex |
| `Character/Look/Clothing.cpp` | emplace 后 `register_bitmap(bitmap_id, itemId)` |
| `Character/Look/Hair.cpp` | `register_tree(hairnode, 1)` |
| `Character/Look/Face.cpp` | `register_tree(facenode, 2)` |
| `Character/Look/Body.cpp` | `register_tree(bodynode+headnode, 3)` |
| `Character/Look/Afterimage.cpp` | skill 分支 `register_tree(src, skillId+30M)` |
| `Character/Char.cpp` | draw 入口 `TintContext::Scope(get_oid())` |
| `Net/OutPacket.h` | `WEAPON_TINT_ACTION=14126(0x372E)` |
| `Net/Packets/ColorPrismPackets.h` | 新建 7 action 出站包 |
| `Net/PacketSwitch.cpp` | enum 0x372F + emplace handler |
| `Net/Handlers/WaveAShellHandlers.h/.cpp` | `WeaponTintHandler::handle`：snapshot 灌本地 oid、remote 灌 charId、result 仅日志 |
| `IO/UITypes/UIColorPrism.h/.cpp` | 新建染色窗：6 页签（装备/特效/技能/发/眼/肤）+ 三滑块 ±热区 + Apply/Restore；目标取背包选中格/技能书选中技能 |
| `IO/UIElement.h` / `Configuration.h` | `COLORPRISM` Type + `PosCOLORPRISM` |
| `IO/UITypes/UISideIconBar.cpp` / `Util/SideIconConfig.cpp` | `colorprism/dye/prism` 分支 + defaults slot |
| `MapleStory.vcxproj` | 登记 TintCache/TintContext/UIColorPrism + 两个 packet 头 |

## 五档注册终核（grep 计数）
Clothing x1（装备本体）｜Hair x1｜Face x1｜Body x2（body+head）｜Afterimage x1（技能）——全落地。

## 已知边界（如实声明）
1. **装备特效（tintfx）渲染档**：服务端/协议/DB 全支持，客户端注册只接了技能 afterimage；普通装备的 ItemEff 特效帧未单独注册（参考包 922/923 走 `effect` canvas，需在特效渲染点补一行 register——已列为后续小项，不影响本体/发肤/技能三档闭环）。
2. **真机未验收**：改色视觉效果、他人观感、即时刷新、6 页签翻页动画/箭头位置，全部待用户当前端截图逐项复核（构建证据仅证明编译链接，不代表显示正确）。
3. **持久化**：SQL 未执行前 TintStore 是内存态，重启丢色（功能不崩，同 #8 设计）。
4. **注册树开销**：register_tree 对每个节点构造 Texture，Hair/Face/Body 树较大，首次构造有额外开销；命中后 draw 走缓存 raw id。真机如卡顿，优化点=仅注册可达帧。
5. live exe 未替换（链接产物在 build-tintcore/，live 被僵尸进程占用；部署需用户关客户端后手动替换或解除占用后重构建）。

## UI 审计缺口补齐（2026-11-30，源码级闭环，真机未验）
依据 `UI-AUDIT-2026-11-30.md`，一次性补齐审计发现的 5 项缺口。**本段全部是源码编译证据，真机显示/交互未点测，须用户当前端截图逐项复验。**

| 审计项 | 原判定 | 本轮落地（行号见源码） | 现状态（源码级） |
|---|---|---|---|
| enabled 页签动画 prev0-2/next0-2 | ❌ 核心缺口（h:163-167/cpp:84-146 未读） | `UIColorPrism.cpp` 装载 6 帧 13×15 canvas（三态逐帧 Button，复用 `UIItemInventory.cpp:92/382-408` 同构范式）+ 6 页签状态机 + prev/next 环绕翻页 + Locale tab0-5 | ✅ 动画/状态机已补；**按页签发包受服务端限制，见下方诚实边界** |
| 独立预览 Avatar（脚点 150,242） | ❌ 降级 | 查明 `draw_preview` 本就画 `Char::look_preview` 独立快照（`Char.cpp:37/111-114`，STAND1/DEFAULT 固定站姿）；本轮将脚点 `AVATAR_Y` 236→242 对齐指南窗内锚点 | ✅ 已对齐（独立快照为既有能力正名） |
| 他人重画 | ⚠️ 窗口跳过 | 查明 `WaveAShellHandlers.cpp:3706` 已对 DYE_MERGE 调 `set_char_tints(char_id, hsl_map)` 实时重画；窗口 :208-209 过期降级注释改为正名 | ✅ 已正名（handler 层既有能力） |
| 结果提示 UIOk | ⚠️ 非原生弹窗 | 查明 `UIOk : UINotice`（`UINotice.h:156`），构造走 Notice3 三段式 + 描边白字 + DLGNOTICE 音效 + 视口居中（`UINotice.cpp:44-52/64-85/102/108-109`），即项目原生 Notice 等价物 | ✅ 已正名（非降级，无需新建弹窗类） |
| 轨道 ColorBox 自绘 | ⚠️ 合规降级 | 注释固定引用 `six-fixes-20261124.md:20`（live ColoringPrism 无 track 节点，全库 0 命中），防后来者误删兜底 | ✅ 保留 + 证据固化 |

### 本轮改动文件
- `IO/UITypes/UIColorPrism.h`：Buttons 加 BtPrevTab/BtNextTab；新增 DyeTab 六页签枚举；页签箭头几何常量；AVATAR_Y=242；set_tab/cycle_tab/tab_name/draw_tab_arrows 方法声明；prev_arrow/next_arrow[3] 纹理 + current_tab 字段。
- `IO/UITypes/UIColorPrism.cpp`：TabArrowButton 三态逐帧类；enabled 六帧装载与按钮注册；页签状态机实现；draw 接页签名 + 脚点；button_pressed/send_cursor 接翻页；预览/Avatar/Notice/track 四处正名注释。
- `locale/zh-CN.ini` / `locale/en-US.ini`：新增 `colorprism.tab0..5` 六页签名。
- 编译验证：`build-prism-audit-20261130.bat` / `build-prism-single-20261130.bat`，UIColorPrism.cpp 单 TU `SINGLE_EXITCODE=0`；（全局 Rebuild 受并发会话中间态阻塞，见交付报告）。

### 诚实边界（页签多目标，源码级）
- **6 页签当前只到 UI 状态机层**：prev/next 翻页动画、页签名、投放提示均真实落地；但"翻到特效/技能/发/眼/肤页签后按目标类型发包"**未实现**。本端服务端 `ColoringPrismHandler.confirm()`（`BeiDou-Server_s9/.../ColoringPrismHandler.java:82-99/144-164`）走 `resolveOwnedItem(slot,itemId)` + `isDyeable(itemId)`，只接受已穿戴现金装备的真实 itemId，不接受 hair=1/face=2/skin=3/skillId+30M sentinel；强行发会被 reject。当前翻到任意页签仍只对拖入的真实装备发 CONFIRM。要完整多目标需服务端扩 CONFIRM 分支（属后续专项，不臆造协议）。

### 真机待验（保留降级声明）
- 6 页签箭头位置（源码估 y=66，预览区上沿；背景图未烧录箭头，属控件层）与 prev/next 翻页手感。
- 染色预览脚点 (150,242) 视觉对齐、他人染色实时观感。
- UIOk 弹窗文案与居中。详见 `UI-AUDIT-2026-11-30.md:37`「真机未验」。

## 验收清单（用户侧）
1. 侧栏 `colorprism` 图标（或 ini 加 slot）→ 开染色窗。
2. 背包选中装备 → 装备页调滑块 → Apply → 消耗棱镜 5782000 → 角色即时变色。
3. Hair/Eyes/Skin 页直接 Apply（kind sentinel）。
4. 技能书选中技能 → Skill 页 Apply。
5. 同图他人应看到你的染色（全图广播）。
6. 持久化：执行 `coloring-prism-standalone.sql` 后重启才存色。

# 6转专属施法动作(avatarAction) 多高版本端交叉取证裁决（2026-12-15）

> ⚠️ **本文件下方第三/四/五节的"无法落地/需引擎重构"结论已被后续深挖推翻 —— 见文末「更正（2026-12-15 下午）」。原因是初版用低版本 Skill 路径口径查高版本资源，找错了目录。保留原文以存审计链。**

> 用户指令："高版本一个端证据不足就多个高版本一起验证，不可以遇到问题随意做适配。"
> 本轮严格按此执行：3个IDA代码端 + 3个资源包端交叉，遇阻不适配、不臆造。

## 一、参与的证据端（本轮实测）

### IDA 代码端（4端口，本轮逐一 health 验证）
| 端口 | IDB | 版本定性 | avatarAction/6th 证据 |
|---|---|---|---|
| 13337 | BeiDou.exe.i64 | 本端v17.7 | 无 avatarAction/HexaCore/6th |
| 13338 | `Angel.i64` | v083 | 无 avatarAction/HexaCore/6th |
| 13339 | 282MapleStory.exe.i64 | **282/TMS** | 6thSpiritCaliber@0x1481fdeb0、6thDeadSpace@0x1481fd108、avatarAction路径@0x1487fba78（阶段1已反编译）；本轮该端主线程卡死超时，未再强求 |
| 13340 | MapleStoryT.i64 | **中高版本(V技能时代)** | `subAvatarAction`@0x241702c，xref→`CActionMan::Init@0x4f4810` + `load_item_action@0x4ea220`；无6th动作串 |

### 资源包端（orange-wz 实时 probe，128B key + 各端IV）
| 端 | 包 | 6转/5转技能节点实测 |
|---|---|---|
| 282 (LATEST IV `AAAAAA==`) | `_Canvas_005.wz/114.img/skill/1141500` | **只有 icon/iconMouseOver/iconDisabled/hit**；1141502 多 effect/effect2。**无 action、无 avatarAction 节点** |
| 192 (LATEST IV) | `Skill_019.wz/40001.img/skill/400011001` | icon/summon/**common**/.../**action->['0']**（5转 action 是 LIST 结构）；无 avatarAction |
| GMSCW | `_Canvas_000.wz/114.img/skill` | 1141500 不存在（版本布局不同） |

## 二、多端交叉裁决（核心）

### 裁决1：6th动作串是"服务端逻辑标记"，不是"客户端动画资源节点"
- 三资源端交叉：**282客户端6转img无任何 action/avatarAction 节点**（只有 icon/hit/effect）；6th动作串只在服务端XML的 `<string name="0" value="6thSpiritCaliber"/>` 里。
- 192的5转有 `action->['0']`（客户端节点），但那是**5转标准动作**，且本端5转已用 action 节点正常施放（阶段1 probe：5转52技能全有action）。
- 结论：把6th动作串当"资源节点注入img"是**错误路径**——282自己的客户端img都没这个节点。

### 裁决2：avatarAction 是 CActionMan 通用命名动作系统（多IDA端一致）
- MapleStoryT(13340)：`subAvatarAction` 被 `CActionMan::Init` 和 `load_item_action(nAction,nJob,nID,CActionFrame*,...)` 引用 → avatarAction 是**角色动作管理器的子动作**，用通用 CActionFrame 帧。
- 282(13339，阶段1)：6th动作串经 `sub_1408A9AC0` 注册到全局动作表 `qword_149BB5410`，加载器 `sub_146097680` 管理多层动画资源。
- 两端语义一致：**avatarAction = 动态命名动作系统**（action 是任意字符串，动态加载帧），不是固定 Stance 枚举。

### 裁决3：本端根本性差距 = 动作模型不同
- 本端 `BodyDrawInfo.h:30-54 BodyAction`：`stance = Stance::by_string(src["action"])`，只能把 action 映射到预定义36个 Stance（Stance.cpp:101-139），不认识的6th串返回 NONE。
- 本端无 CActionMan、无 CActionFrame 动态体系、无 avatarAction 加载器。
- 因此："让6转播专属动作" 在本端 = **改造底层动作模型**（从 Stance 枚举扩展为命名动作帧系统），引擎级重构，非注入节点可解决。

## 三、为什么"不随意适配"
- 若按单端(282 IDA字符串)强行在本端塞 avatarAction 节点 → 本端无对应加载器，节点不会被消费，等于无效改动（臆造）。
- 若把6th动作串硬映射成已有 stance（如 swingO1）→ 真相不符（282是多段专属动作），属于"随意适配"，用户明确禁止。
- 三端证据一致指向：本端要支持专属动作，必须实现 CActionMan 等价的命名动作系统，且需要6th动作帧资源——而282客户端img里没有这些帧节点（外链Canvas提取路径仍不明）。

## 四、可落地的确定结论 & 后续
1. **6转"能击杀"已在阶段1解决**（common伤害，30/30 live验证），该部分证据充分、无争议。
2. **6转专属施法动作**：多端证据确认本端缺失整套命名动作系统。落地需：
   - 步骤A（资源）：从282外链Canvas定位并导出6th动作帧（仍未找到节点路径；需专门攻关，不可臆造）。
   - 步骤B（引擎）：本端新增命名动作系统（CActionMan等价），扩展 BodyDrawInfo/CharLook 支持任意action串→帧序列。
   - 步骤C（接线）：Skill::apply_actions 对6转走命名动作。
   这三项均为大工程，且步骤A资源未攻克前不应启动B/C（否则无真资源可播）。
3. **不建议本轮实现**：在资源(步骤A)未拿到权威帧之前实现B/C，会重演"有代码无素材"的空壳，违反禁臆造门禁。

## 五、诚实边界
- 282 IDA端本轮卡死，其6th动作证据来自阶段1已固化反编译（地址级），并经 MapleStoryT 第二端 CActionMan 机制交叉印证。
- 3个资源包端为 orange-wz 本轮实时 probe，节点结论可直接复核。
- 全程未改产品代码/资源；live exe SHA `0ac8cbab…b264` 未变。

---

## 更正（2026-12-15 下午）—— 用户指出查错目录，深挖后推翻上述"无法落地"结论

**用户指正**："高版本资源目录一般都在分类的 _Canvas 目录下，具体不能按照低版本目录路径查询。" 用户是对的——初版用低版本 `Skill/*.img` 口径查 6th 动作，找错了地方。

### 重新取证（按高版本正确口径）
1. **282资源体系**：`Data/Skill/Skill.wz`(153B PKG1索引) + `Skill/_Canvas/_Canvas_000..125.wz`(126像素卷)；`Data/Character/Character.wz` + `Character_000.wz`(逻辑) + `Character/_Canvas/_Canvas_000.wz`(像素)。**不能只看 Skill/_Canvas**。
2. **6th动作帧真实位置**（决定性）：`Character_000.wz/00002000.img/<6th动作名>`，如：
   - `00002000.img/6thSpiritCaliber/0/{action:alert,frame:2,delay:60}`、`/1/{action:swingOF,frame:2,delay:60,alpha:200,move:(50,-106),rotate:270}`、…
   - `00002000.img/6thDeadSpace/0/{action:alert}`、`/1/{action:blink,delay:5280}`、`/2/{action:alert}`
   - 28个6th动作节点**全部存在**（orange-wz 实测 28/28），每段 2-9 个动作脚本帧。
3. **结构本质**：6th动作**不是全新身体帧**，而是「经典 stance + frame + delay + move（+alpha/rotate/hide*）」组成的**动作脚本序列**——每段 action 值都是本端已有的经典 stance（alert/swingOF/swingT2/blink…）。
4. **本端机制天然匹配**：本端 `BodyDrawInfo::init`(BodyDrawInfo.cpp:32) 就读 `Character["00002000.img"]`，把帧的 `action` 串存 `body_actions[动作名][frame]`；`CharLook::set_action(acstr)`(CharLook.cpp:645-668) → `get_action` → 播放该序列。`SingleAction::apply`(SkillAction.cpp:55-58) 调 `target.attack(action串)`。**_structurally identical**。

### 修正裁决
- ❌ 旧结论"需引擎级重构 CActionMan / 资源外链Canvas提取不出" —— **错误**（查错目录 + 误解动作结构）。
- ✅ 新结论：6th专属动作可落地，路径为：
  1. 资源：把282 `00002000.img/<28个6th动作名>` 节点序列注入本端 `Data/Character/00002000.img`（orange-wz，GMS key，pixel级/plaintext级）。
  2. 引擎：`BodyAction`(BodyDrawInfo.h:30-87) 补 `alpha`/`rotate` 字段（明确语义，非臆造）；hide* 类按表现需要后续处理。
  3. 接线：给30个6转 skill img 补 `action` LIST（值为6th动作串，对齐服务端XML权威），使 `SingleAction` 走专属动作序列。
- 这是**资源注入 + 小字段扩展**，不是引擎重构。282客户端img本身不含action节点（那是对的，动作序列在 Character img 里，不在 Skill img 里）。

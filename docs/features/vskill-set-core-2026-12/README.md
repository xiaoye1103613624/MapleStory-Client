# 5转技能集(400001xxx)补全 + 核心强化+5 —— 实现逻辑与证据（2026-12-01）

## 0. 目标与边界

- 补客户端 live `40000.img`（400001xxx 段，含真图标）+ `String/Skill.img` name/desc 明文。
- 服务端下发核对（SkillFactory 加载 / Character Packet 封包）——**无需改码**（机制已覆盖）。
- 核心强化+5：`Player::get_skilllevel` 叠加 VCoreState 核心 level，放宽 masterlevel 钳制。
- 零回归、独立 OutDir 编译、不 git commit、不部署服务端、不碰 ItemParser、无 DB 写。

## 1. 审计基线（只读证据）

- `_session_usermsgs.txt:310`：192 有 `40000.img.xml`(2.15MB) + String，400001000 绳索连接 / 400001006 强化极速领域等；客户端缺。
- `docs/features/create-char-192-197-full-port-assessment-2026-11/evidence/s9-fifthjob-audit-2026-11-26.md:20-26`：s9 VCore 空壳、40000.img.xml 缺（**注：该条已过时**，见 §3）。

## 2. 导入清单与 probe（orange-wz MCP v1.157.49，端点 127.0.0.1:10012）

源（192，ZERO key `AAAAAA==` + 128B DEFAULT_KEY）：
- 客户端：`E:\MXD\【2023.8.8江浩生日福利】怀旧岛192整合版\...\Data\Skill\Skill_018.wz/40000.img`（**含真 canvas 图标**，skill 子树 64 个 400001xxx）
- 服务端 XML：`...\server197\wz\Skill.wz\40000.img.xml`（1,916,024B，`skill/400001000~...`，common/maxLevel=25；无 level 子树）
- String：`...\server197\wz\String.wz\Skill.img.xml`（UTF-8，400001xxx 明文 name/desc/h）

目标（live，GMS key `TSPHKw==`）：`E:\MXD\BeiDou-Client-xy\Data\`

流水线（§3.1 硬门禁）：`load_files(192 ZERO)` → `create_img_file(GMS)` → `copy_paste_nodes(skill/info 子树到根)` → `save_as(staging)` → `batch_convert_key(GMS→GMS, verify:true)` → probe → 原子替换 live。

**probe 结果**：
- staging 106,160,616B；`batch_convert_key` → `success:1, failure:0, verify:true, ok:true`，fingerprint `4be06b6b...`。
- GMS key 重新 load converted 产物：`skill` 下 400001xxx **64 个**，源/目标 ID 完全一致（MISSING: []）；`skill/400001000/common/maxLevel` 可读。
- 部署：live `Data/Skill/40000.img` = 106,160,616B，SHA256 `14f45ccc...`（部署后实时核对）。
- String：224 节点 create 成功，live `Data/String/Skill.img` 922,067→938,896B，SHA256 `f52668dd...`；probe 抽样 400001000/001/002 中文 name 可读。

**导入技能清单**：`evidence/manifest_400001xxx.json` 收录 65 个 ID（400001000–400001064），其中 64 个在 192 客户端源（000–063）；400001064（艾尔达喷泉）仅 197 服务端源有，但 192 客户端源无图标 → 未臆造导入。

## 3. 服务端下发核对（无需改码）

- `gms-server/src/main/java/org/gms/client/SkillFactory.java:112`：`length() <= 9` 已放宽覆盖 `40000.img`；:125-131 遍历 `skill` 下所有 id → 400001xxx 自动加载。
- s9 `wz/Skill.wz/40000.img.xml` **已存在**（2,153,504B，64 个 400001xxx，git commit `6a9f1f0e6f`），无需重复导入；缺 400001064（6转艾尔达喷泉），但两端权威源均不含该技能的客户端数据 → 如实标注。
- `PacketCreator.java:861-882` `addSkillInfo`：全量下发 `chr.getSkills()` id+skillLevel（+四转 masterLevel）——400001xxx 只要在角色技能表即下发；卡点在「角色如何获得技能」（快速转职脚本），非资源/加载。
- 服务端 VCore：`VCoreService.java:17/111-118` 注释明确"未接数据库读写、loadFromDb TODO、重启后为空"→ **空 stub**；`getCores()` 恒空 → VCORE_LIST 包恒空。
- **本次服务端零 Java 改动**（git status 中的 M 文件为其它 agent 并发改动，未触碰）；故未执行 mvn compile，无 class mtime 更新项。

## 4. 核心强化+5 实现（行号级）

| 文件 | 行号 | 改动 |
|---|---|---|
| `IO/UITypes/VCoreState.h` | 63-79 | 新增 `get_skill_level_bonus(skillid)`：遍历 list，skill1/2/3 命中取最大 core.level，未命中 0 |
| `Character/Player.cpp` | 33 | include VCoreState.h |
| `Character/Player.cpp` | 1211-1221 | `get_skilllevel`：`base=skillbook.get_level()`；base>0 时 `+ bonus`；base<=0 原样返回 |
| `Character/Player.cpp` | 616-620 | 攻击钳制 masterlevel：`+= bonus`（与 get_skilllevel 同口径） |
| `Gameplay/Combat/Skill.cpp` | 23 | include VCoreState.h |
| `Gameplay/Combat/Skill.cpp` | 580-587 | `can_use` 上限：`eff_master = wz_master + core_bonus`，`level>eff_master` 才拒绝 |

**语义**：VCoreEntry.level（0x3771 的 byte level）线性抬高技能等级，参考端"黑暗之矛核心+5→技能25→30"。取 max 而非 sum，避免多核心重复叠加虚高。

**零回归论证**：普通技能未被任何核心 skill1/2/3 引用 → bonus 恒 0 → get_skilllevel 返回原值、钳制原逻辑；VCORE_LIST 为空（当前服务端 stub）→ 所有技能 bonus=0，行为与改动前完全一致。

**诚实边界**：
- 192 V 技能资源**无 `level/` 子树**（仅 common/maxLevel），`get_stats(30)` 会返回 null_stats（全 0）→ 核心+5 目前是**等级数值层**（显示/can_use/逻辑判定），不直接改变伤害数值；VSkill 效果引擎仍是既有 BLOCKER。
- 服务端 VCore 为空 stub，客户端 0x3771 无数据 → 真机当前不会显示核心加成；**服务端补齐 VCore DAO/addCore/登录同步是另案**。本次做到"客户端有数据就叠加"。

## 5. 验证与编译

- 客户端独立 OutDir：`tools/_build_vskill_set_core.bat`，OutDir `build-vskill-set-core/`，IntDir `build-vskill-set-core-obj/`（**主 obj 未动**）。
- 首次编译 C2535 `UIStateGame.h:82 remove_icon 重定义`：并发 agent 在编译中（23:33:43）修改该头文件导致读到半截状态（非本次改动）；文件稳定后**增量重编 BUILD_EXITCODE=0，0 error**，exe `build-vskill-set-core/MapleStory.exe` 6,066,688B（23:41）。
- 本次改动 obj mtime：Player.obj 23:31:43、Skill.obj 23:32:04（均重新生成）。
- 服务端：无 Java 改动 → 无编译/class mtime 项。

## 6. 未做到 / 真机未验声明

- ❌ 真机发包/tooltip/技能栏点测：**未做**（无真机环境）；所有客户端结论为源码+资源+编译证据，非真机验收。
- ❌ 核心+5 真机可见：**当前不可见**——服务端 VCore stub 无数据源（另案）。
- ❌ 400001064（艾尔达喷泉）客户端图标/明文：192 客户端源无此技能，未臆造；服务端 40000.img.xml 亦缺。
- ❌ VSkill 效果引擎（indie/ForceAtom）：既有 BLOCKER，本批不实现。
- ❌ 服务端 mvn compile / 部署：本次服务端零 Java 改动，未执行（避免干扰并发 agent 的未提交改动）。

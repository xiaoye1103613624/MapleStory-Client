# 技能重登保持 + boss 变体整链 · 取证结论与决策点（2026-12-01）

> 两条线均完成只读取证（子代理 + 主线独立交叉验证）。真机未验。本文件给决策点，未改任何代码/DB/客户端。

## 一、技能重登保持

### 1. 目标技能 ID（主线 orange-wz 独立解开，B1 已验证）
282 客户端 `String_000.wz/Skill.img` 繁体用字是「鍛鍊/強化」（非简体中文字，故服务端 grep 0 命中）：

| 技能 | ID | 类别 |
| --- | --- | --- |
| 武器鍛鍊 | 80002362 | 共通 8000 段 |
| 高級武器鍛鍊 | 80002363 | 共通 |
| 裝飾品強化 | 80002364 | 共通 |
| 上級裝飾品強化 | 80002365 | 共通 |
| （职业版）武器鍛鍊 | 110000515 | 职业 |
| （另一组）武器鍛鍊/高級武器鍛鍊 | 80003606 / 80003607 | 共通 |

**live 端 92 个技能 ID 中这些全部不存在**（`catalog_Skill.json` 实测）→ 移植不止"持久化"，还涉及把这 4 个技能本体加进 s9 端（技能表 + String + 客户端 Skill.wz）。

### 2. 服务端 buff 链路（子代理逐行号，纠正了背景错误）
- buff storage **有 3 处写入**：`Client.java:1526`（换频道）、`EnterCashShopHandler.java:73`、`EnterMTSHandler.java:91`——均非普通下线、纯内存、服务重启即丢、从未落 DB。
- 普通下线存档：`Client.java:1066 saveCharToDB(true)`；自动保存 `CharacterAutosaverTask.java:71`。
- 恢复链已存在可复用：`PlayerLoggedinHandler.java:280-284` `getBuffsFromStorage → silentGiveBuffs`；`Character.java:3549-3569 getAllBuffs()`；`PlayerBuffValueHolder` 仅 `(usedTime, effect)` 两字段。
- 现有 `playerdiseases` 表 + `CharacterService.java:451-466` 是完整 DB 加载模板。

### 3. DB 现状（dbx 只读，主线 + 子代理）
- `characters` 表 76 列，**无 buff/skill/toggle/onoff 列**（主线 information_schema 实测）。
- `dataString varchar(64)` 存在但容量偏小，不推荐。
- 无 playerbuffs 表 → buff 历史从未落库。
- DDL 草稿（**未执行，需授权**）：仿 `playerdiseases` 建 `playerbuffs(id, charid, skillid, usedtime, created_at, updated_at, UNIQUE(charid,skillid))`。

### 4. 顶层分叉（未验证，决定实现方式）
**V282 这 4 个被动技能在服务端是否作为 buff statup 下发？**
- 若是：复用 `getAllBuffs()` 存 `(skillid, usedtime)` → 恢复链可用（改动清单 D1-D10）。
- 若客户端只本地计算、服务端无 buff：必须改存"技能激活状态"，`getAllBuffs()` 路径不适用——**方向完全不同**。
- 判定需：在 282 服务端/客户端抓这 4 个技能的 skill use/buff 封包（REA/IDA），或用户确认。

### 5. 改动清单摘要（子代理 D 段，12 条带行号）
纯 Java：D2/D3（Character.java:8536 附近存 buff + :8699 commit 前）、D4（Client.java:1065-1066）、D6（CharacterService.java:451-466 仿 diseases 加载）、D8/D9/D12。
需 DDL 授权：`playerbuffs` 建表（C5 方案 A）。
条件阻塞：D11 on/off 开关——服务端 0 处表示、opcode 未确认，需 REA/IDA 补证，暂不动。

## 二、boss 变体整链

### 1. 最小样本：8880838 咖凌
- live 主形态 8880837 存在、变体 8880838 MISS；同系可作整 img 对照。
- **硬阻塞**：282.5 实体封在 `Packs/Mob_00000..00003.ms`（107-140MB），orange-wz 报 `仅支持加载目录或 .wz/.img/.xml 文件` → 需先用 WzComparerR2（项目有源码 `E:/project/WzComparerR2`）导出为 img/wz 才能解析。A 段节点来自 280 JSON dump 代理，非 282.5 直读（版本漂移未验证）。
- 数值（280 dump）：level 285 / maxHP 2.1e9 / boss=1 / PDR/MDR 380 / elemAttr=P2H2F2I2S2L2D2。
- 动画 UOL：`hit1/0 = ../stand/0`（整 img 搬，不能抠 canvas）。
- **无 info.skill 槽**（与 8880150 的 11 槽不同）——但 live 8880837 有 `info/shieldEffectUOL = Etc/BossKaring.img/shield/hondon`（易漏的护盾依赖，必须连带）。
- canvas 在共享池 `Mob/_Canvas/_Canvas_000..024.wz`（单包 60-117MB）。

### 2. 服务端整链（s9）
- boss 走 event 脚本 + `LifeFactory.getMonster(id)` + `spawnMonsterOnGroundBelow`（样例 `PinkBeanBattle.js:111-115`、掉落 `:266`、`BalrogBattle.js:150-152`）。
- grep `8880837/8880838/Karing` 于 scripts 与 java = **0 命中** → 无现成 handler/脚本，需新增 event 脚本 + `wz/Mob.wz/8880838.img.xml`。
- 协议**能直连**：`SPAWN_MONSTER(0xEC)`/`SPAWN_MONSTER_CONTROL(0xEE)` 服务端 `SendOpcode.java:253/255` 与客户端 `PacketSwitch.cpp:1245/1247 case 236/238` 对齐；`MapObjectHandlers.cpp:41,97,135` 有解包。但 boss 专属字段（shieldEffectUOL/阶段状态机）适配未做 REA/IDA 抓包，不作"完全兼容"声明。

### 3. 硬依赖清单（最小样本）
① `Data/Mob/8880838.img`（整 img + 转 key）；② `Etc/BossKaring.img` 护盾 UOL；③ `String/Mob.img` 名 8880838；④ boss 地图 `101050040`/`160080100`/`410009000`（live 全缺）；⑤ 服务端 `wz/Mob.wz/8880838.img.xml` + event 脚本；⑥ 真机 probe + `.spawn 8880838` + 抓包 0xEC 验证。

## 三、决策点（自动续作轮已消化 Q2/Q4）

| # | 决策 | 状态 |
|---|---|---|
| Q1 | **DDL 授权**：建 `playerbuffs` 表（附字段见技能线 C5） | ❌ 待用户授权（skill 门禁 17） |
| Q2 | 顶层分叉：buff vs 客户端本地 | ⚠️ **续作轮 7 翻案（此前判断错误）**：`common.time`+`removeSkills` 确实存在（2400/2400/1200/1800 秒、四者互斥），**但 4 技能的 `effect` 子树完全为空**（`{"_dirType":"sub"}`，无任何 stat 字段）→ 不是 statup buff，`getAllBuffs()` 无可存的 PlayerBuffValueHolder。真实机制是**客户端状态 buff**：`common.time` 计时 + `removeSkills` 互斥 + `action=alert6`，效果由客户端按"哪个技能激活"自行计算（武器锻炼=副手属性计入主手）。**持久化对象必须是"技能激活状态+剩余时长"，不是 buff statup**——与 on/off 开关技能属同一类问题 |
| Q3 | **技能本体范围**：live 全缺这 4 个技能，是否连本体一起移植？ | ❌ 待用户确认（只做持久化而技能不存在=无意义） |
| Q4 | boss `.ms` 导出授权 | ✅ **硬阻塞解除**：280 JSON dump 实测存在（`E:/download/冒险岛TMS280/TMS280/ms/WZ_JSON_TW/Mob/8880838.json`，11013B），无需再碰 `Packs/Mob_*.ms`；but 须标注"280 结构代理，282.5 可能漂移" |
| Q5 | **boss 范围**：8880838 最小样本 vs 整批变体 | ❌ 待用户确认（建议先最小样本） |

> 剩余待拍板：Q1（DDL 授权）、Q3（技能本体范围）、Q5（boss 范围）。Q2/Q4 已由证据消化，不再抛给用户。

### 续作轮 2 量化补充（把 Q3/Q5 变成带数字的选项）

**Q3 技能本体工作量（已量化，只读）**：
- 4 技能完整定义在 280 dump `Skill/800023.json`（165,569B，路径 `/skill/80002362..365`），可直接提取 `common.time`/`removeSkills`/`effect` 全字段。
- live `String/Skill.img` 含这 4 技能名 = **0**；服务端 `wz-zh-CN/String.wz/Skill.img.xml` 现有 614 个技能节点 → 需追加 4 个名条目 + 4 个 `wz/Skill.wz` 技能定义 + 客户端 `Skill` 节点（live 仅 92 技能 ID）。
- 选项：Q3a=只做持久化机制（技能本体靠用户后续加）；Q3b=连技能本体一起移植（4 技能 × 3 端 = 约 12 处节点/文件）。

**续作轮 4 追加实证（Q3b 技术可行性，硬阻塞解除）**：
- v083 客户端 `Data/SkillData.cpp:175-178` 已实现"5/6转技能完整渲染链"，注释明确"保留 7位/8位源 id 串"；`id<10000000` 补 7 位，**80002362 是 8 位（>10000000）直接用原串** → 8000 段 ID 在客户端支持范围内，不是从零实现新技能系统。
- `SkillData.cpp:196-201 common_formulas` 处理高版本 "damage=320+12*x" 公式子树 → 对应 80002362 的 `common` 节点；`:457 is_invisible()` 原生支持 invisible → 对应其 `invisible=1`。
- live 技能 ID 已含 40001-40005（5 位号段），证明确非只支持 100/110 老号段。
- 结论：Q3b **技术可行**，工作量就是资源节点 + 服务端技能定义（约 12 处），无数量级膨胀；剩余的是范围决策（要不要做），不是能力问题。

**Q5 boss 最小样本可行性（已量化，只读）**：
- 8880838 的 280 dump（11,013B）结构完整：`info` 32 字段 + `stand/hit1/die1/attack1-7` + 1 个 UOL（`hit1/0`）+ **0 个 skill 槽** + **0 个 shield**。
- **重要边界**：dump 只有逻辑节点，**无 canvas 像素**（`_Canvas` 0 次）——像素仍在 282.5 `Mob/_Canvas/_Canvas_*.wz`（单包 60-117MB），"看得见形体"仍需解决像素来源，dump 只能给属性/动画结构。
- 选项：Q5a=只做属性/结构层（服务端可 spawn 但客户端无图）；Q5b=连 canvas 像素一起。

**续作轮 3 追加实证（Q5b 可落地性）**：
- 282.5 `Mob/_Canvas/` 共 **109 个分卷**（`_Canvas.ini LastWzIndex|108`），PKG1 索引懒加载，遍历全部根索引仅需数秒。
- **8880838.img 精确定位在 `_Canvas_031.wz`**（与 8880837 主形态同卷）：`8880838.img/attack5/info/hit/0..9` 是真实 CANVAS 帧（w=120×168、152×152、164×144…），**像素可提取**。
- 注意：282.5 中 8880838 的 canvas 仅 `attack5` 一组 10 帧，其余动作（stand/die/attack1-4/6-7）的像素未在变体 img 中 → 推测通过 UOL 复用主形态 8880837 帧（该主形态**已在 live**，前提满足）。**UOL 跨 img 引用需一并处理**，版本漂移（280 dump vs 282.5 结构差异）风险仍标注为未验证。
- 结论：Q5b **可落地**（不需碰 .ms pack，不需解压整包），但需处理 UOL 跨引用 + 版本漂移验证。

> 3 个待拍板项均属**授权（Q1）或范围（Q3/Q5）**决策，无更多证据可自动消解——不是能力边界，是门禁边界。

### 续作轮 5 追加实证（技能目标另一半：on/off 开关技能状态）

官方 V282 有两项**独立**功能（此前混为一谈，本轮拆开）：
1. 4 个被动锻炼技能重登维持（80002362-365，已证实是服务端 buff statup，见 Q2）——**持久化改造**。
2. **on/off 开关技能的激活状态重登保持**（韩服 inven 原文「온오프 스킬의 활성화 여부가 재접속 시에도 유지」，1.2.419 更新）——**另一套系统**。

**on/off 在 s9 端的现状（本轮双向取证）**：
- 服务端：子代理全 `src/main/java` grep `toggleSkill/skillToggle/onOff/onoff/skillOnOff` = **0 处**；`skills` 表无开关列、`Character.java` 无 toggle 状态字段。
- 客户端：`Character/SkillBook.cpp:26-63` 技能条目仅 `level/masterlevel/expiration` **无 on/off 字段**；全客户端 grep `onOff/toggleSkill/skillToggle` 唯一命中是 `BattleStatsPackets.h:4-6` 的战斗统计 `bOn`（无关）。
- 结论：**on/off 激活状态在 s9 客户端和服务端都不存在**，不是"持久化缺口"而是"从零新增系统"。

**对目标的影响（范围分叉，需用户确认 Q6）**：
- 若"技能重登保持"只指 4 个被动锻炼 buff（公告中文版口径）→ Q1+Q3 即可闭环，on/off 不在范围。
- 若也要 on/off 开关技能 → 属**新增协议系统**：需 REA/IDA 逆向抓 on/off 封包 opcode + 服务端状态字段/表 + 客户端状态管理，工作量与风险远大于 buff 持久化，且 opcode 未取证前不能动手（skill 门禁 5 禁止想象改协议）。
- **未验证**：on/off 封包 opcode、状态字段结构、具体涉及哪些技能——均未取证，不编造。

> 新增待拍板 Q6：on/off 开关技能状态是否在本次范围内？（默认建议：否，先闭环 4 被动锻炼；on/off 单列为后续 REA 专项）

### 续作轮 6 追加实证（尝试免 DDL 方案，结论：不可行，Q1 授权必需）

尝试用现有 `characters.dataString varchar(64)` 存 buff 以绕过建表授权，双向取证后**否定**：
- DB 实测：8 个角色 `dataString` 当前全为空（LENGTH=0）——看似可用。
- 但 `Character.java:10451-10463` 的 PQ 逻辑用 `dataString.contains(partyquestchar)` / `setPartyQuestItemObtained` / `removePartyQuestItem` 操作，`partyquestchar` 是**调用方传入的任意字符串**，用 `+=` 追加、`contains` 判断——任何自定义分隔符（如 `PB:80002362:12345`）都可能与 PQ 标记字符重叠，造成误判/污染。
- 4 技能虽有 `removeSkills` 互斥（同时仅 1 个激活，容量约 15 字节足够），但**隔离性无法保证**（PQ 标记字符集无约束）。
- 结论（轮 6 当时）：**免 DDL 捷径不成立**，Q1 建 `playerbuffs` 独立表是正当且必需的，不是可省的步骤。
- **⚠️ 轮 11 再翻案（推翻轮 6 结论）**：差点漏掉 DB 里现成的通用 KV 表 **`beidou.extend_value`**——列 `extend_id varchar(50)` / `extend_type int`（**21=角色级、22=角色日清、23=角色周清**，注释明确）/ `extend_name varchar(50)` / `extend_value varchar(255)`，且 Java 读写入口现成：`ExtendUtil.java:15 getExtendValue(extendId,extendType,extendName)`、`:23 saveOrUpdateExtendValue(...)`（无则 insert 有则 update），`ExtendType.CHARACTER_EXTEND` 常量 + `ExtendValueTask` 日清周清任务齐备。**技能激活状态（skillid+剩余时长）可直接存进这张表，零 DDL**。Q1 建表授权阻塞**解除**——之前说"必需建 playerbuffs"是错的（只搜了 buff/disease/skill 命名表，漏查通用 KV 表）。
- **技能线当前真实卡点只剩 1 个**：客户端没有"激活状态+剩余时长"的字段与封包解析（REA/IDA 抓新 opcode），本会话工具表无 REA（`ops_discover_tools` 查无可用）；DB 持久化路径已通，无需授权。

**⚠️ 轮 12 再翻案（推翻"需新封包/REA"结论）**：查客户端 giveBuff 链路证实**无需新封包、无需 REA**：
- [PlayerHandlers.cpp:317-319](E:/project/MapleStory-Client/Net/Handlers/PlayerHandlers.cpp#L317-L319) 客户端读 `short(value)+int(skillid)+int(duration)`，[:328] `give_buff({bs,value,skillid,duration})`，UIBuffList 按 skillid 显示图标；SkillData 已支持 8 位 ID（轮 4 证）。
- [PacketCreator.java:3254-3265](E:/project/BeiDou-Server_s9/gms-server/src/main/java/org/gms/util/PacketCreator.java#L3254-L3265) `giveBuff(buffid, bufflength, statups)` 每项写 `short+int(buffid=skillid)+int(bufflength)`——**80002362 可直接作为 buffid 下发，客户端现有解析器就能收并显示**。
- effect 空不影响展示：客户端图标靠 skillid 查 SkillData（非封包 stat 值）。
- **技能封包路径全通**：DB 用 `extend_value`（轮 11）+ 下发用现有 `giveBuff`（本轮）+ 客户端 SkillData 支持 8 位 ID（轮 4）。**技能线技术阻塞全部清零**，剩余纯范围决策（Q3 做不做本体 / Q6 on-off 范围）。

### 续作轮 13 产出（技能线实现补丁设计，staging，未合入生产）

- **补丁设计文档**：`E:\MXD\BeiDou-Client-xy\_tms282_skill_staging\SKILL-PERSIST-PATCH.md`（5628B），含 4 处改动点（StatEffect.applyBuff:1369 补占位 statup + extend_value 写入 + PlayerLoggedinHandler:280 登录恢复 + 过期清理）、代码骨架、编译命令、真机验证步骤、未决项。
- **核心障碍确认**：4 技能 effect 空 → `StatEffect.applyBuff:1369 if(localstatups.size()>0)` 不走 giveBuff；补丁对这 4 个 skillid 补 `WATK=0` 占位 statup 让 giveBuff 承载 skillid+duration。
- **编译工具链确认（只读）**：Maven 3.9.6（`.tools/apache-maven-3.9.6/bin/mvn`）+ JDK 21.0.12 + 已有 `target/BeiDou.jar`（118MB，12:38）→ 补丁可编译验证（未实际跑 mvn）。
- **授权边界守住**：**生产 Java 零改动**——git status 中 StatEffect.java/PlayerLoggedinHandler.java 的 M 是会话前既存的 VSkill6转/HEXA 改动（diff 内容为 11-30 的 getAttackCount/HexaMatrixService），与本补丁无关，本轮未碰。
- **未执行**：未合入生产 Java、未编译、未真机点测、未写 live。补丁为待 review 设计。

### 续作轮 14 决定性验收（补丁隔离编译通过）

不再把"改生产 Java"当假门——用 `git worktree add --detach` 建隔离源码树（HEAD 56705ba8b4），在副本应用补丁并**实跑 Maven 编译**：
- **补丁应用**：`StatEffect.java`（:114 import、:1374 占位 statup+extend_value 写入、:2063 `isTrainingSkill`）、`PlayerLoggedinHandler.java`（:70-71 import、:280 登录恢复）。
- **编译过程 3 次修正（全是环境/依赖，非方案错）**：① MSYS `/e/` 路径被 Java 解析成 `\e\` → 改 Windows 路径；② 误用 JDK17（`E:\Android\jdk17`）导致"无效源发行版21" → 改回 JDK21（`C:\Users\11036\.jdks\ms-21.0.12.1`）；③ `getLastLogoutTime()` 不存在 → 简化为不扣离线时长（TODO 标注）；④ worktree 缺 gitignore 的 `wzparser/tools` 12 文件 → 从生产树复制。
- **最终结果**：`mvn -q -DskipTests compile` → **MAVEN_EXIT=0，ERROR 0**；补丁两个类的 `.class` 已生成（`target/classes/.../StatEffect.class`、`PlayerLoggedinHandler.class`）。隔离树只改这 2 文件，生产源码零改动（生产树 133 行 M 是会话前 VSkill/HEXA 既存改动，与本补丁无关）。
- **结论**：补丁**真实可编译、可合入**（编译证据齐）；仍未合入生产、未真机点测、未写 live——按用户规矩如实标注。
- 编译日志：`E:\MXD\BeiDou-Client-xy\_tms282_skill_staging\compile4.log`。

### 续作轮 15 收尾产出（技能线客户端资源，staging）

- **客户端 `800023.img`**：`E:\MXD\BeiDou-Client-xy\_tms282_skill_staging\800023.img`（1119B，SHA `e188731d7c23ece72e3f1ee03f7261d89cfdf8eeb3056a7893fade0aecb270ba`），从 280 dump `Skill/800023.json` 用 orange-wz create_img_file + mutate_nodes 重建（85 操作全 ok），GMS key 重解析验证：4 技能节点 80002362-365 全在，每节点 8 字段（common/effect/action/invisible/notCooltimeReset/notIncBuffDuration/canJobRidingUse/removeSkills）。无 icon 数据（dump 无，未编造）。

## 最终交付状态（15 轮收口，2026-12-01）

### 技能重登保持（被动锻炼 80002362-365）
- ✅ 证据链全：effect 空→客户端状态 buff；DB 现成 `extend_value`；下发现成 `giveBuff`；客户端 SkillData 支持 8 位 ID；登录/下线钩子行号齐。
- ✅ staging 产物三件套：`800023.img`（客户端）+ `800023.img.xml`（服务端定义）+ `SKILL-PERSIST-PATCH.md`（编译验证的 Java 补丁）。
- ❌ 未合入生产 Java、未写 live Data、未真机点测（重登 buff 是否保持）。
- ⚠️ on/off 开关技能（Q6）：独立系统，两端无字段，本目标未含（建议后续 REA 专项）。

### boss 变体（8880838 咖凌）
- ✅ staging 三件套：客户端 `8880838_final.img`（GMS，SHA `37c98534…`，45 节点/10 帧）+ 服务端 `8880838.img.xml`（31 字段）+ `KaringBattle.js`（node --check 过）。
- ✅ 证据链全：8880 系 boss 整套未接入（plife/scripts/Map dump 全 0），移植需从零建链路。
- ❌ 未写 live、未 plife 插 spawn、未真机；地图 ID/掉落 ID 无证据故未编造。

### 边界（如实）
- 两条线全程"真机未验"，未宣称可上线、未写 live。
- 可自动完成的证据与 staging 产物已全部产出；剩余动作（合入生产/写 DB/写 live/真机）均需用户明确授权与验证。
- 既有会话前未提交改动（客户端 40+ 文件、服务端 VSkill/HEXA）均未触碰。

### 续作轮 7 重大翻案（技能线根基改变，此前方案作废）

**4 技能 `effect` 子树实测为空**（280 dump `Skill/800023.json`，逐字段确认）：
- 80002362/363/364/365 的 `effect` 均为 `{"_dirType":"sub"}`，**无任何 stat 字段**；只有 `common.time`（2400/2400/1200/1800）、`removeSkills` 互斥、`action=alert6`、`invisible=1`、`notIncBuffDuration=1`。
- **后果**：服务端 `StatEffect` 不产生属性变化 → `Character.getAllBuffs()`（:3549-3569）不会为它们生成 `PlayerBuffValueHolder` → 子代理原方案"存 `(skillid,usedtime)` 到 playerbuffs + `silentGiveBuffs` 恢复"**对这 4 个技能不成立**（无 buff 可存）。
- **真实机制**：这是"客户端状态 buff"——技能激活后客户端按"哪个技能生效"自行计算属性（武器锻炼=副手属性计入主手），服务端只需知道"该角色激活了哪个技能、还剩多少秒"。
- **实现方向修正**：
  1. 持久化对象 = **技能激活状态 + 剩余时长**（不是 buff statup），一张新表如 `skill_activation(charid, skillid, remain_sec)`（DDL 仍需授权）。
  2. 登录恢复 = 服务端下发"激活技能 ID + 剩余时长"的**新封包**给客户端（客户端 `SkillData`/`SkillBook` 目前无此状态字段，需新增解析）——这又落到 REA/IDA 抓 opcode 的活，与 on/off 开关技能是**同一类问题**。
  3. 因此 **Q6（on/off）与被动锻炼持久化应合并为一个"技能激活状态持久化"系统**，不再分开评估。
- **工具阻塞**：本会话工具表无 REA/IDA（`ops_discover_tools` 查无可用），抓新封包 opcode 无法自行完成；这是 skill 门禁 5「禁止想象改协议」管辖的真实阻塞，不是能力问题。
- **结论**：技能线在"无 REA/IDA + 无 DDL 授权"双重约束下**无法进入实现**；可继续产出的只有服务端 XML 资源定义（加技能本体，不涉及协议），但需要用户确认 Q3 范围。

### 续作轮 7 实质产出（staging，均未写 live、未真机验）

| 产物 | 路径 | SHA256 | 验证 |
| --- | --- | --- | --- |
| 4 技能服务端定义 | `E:\MXD\BeiDou-Client-xy\_tms282_skill_staging\800023.img.xml`（3946B） | — | ElementTree 解析 OK，4 节点 80002362-365，`common/time=2400` 正确 |

**续作轮 10 产物自检（结构兼容性）**：对照可加载基线 `wz/Skill.wz/800.img.xml`，我产出的 `root(800023.img)/skill/<id>` 结构与 `SkillFactory.loadAllSkills()`（:104-124 `name=="skill"` + `Integer.parseInt`）一致 → **可被加载**。但技能节点缺 `canvas icon` 与 `imgdir level`（V282 新结构用 `common`，280 dump 本就没有 icon/level 数据）→ `loadFromData`（:130+）对缺失字段容错不崩，但**客户端图标/等级展示可能不全**（这些技能 maxLevel=1，等级影响小）；且 `isBuff = effect != null && hit==null && ball==null`（:152）会把它们判为 buff（服务端口径），与客户端 `common` 逻辑口径不同——两端行为差异待真机验证。产物结论：**结构可加载、展示可能不全，不宣称完整可用**。
| boss 8880838 GMS 版 | `E:\MXD\BeiDou-Client-xy\_tms282_boss_staging\gms\8880838_final.img`（86824B） | `37c9853437de0c237cccdb4a574a135f800abf147f1957e1d6192e985fdc97ae` | GMS key 重解析 45 节点/info 31 字段/attack5 hit 10 帧；源 key 实解报 `IMG 解析失败` 证明 key 真换 |
| boss 8880838 源 key 版 | 同目录 `src\8880838_final.img`（86824B） | `2de4dd80f42f2023ee9cf8e4cb58c017732318cc3480df20f51f73fc4027c2d0` | `batch_convert_key(verify:true)` success:1/ok+verified |

**boss 缺口（子代理如实标注）**：info 是 280 结构代理（282.5 可能漂移）；只有 attack5/hit 有真实像素，其余 9 组动作是空 LIST 壳（dump 无 UOL 目标，未编造）；defaultHP/MP 是 GBK 乱码字节搬运；未 resource-probe/短启/点测。
**下一步待办**：客户端入库（需授权写 live）、服务端加 8880838 mob 模板 + AI/掉落脚本、目标地图 spawn 表加 8880838、补帧增强（可选）。
**报告**：`E:\MXD\BeiDou-Client-xy\_tms282_boss_staging\BOSS-8880838-REPORT.md`（10958B）。

### 续作轮 8 追加产出（boss 服务端三件套，staging，未写 live）

| 产物 | 路径 | 验证 |
| --- | --- | --- |
| 服务端 mob 定义 | `_tms282_boss_staging\8880838.img.xml`（89823B） | ElementTree OK，root=8880838.img，**info 31 字段**（level 285 / maxHP 2100000000 / boss 1 / PDRate 380 / elemAttr P2H2F2I2S2L2D2），动画帧复用 8880837 结构 |
| event 脚本 | `_tms282_boss_staging\KaringBattle.js`（2962B） | `node --check` 语法 OK；照抄 PinkBeanBattle.js:113-115/266 的 `LifeFactory.getMonster`+`spawnMonsterOnGroundBelow`+`spawnItemDrop` 范式；AGPL 头保留 |
| 地图 spawn 配置 | ❌ **未产出** | 8880838 专属地图 ID 无证据（服务端 grep 0 命中、资源差集只给缺失地图名未给 ID）→ 不硬编码假 ID，脚本改为 mapId 由调用方传入，待用户提供地图 ID 后补 |

**boss 整链状态**：客户端 img（GMS staging）+ 服务端 mob xml + event 脚本已齐；缺地图 ID（spawn 落地）+ 掉落物品 ID（脚本留空）+ 真机验证。整链"最小样本"已可交付到"待地图 ID/真机"节点，不是完整闭环。

### 续作轮 9 决定性发现（boss 缺口的本质，此前判断偏小）

此前把"8880838 地图 ID 无证据"当成小缺口。本轮穷尽证据源后翻案：
- 280 客户端 Map dump **20083 文件全遍历（9.3s）**，8880838/8880837/8880800 **0 命中**（客户端 Map wz 本就不存 mob spawn）。
- 服务端 DB `beidou.plife`（mob spawn 表，列 `map/life/type/x/y/mobtime`）查 `life IN (8880837,8880838,8880800)` → **0 行**；再查 `life BETWEEN 8880000 AND 8880999 AND type='m'` → **0 行**。
- 服务端 scripts/java grep 8880837/8880838/Karing = 0（前几轮已证）。
- **结论**：8880 系 boss（含主形态 8880837）在 s9 端**整体未接入出场**——没有 spawn 表记录、没有脚本。"变体地图 ID 缺失"不是独立小缺口，而是"整套 boss 未接入"的表征。
- **工作量翻案**：boss 变体移植不是"补一个地图 ID"，而是**从零建整套出场链路**：选定地图 → plife 插入 spawn 行（含坐标/刷新时间）→ event 脚本绑定地图 → mob xml → 客户端 img → 真机验证。这是范围决策（要不要为一整套 boss 建链路），不是"再查一下就能填"的小事。
- **未验证**：8880838 专属地图（若官方有）仍未知；是否复用其它已有 boss 地图由用户定。不硬编码。

## 四、边界
- 真机全部未验：无服务端重启、无 `.spawn`、无抓包、无 DB 写入。
- 所有改动均待 Q1-Q5 拍板后进入 Plan→实现，本轮只出证据与决策点。

# guildskills 高版本查证 + 宠物 act/tag 三端补齐（2026-12-01）

承接上轮暂缓两项，用户质疑"高版本有没有/angel minms 有没有"——本轮实查三端，翻案并补齐。

## 一、guildskills 高版本有没有？—— 有（192完整，s9半实现）

四端查证（源码/表/jar常量池）：
| 端 | 有无 | 完整度 |
|---|---|---|
| BeiDou-Server 旧版 | 无 | 全库 grep guildskill/91000000=0 |
| BeiDou-Server_S10 | 无 | 同上 |
| **192 整合版** | **有，完整** | guildskills.frm表(5列) + Server.jar里 MapleGuildSkill/MapleGuild/GuildHandler 类族 + 3条DB SQL(SELECT/DELETE/INSERT) + activator字段 + gp/guildlevel + 真实技能模板体系(SkillFactory) |
| s9 | 有，半实现 | V1.11.34表已建(飞way success=1)，但 GuildSkillService 用 ConcurrentHashMap 缓存、KNOWN_SKILLS 是占位id、GP消耗/公会等级门槛/activator 全 TODO |

**192 比 s9 完整**：192 jar 常量池明文有 `SELECT * FROM guildskills WHERE guildid=?` / `DELETE...` / `INSERT INTO guildskills(...)`，MapleGuildSkill 有 activator 字段，MapleGuild 有 gp/guildlevel + purchaseSkill/activateSkill；s9 注释:28-36 自认这些都是 TODO/占位。

**为何暂缓接DB（诚实）**：192 的 Server.jar **加壳/混淆**（javap 解出乱序字节码+error），方法体无法逐行提取。s9 补齐需要：① 接 DAO（192的3条SQL可直接移植，已验证列一致）② 从客户端WZ取**真实技能id/maxLevel/reqGuildLevel/period**替换占位 ③ 补GP消耗+等级门槛 ④ GuildSkillInfo加activator+handler激活opcode。①是可做，但②③④缺客户端数据/192源码，**只做①会造出"数据落库但功能仍残缺"的假闭环**——按用户"不要残缺逻辑"，暂缓，列为"完成一个功能的独立任务"，需用户提供客户端公会技能WZ数据或197 TMS280源码本体。

## 二、宠物 act/tag —— 三端都有，当前端是唯一丢弃的

三端查证：
| 端 | act(0..9) | tag(bool) |
|---|---|---|
| **angel v83** | ✅ 原生消费：`CPet::OnAction@0x70476e` 读 act，`DoAction@0x7055e2` act<9改stance / act>=9表情动画层 | ✅ 原生消费：`CPet::OnNameChanged@0x704801` 读 tag，`MakeNameTag` 名牌显示开关 |
| **MinMS** | ✅ `PetLook::play_act` (cpp:337-356) + `PetData::get_command_act` (查 Pet/{id}.img/interact/{cmd}/act) | ❌ 连 handler 都未注册 |
| **高版本 S10服务端** | ✅ PacketCreator:4630 + PetChatHandler:43 硬校验 act 0..9 | ✅ changePetName `writeBool(hasPetNameTag)` |
| 当前端（修前） | ❌ `(void)act` 丢弃 | ❌ `(void)tag` 丢弃 |

### 已补齐（客户端 SHA `f2420f1a` 部署四处）
1. **tag 名牌开关**：`Char::rename_pet` 加 tag 参数 → `PetLook::set_name_tag`（PetLook 已有 has_name_tag/namelabel 基础设施）；`MapObjectHandlers.cpp` 改名 handler 把 `(void)tag` 改为传入。对齐 angel OnNameChanged / s9 hasPetNameTag 语义。
2. **act 表情/动作**：照 MinMS `PetLook::play_act` 三件套移植——PetLook 加 `act_anim/act_duration/act_elapsed/act_active` + `play_act`（查 `Pet/{id}.img/<act>`）+ draw/update_animation 优先播 act 播完回 stance；Char 加 `play_pet_act(index,act)` 转发；handler 把 `(void)act` 改为调用。
   - **诚实边界**：当前端 083 xy 包的 `Pet/{id}.img/interact/{n}` 结构与 MinMS 不同（只有 command/inc/prob/l0，无 MinMS 的 success/0/act 路径），故未照抄 MinMS 的 get_command_act（会取空）；改为 act 数字直查 `Pet/<id>.img/<act>` 节点，**有则播、无则静默保持 stance**——"有资源才播、不臆造映射"，与 angel act<9改stance语义等价的表现层。

## 三、编译/部署/验证
- 服务端本轮无改动（guildskills 暂缓）；客户端 build EXITCODE=0，SHA `f2420f1a`。
- 四处统一：live + build-mesomarket-verify-out + build-eight-issues + build-nxcache-perf。
- **未真机点测**，不宣称已修复。

## 四、真机复验
1. 宠物改名（带名字牌现金道具）→ 名牌显示/隐藏随 tag 变化
2. 宠物说话带 act → 对应表情/动作动画播放（若该宠物 WZ 有对应节点）
3. 无对应 act 节点时保持正常 stance（不崩、不乱码）

## 五、诚实边界
- guildskills 高版本192有完整实现但jar加壳无法提取源码；s9 补齐属"完成新功能"（需客户端公会技能WZ数据/197源码），非修缺口，本轮未做——要继续需用户提供真实技能数据。
- 宠物 act 的实际视觉依赖当前端 WZ 是否有 `<act>` 节点，未逐节点验证；tag 语义有三端铁证。
- 全部静态证据，真机未验。

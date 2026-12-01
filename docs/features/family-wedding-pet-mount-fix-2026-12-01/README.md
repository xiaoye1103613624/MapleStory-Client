# 家族/结婚/宠物/坐骑 缺口补验与修复（2026-12-01）

承接四系统审计。用户要求"有问题的都修复，不要残缺逻辑和资源"。本轮先补验再修，翻案多处"伪缺口"。

## 零、补验翻案（避免臆造）

| 原判"缺口" | 补验结论 | 证据 |
|---|---|---|
| 坐骑地图限制未实现 | ❌ **翻案：已完整实现** | 字段名是 `info/fieldLimit` 的 bit `0x200`=CANNOTUSEMOUNTS（FieldLimit.java:36），MapFactory.java:170 从WZ读入，MapleMap.java:2468-2471 进图(addPlayer)时 `CANNOTUSEMOUNTS.check && MONSTER_RIDING buff` → 取消骑乘下马。orange-wz实测 Map0 前80图中8张含0x200（mapid 200/667/1064/1065/1402/1604/1605/1608）。搜 mount 零命中是踩坑——字段名不叫 mount。**不新增实现，臆造反破坏原生一致性。** |
| 结婚0x8B双handler覆盖 | ⚠️ 覆盖是继承设计（旧版BeiDou也同），非s9引入；但宾客进度提示分支被吞=真逻辑丢失 | 见下修复 |
| guildskills未落库 | ❌ **翻案：migration 1.11.34 已执行成功、guildskills 表存在** | dbx实查 flyway_schema_history success=1、表5列齐全。真问题见下"暂缓" |

## 一、已修复（双端编译通过）

### 1. Guild 0x0D 改公会5段职衔（真缺口）
- 服务端 `GuildOperationHandler.java:198-209` case 0x0D 读 5×readString、要求 guildRank==1；客户端此前无发包、无UI入口。
- 客户端 `Net/Packets/GuildPackets.h` 新增 `GuildChangeRankTitlePacket`（0x0D + 5×string，严格对齐服务端读序）。
- UI 入口 `IO/UITypes/UIUserList.cpp` send_key 新增 'T' 键：仅 Guild 页签 + 会长(self_guild_rank()==1) 触发 `UIEnterString` 物理键盘输入 5 段（'|' 分隔），回调发包。**复用现有 UIEnterString，无新增按钮资源**（符合"不要残缺资源"）。

### 2. 结婚 0x8B 宾客进度提示丢失（真逻辑丢失）
- 两枚举同值 0x8B，数组注册后者覆盖前者（PacketProcessor.java:350-351），实际只 WeddingTalkMoreHandler 生效，WeddingTalkHandler 的 action==1 宾客 `OnWeddingProgress(false,0,0,2)` 分支永远走不到。
- 修法（选合并不拆 opcode——原生一/双 opcode 无一手证据，不盲拆）：`WeddingTalkMoreHandler.java` 合并两语义——读 action；宾客时 gridInsert + 祝福消息 + (action==1 时)补发被吞的进度提示；保留原 (true,0,0,3) 收尾。

## 二、暂缓（诚实：不硬塞残缺实现）

| 项 | 为何暂缓 | 补做前提 |
|---|---|---|
| guildskills 缓存接DB | 表已存在，但 GuildSkillService 本身是**半实现**：KNOWN_SKILLS 是占位技能id、GP消耗/公会等级门槛/activator 全 TODO（类注释:28-36）。仅接DB会造出"数据落库了但功能仍残缺"的假闭环 | 需先按197补齐真实技能模板/GP消耗/等级门槛，属完成一个新功能，非修缺口 |
| 宠物表情 act(0..9) / 改名 tag | 收包已有 `(void)act`/`(void)tag` 未消费，但当前端 PetLook 无 expression 系统，act 该映射到何种动画无原生一手证据；硬做=臆造 | 需真机观察 act 表现或 v83 客户端 IDB 反编译（本机无 v83 客户端 IDB） |

## 三、部署/验证
- 服务端 `mvn compile` EXIT=0；客户端 build EXITCODE=0，SHA `90ec7e57`。
- 四处统一：live + build-mesomarket-verify-out + build-eight-issues + build-nxcache-perf（防登录器回滚）。
- **未真机点测**，不宣称已修复。

## 四、真机复验
1. 公会会长在公会面板按 T → 输入"会长|副会长|精英|会员|见习" → 5段职衔更新（服务端落库）
2. 婚礼对话按键 → 宾客收到祝福消息 + 进度提示（两条都在）
3. 骑坐骑进 mapid 200/667/1064 等 → 自动下马（坐骑地图限制，本就实现，验证非回归）

## 五、诚实边界
全部源码/IDA/WZ/DB 静态证据，未真机发包/点测。guildskills 与宠物表情属"半实现/无一手证据"，按"不偏差不残缺"未硬做——要继续需用户确认补足完整功能（技能模板/真机act取证）。

# HEXA 矩阵完整交互交付（2026-11-30 18:48）

> 用户拍板：opcode 用 TMS282 原生号 0x0490/0271、核心状态落库。两端完整交互实现，源码级闭环；真机未验。
> 这是相对 HEXA-UI-DELIVERY.md（只读壳）的升级版——端点对点协议+交互已落地。

## 两端契约（2026-11-30 锁定，逐字节对齐，已 review）
- C→S 0x0490 HEXA_ACTION：int type + type0激活(coreId)/type1强化(coreId,levels,costs)/type2属性(coreId,s1,s2,s3)。
- S→C 0x0274 information：int skillCount + ×{int skillId,int level,byte enabled,byte disabled} + int statCount + ×{int preset,int coreId,int s1,int s2,int s3} + int fragments。
- S→C 0x0272 skill_update / 0x0273 stat_update / 0x0271 message(int type,int msgType,int coreId) / 0x0275 activate_result(byte)。
- 0x0277 erda 服务端保留号段未发、客户端未注册（对齐，无影响）。
- **review 证据**：服务端 HexaMatrixHandler.java:211-256 包构造 vs 客户端 HexaHandlers.cpp 读取，字段类型 int/int/byte/byte 与 int×5 逐项一致；opcode 0x0490 两端各1处、0x0271-0275 全表唯一。

## 服务端（BeiDou-Server_s9，mvn compile EXITCODE=0，6 class 已核验）
- 新建 7 文件：HexaMatrixConstants.java / HexaSkill.java / HexaStat.java / HexaDAO.java / HexaMatrixService.java / HexaMatrixHandler.java / V1.11.33__hexa.sql。
- 修改 5 文件：RecvOpcode.java:268(0x0490)、SendOpcode.java:465-470(6号)、PacketProcessor.java:311(注册)、PlayerLoggedinHandler.java:255-261(登录加载+容器同步+主动下发0x0274)、Character.java:422/424/8291(容器+存盘touch)。
- **迁移 SQL 已生成但未执行**：`gms-server/src/main/resources/db/migration/V1.11.33__hexa.sql`（hexaskills/hexastats 两表），按 skill 门禁17 不擅自执行 DDL。未执行期间 DAO best-effort WARN 降级不崩。

## 客户端（MapleStory-Client，隔离Rebuild EXITCODE=0，已部署）
- 新建 4 文件：Net/Packets/HexaPackets.h（C→S发包）、IO/UITypes/HexaState.h（单例状态）、Net/Handlers/HexaHandlers.{h,cpp}（5个S→C收包）。
- 修改：OutPacket.h:397(+HEXA_ACTION=0x0490)、PacketSwitch.cpp(enum+emplace+opcode_msg 三处)、UIHexaMatrix.{h,cpp}（只读→交互：按seq增量重建、点六边形槽选中、激活/强化发包、消息/结果状态反馈）、UIElement.h/UI.cpp(HEXAMATRIX类型，前轮)、FeatureRegistry.cpp(@hexa，前轮)、vcxproj(登记4新文件)。
- live exe `23a9c181a9c91ed6a7513636a7f215c498e7b1222c4a68152cae9c954e0cc9db`，18:48 部署 T+8s SHA 一致，备份 `_backup_hexainteract_20261130_184816\`。

## 用户必做（否则交互不生效）
1. **服务端打包+重启**：`cd /e/project/BeiDou-Server_s9 && mvn -pl gms-server -am clean package -DskipTests` → `gms-server/target/BeiDou.jar` → 重启服务。本次仅 mvn compile，jar 未打、运行服务未重启。
2. **执行迁移 SQL**（需先确认数据库通道）：V1.11.33__hexa.sql 建表；未执行则核心状态不落库（best-effort 降级）。
3. **真机点测**：@hexa 开窗→登录下发0x0274显示核心→点槽选中→激活/强化发包→回包状态反馈；6转技能伤害/效果（s9 VSkill 引擎未对齐）仍未验。

## 诚实边界
- 全部源码/编译级证据，未真机发包点测；type1强化/碎片简化为不增益不扣（满级30已赋予）。
- 6转技能实际伤害/buff/ForceAtom 依赖 s9 VSkill 效果框架，未对齐前不保证正确。
- 用户硬要求"功能完整性"已在**源码链路**闭环（协议/模型/DB/UI/交互全实现），但真机闭环需上述用户侧步骤 + 点测。

# 神秘徽章宝珠栏 · 官方 ArcEquip 全套接入实现记录（2026-12-02）

> 性质：代码实现 + 资源核实 + 两端编译验证。DDL 只生成不执行，测试数据由 lead 用 dbx 改。
> 真机：未验（无点测；本期只做源码/编译闭环）。
> 权威文档：同目录 PLAN-ARCANE.md（389 行取证）、RESEARCH-PLAN.md。

## 1. 根因 → 修复行号清单

### 客户端（E:\project\MapleStory-Client）
| 根因（原 file:line） | 缺口 | 修复落点 |
| --- | --- | --- |
| UIMysticBadge.h:13-14 "不画锁不弹提示" | 无门槛/锁/进度/按钮语义 | 注释改为 PLAN-ARCANE 全套接入说明；新增成员（box/disablebox/guage×3/Text gate_text/unlock_mask/level_gate/progress/Buttons::BtEnchant）与方法（load_arcaneforce_nodes/refresh_mystic_state/slot_unlocked/show_gate_hint） |
| UIMysticBadge.cpp:36-49 只加载 backgrnd | 缺 box/disablebox/guage/button:enchant | 构造函数增载 ArcEquip 节点（#ifdef USE_NX，缺件 diag_once 降级）；新增 load_arcaneforce_nodes 实现 |
| UIMysticBadge.cpp:54-66 draw 只画背景+图标 | 缺锁槽/解锁槽/文案/进度/按钮绘制 | draw 每帧 refresh_mystic_state；按 level_ok+slot_unlocked 画 disablebox/box；gate_text「200级可解锁」；guage 三帧；draw_buttons |
| UIMysticBadge.cpp:139-175 send_cursor | 锁槽空槽点击无提示 | 空槽锁定时 pressed → show_gate_hint；已穿戴卸下始终允许（零回归） |
| UIMysticBadge.cpp:243-249 send_icon | 锁槽可穿戴 | 锁槽拒绝 drop_on_equips + 提示，返回 false |
| UIMysticBadge.cpp:269-275 button_pressed | 只处理 buttonid 0 | 增 BtEnchant 分支：找第一个未解锁槽 → ForceActionPacket::unlockMysticSlot(slot) + queryMystic |
| EquipSlot.cpp:215 仅 Mb→MYSTIC1 | MYSTIC2-6 无 islot | 补 Mb2..Mb6 → MYSTIC2..6；其余仍 NONE 走号段兜底（资源 info 无 islot，setindent README:34） |
| UIEquipInventory.cpp:458-461 toggle 无门控 | <200 可展开 | 增 200 级门（服务端 0x3781 gate 为准，0=关闭）；不足则聊天栏 YELLOW 提示 + 返回 DISABLED 不展开 |
| Net/Packets/ForcePackets.h:20-47 | 无解锁包 | 加 queryMystic(mode3)/unlockMysticSlot(slot→mode=slot+3) |
| UIForceState.h:20-26 4 int | 无解锁态字段 | ForceInfo 加 mysticUnlockMask/mysticLevelGate（旧服务端缺席保持默认） |
| ForceHandlers.cpp:15-35 读 16B + DBG 日志 | 不读新字段、残留 DBG | 按 available≥24 读 6 int / ≥16 读 4 int 兼容；删 DBG-FORCE 日志 |
| 底板路径矛盾（h:4-5 UIWindow vs cpp:27 window4） | 实现前须核实 | cpp 实际走 UiAssetResolve::window4("MysticBadge")，本次沿用实际生效路径未改（0 回归）；官方 ArcEquip 节点另从 UIArcaneForce.img 读取，二者独立 |

### 服务端（E:\project\BeiDou-Server_s9）
| 根因（原 file:line） | 缺口 | 修复落点 |
| --- | --- | --- |
| ArcaneForceService.java:19-23 DB load/save TODO | 无持久化 | 新增 ArcaneForceDAO.java（best-effort，仿 HexaDAO；单表 UPSERT character_force 7 列）；Service 加 load/save（幂等 LOADED 守卫）；levelUpForce 加 load+save（数值逻辑不变） |
| ArcaneForceService.java:113-125 无门槛 | 无 200 级/解锁 | 加 MYSTIC_UNLOCK_MASK/PROGRESS/LEVEL_GATE 缓存 + meetsLevelGate/unlockSlot（Character.getLevel 二次校验）/advanceProgress/isSlotUnlocked/getUnlockMask 等 |
| ForceHandler.java:52-75 只 mode 0/1/2 | 无解锁协议 | 扩 mode3（查询）、mode4..9（解锁槽1..6）；回包 infoPacket 由 4 int 扩为 6 int（前 4 顺序不动，旧客户端忽略多余字节） |
| ArcaneForceProvider.java:28-40 provide 空 | 地图门槛未接 | 加 canEnterMap(cid, requiredForce) + isMysticSlotUnlocked 显式入口（不改 provide/List.of，零回归） |
| PlayerLoggedinHandler.java:258-267 HEXA 装载后 | 无 force load | 追加 ArcaneForceService.load(player.getId())（best-effort try-catch，表未建不影响登录） |
| V1.11.33__arcane_force.sql:15-20 无 level | 缺列 | 新建 V1.11.41__arcane_force_level.sql（ADD COLUMN arcaneLevel/authenticLevel/mysticUnlockMask/mysticProgress/mysticLevelGate） |

## 2. 资源 probe
- orange-wz MCP 本会话未暴露工具表（ops_discover_tools 无匹配），无法独立重跑；依据 PLAN-ARCANE §3.1 已完成的 orange-wz 取证（192 源 + 本端 live 逐节点，box 48×84 / disablebox / guage / button:enchant 四态真像素 SHA 已验证）。
- 文件系统旁证：E:\MXD\BeiDou-Client-xy\Data\UI\ 下 UIArcaneForce.img、UIAuthenticForce.img、UIWindow4.img 均存在（glob 实测）。节点已全量入库且真像素，本轮不导入、不跨 key 复制（AGENTS.md §3.1 无需触发）。

## 3. DDL / DML
- 路径：E:\project\BeiDou-Server_s9\gms-server\src\main\resources\db\migration\V1.11.41__arcane_force_level.sql
- 版本：原定 V1.11.40 与 V1.11.40__guildskills_activator.sql 冲突（Flyway 重复版本号会启动失败），已改 V1.11.41（ls 确认末位占用到 1.11.40）。
- 执行：本 Agent 未执行任何 DDL/DML；由 Flyway 随部署执行，测试数据 lead 用 dbx 改。

## 4. 编译证据
- 服务端：mvn -pl gms-server -am compile → MVN_EXIT=0。class mtime（00:34:31~00:34:36）全部新于源码 mtime（00:31~00:33）：ArcaneForceService.class/ArcaneForceDAO.class/ForceHandler.class/ArcaneForceProvider.class/PlayerLoggedinHandler.class。
- 客户端：独立 OutDir 全量编译首轮发现并修复 3 处 Texture::draw(float) 签名错误（→ DrawArgument(position, alpha)）；因外部并发会话正半改 UILoginNotice.cpp（非本任务文件，mtime 00:37→00:46 持续跳），按 lead 指示不碰它、不反复全量重编，改用 cl.exe /c 单文件编译我改的 4 个 cpp：UIMysticBadge.cpp / UIEquipInventory.cpp / EquipSlot.cpp / ForceHandlers.cpp 全部 EXIT=0、error C=0、obj mtime 00:47:36~00:47:39 新于源码。工具脚本 tools/_compile_arcane_files_20261202.bat、输出 build-arcane-single-obj/。

## 5. 协议兼容（零回归）
- C→S 0x3780：mode 0/1/2 载荷不变（仅 int mode）；新增 3（查询）/4..9（解锁槽1..6）。
- S→C 0x3781：原 4 int 顺序不变，追加 2 int（unlockMask/levelGate）。客户端 handler 按 available 分支：≥24 读 6、≥16 读 4（兼容旧服务端）；旧 4-int 客户端忽略新增 8B。
- 普通装备槽、UIForce 面板、其它 Force 系统：未改动（git diff --stat 仅 7 客户端文件 + 5 服务端文件 + 1 DDL）。
- 门控只拦穿戴/展开，不拦卸下（红线：防误伤已穿戴 70-75 老角色）。

## 6. 诚实边界
- 真机未验：UI 呈现/点击/发包/解锁/穿戴/门槛拦截/DB 持久化均未点测。
- 资源 MCP 本会话未独立重跑（工具表未暴露），节点完整性依据 PLAN §3.1 历史取证。
- 全局链接未做：UILoginNotice.cpp 由外部并发会话改动中，全局链接由 lead 待其稳定后执行。
- live SHA 未核对、未部署、未 git commit。

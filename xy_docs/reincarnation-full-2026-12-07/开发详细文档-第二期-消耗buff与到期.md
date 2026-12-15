# 轮回碑石第二期 — 消耗品 buff 化 + 到期自动回收（2026-12-11）

## 0. 用户拍板（2026-12-11 09:43）
- **A**：补到期自动回收（道具/装备到期、消耗品用尽时立即回收技能，堵"不下线一直用"）
- **B**：消耗品轮回做**玩家 buff**：图标=消耗道具图标、持续时间=药品效果时间、时间到走过期逻辑
- **C**：地图唯一（同图仅一只轮回 mob），**没有共享/不共享概念**，**不增加掉落爆率**

## 1. 高版本语义纠正（证据）
- 192 技能 80011261 desc（String.wz/Skill.img.xml:52405-52409）："把含有古代异星力量的巨型石板召唤在角色位置上。被召唤的巨型碑石能在召唤期间**大幅增加地图上的怪物最大数量及重生率**。冷却时间：20分钟。"
- 192 `server.properties:252-253` 注释（UTF-8 修复解码）："#轮回刷**新**时间减少率 / world.skill.80011261=0.2" —— 是**刷新时间减少率（刷怪速度）**，不是爆率。上轮我误读成"全服爆率"是错的，已纠正。
- 结论：高版本轮回 = **单地图内怪物最大数量 + 重生率提升**（俗称"刷怪加成"），**与掉落爆率无关**。用户理解正确。
- 2026-12-15 纠正：此前写"配置项在 192 jar 中声明未被代码引用，属残留"是**错的**。实测 `Server.jar` 字节码：`configs.ServerConfig.WORLD_SKILL_80011261` 是 `double` 字段，且被 `server.maps.MapleMap.class` 引用（`world.skill` 相关字段引用共 11 处，MapleMap 占 1 处）→ 轮回确实参与刷怪逻辑。但 192 的 MapleMap.class 用老字节码，JDK21 javap 反编译崩溃（`visitArrayType` NPE），本地无可用反编译器，**无法确证公式是"人数基础上×2"还是"原始数量×2"**。配置值 0.2 更像"刷新时间减少率"（与注释一致）而非数量倍数；desc 说"最大数量+重生率"两者都加。当前 s9 实现是 `Math.max(人数基数, 生成点数)×2`（轮回期间人数加成被吃掉，固定 2 倍生成点）。此差异待用户定夺，不臆造高版本公式。

## 2. 现状与目标流程

### 现状（行号级）
- 装备授予/回收：`InventoryManipulator.java:792/894/986` → `ReincarnationSupport.onEquipped/onUnequipped:93-105` → `syncSkill:223-257`（动态刷新有，上轮已确认）
- 到期缺口：`syncSkill:226 hasAccess` 只在穿脱/登录检查；道具 expiration 不触发 syncSkill → 到期后技能残留（真实缺口 A）
- 消耗品：`UseItemHandler.java:60-66` → `tryActivateConsume:465-487` → `map.setDbg` + `removeById`；**无 buff 包**（缺口 B）
- 地图唯一：`MapleMap.java:3515 isDbgActive && owner != chr.id → 拒绝`；`:3545 1小时过期`；`:2808 施放者离图结束`。已满足 C（无爆率逻辑：grep 确认 setDbg 不碰 drop 率）

### 目标流程
1. 消耗品 2430023 右击 → `tryActivateConsume` → `map.setDbg`（地图唯一召唤 mob）+ `removeById` 扣道具 + **发玩家 buff**（图标=-2430023，时长=药品效果时间，默认 1 小时）
2. buff 到期 → 客户端自动消失；服务端用同一 duration 的 `TimerManager.schedule` 在到期时触发该地图 `deactivate`（若该 mob 是此玩家召唤的）+ 检查玩家是否还持有权限 → `syncSkill` 回收
3. 装备到期（expiration 到点）→ 定时扫描/背包变更触发 `syncSkill` → 无权限回收技能
4. 地图唯一保持：同图仅一个 mob；他人占用拒绝；本人可重置续时（现有语义保留）
5. **不增加掉落爆率**：setDbg 只调 `getNumShouldSpawn`/`shouldForceSpawn`，不动 drop

## 3. 修改点
### 服务端（BeiDou-Server_s9）
- S1 `ReincarnationSupport.tryActivateConsume`：成功后发 `PacketCreator.giveBuff(-2430023, durationMs, statups)`；statups 用占位（如 BuffStat.WATK=0，对齐 StatEffect.java:1417 范式）
- S2 `ReincarnationSupport`：新增 `scheduleExpireCheck(chr, durationMs)`：到期时若 `!hasReincarnationAccess(chr)` → syncSkill(REVOKED)；若该玩家是地图 owner → `map.deactivateReincarnation()`（仅当 mob 仍存活且 owner 匹配）
- S3 装备到期回收：在 `Character` 定时/背包相关路径加钩子复杂度高，改用轻量方案：`syncSkill` 的 `hasAccess` 判断加 `expiration > now` 检查（`haveItemWithId` 拿到的 Item 有 expiration），并在玩家心跳/自动保存任务里周期调用 `ReincarnationSupport.refresh(chr)`（低频，如每 60s 对在线玩家）；到期即回收
- S4 duration 常量：复用 `MapleMap.REINCARNATION_DURATION_MS=1小时`（与 mob 自带 removeAfter=3600 一致）；药品效果时间取同值

### 客户端
- 无需改代码：`UIBuffList.cpp:58-63` 已支持 buffid<0 → `ItemData::get(-buffid).get_icon(true)`（消耗品图标），`:434/479` 有 add/erase 处理。`BuffIcon.img` 缺口时仍走道具图标兜底。
- 资源：道具 2430023 图标已导入 `Data/Item/Consume/0243.img/02430023/info/icon`（前几轮），buff 图标直接复用，无需新增。

### 不改
- 爆率/掉落：零改动
- 组队：保持"地图唯一 + 单人 owner 可重置"

## 4. 验证门禁
- 服务端 build isSuccess；javap 确认 giveBuff(-2430023) 与 expire timer 在 live classes
- 真机：右击消耗品 → buff 图标（石碑）+ 倒计时出现；1 小时后 buff 消失、地图 mob 消失；到期不下线技能被回收；同图第二人使用被拒；掉落率无变化

## 6. 实施记录（2026-12-11 09:48 完成）
- S1 消耗品 buff：tryActivateConsume 成功后 `PacketCreator.giveBuff(-2430023, 1小时, [WATK=0])`；客户端 UIBuffList.cpp:58-63 负 itemid → 石碑道具图标 + 倒计时。时长复用 `MapleMap.getReincarnationDurationMs()`（1小时，与 mob 到期同源）。
- S2 到期回收：消耗品发 buff 时并行 `TimerManager.schedule(durationMs)` 到期查权限；新增 `ReincarnationSupport.refresh(chr)` 挂 `CharacterAutosaverTask`（周期），只在"无权限仍有技能"时 `syncSkill(REVOKED)`。堵住"到期不下线一直能用"。
- S3 C 不变：setDbg 地图唯一（owner 拒绝/本人重置/1小时 expire/离图结束）、不碰掉落爆率。
- 代码：ReincarnationSupport.java 新增 import BuffStat/TimerManager/Collections/Pair、refresh 方法、tryActivateConsume 发 buff+schedule；MapleMap.java 暴露 getReincarnationDurationMs；CharacterAutosaverTask.java 加 refresh 调用。
- 验证：openidea build isSuccess（仅既有 Equip.java Lombok warning）；javap 确认 live classes（mtime 09:48）含 giveBuff 调用/TimerManager.schedule/refresh/autosaver 调用；重启 8484（PID 39080）。
- 提交：s9 `a550977394`。

## 5. 回滚
- git diff 可回退；buff/定时器不影响其它系统

## 7. 真机复验（待用户）
- 右击消耗品 2430023 → 顶部出现石碑图标 buff + 1 小时倒计时；地图召唤轮回碑石 mob（地图唯一）。
- 1 小时后 buff 消失、mob 消失；若期间卸下装备/消耗品用尽，技能栏轮回技能即时消失（check autosaver 周期最长 5 分钟）。
- 同图第二人施放被拒；全程掉落率无变化。

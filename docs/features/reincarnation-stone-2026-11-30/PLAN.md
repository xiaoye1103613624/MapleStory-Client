# 轮回石碑（2430023）完整闭环 — s9 服务端自拟实现（2026-11-30）

> 状态：**Plan 阶段，用户已拍板"做、完整闭环、可改服务端、改完写库给角色1加道具"；先证据后实现。**
> 关键定性：高版本只有功能描述文本、无一行可抄代码——这是"照 desc 自拟实现"，不是移植。
> 证据：子代理 reincarn-stone-highver（资源文本）+ mob-respawn-server-base（服务端 API）+ lead 实时查库。

---

## 0. 功能语义（唯一权威：S9/xy String/Consume.img:2430023 desc）

> "使用后将在当前地图召唤'轮回'，召唤期间该地图怪物刷新数量与速度大幅提升。同一地图同一时刻只能存在一个轮回，部分特殊地图无法使用。"

四条语义 → 实现映射：
| desc 语义 | 实现落点 |
|---|---|
| 召唤"轮回" | 地图级轮回状态标记 + 全图提示 + 地图环境光效/特效包（客户端可见存在感） |
| 刷怪数量与速度大幅提升 | 定时器内 `instanceMapForceRespawn()`（强制补满，忽略 mobTime）+ 提高补刷频率 |
| 同一地图同一时刻只能一个 | 地图级 `AtomicBoolean reincarnActive` 标记，重复使用提示并拒绝 |
| 部分特殊地图无法使用 | `map.isTown()` 或 id 白名单拒绝（城镇/安全图禁用） |

---

## 1. 证据（行号级）

- 资源：`String/Consume.img/2430023` name/desc 存在；`2637235`=轮回核心宝石；`Item/Consume/0243.img` 无 2430023 图标节点（图标缺席）。
- 服务端 grep 2430023|轮回 = 0（1399 文件全扫）；UseItemHandler.java:45-115 无特判；ItemId.java 无常量。
- 刷怪 API：`MapleMap.java:3700-3720 instanceMapForceRespawn()`（忽略冷却补满）、`:3678-3698 instanceMapRespawn()`、`:3467 isTown()`、`:1881-1900 spawnMonsterOnGroundBelow()`。
- 定时器：`TimerManager.java:91 register(Runnable, repeatTime[, delay])`、`:115 cancel`。
- 道具触发范例：`UseSummonBagHandler.java:40-61`（use 道具→生成怪）。
- 客户端 spawn 包对齐：`PacketSwitch.cpp:142 SPAWN_MOB=236` = s9 `SendOpcode.SPAWN_MONSTER(0xEC)`；handler 按 s9 格式解析（MapObjectHandlers.cpp:41-55）。
- 写库目标：`beidou.inventoryitems`（characterid=1=Admin, type=2 USE, inventorytype=2, position 空位, quantity, flag=0, expiration=-1, petid=-1）；dbx 连接 `75c9875d...`（用户已明确授权 INSERT）。

---

## 2. 服务端实现（一次性）

### T1 常量
- `ItemId.java` 加 `public static final int REINCARNATION_STONE = 2430023;`（放 Wedding ring 段后，独立注释段）。

### T2 地图级轮回状态（MapleMap.java）
- 字段：`private final AtomicBoolean reincarnActive = new AtomicBoolean(false);`、`private volatile ScheduledFuture<?> reincarnTask;`、`private static final long REINCARN_DURATION_MS`/`REINCARN_TICK_MS`（走 GameConfig 可选，先常量）。
- 方法：
  - `boolean activateReincarnation()`：若 `isTown()`/特殊图 → 返回 false（禁用）；若 `!reincarnActive.compareAndSet(false,true)` → 返回 false（每图一个）；否则启动 `TimerManager.register(this::instanceMapForceRespawn, REINCARN_TICK_MS, 0)`，存 task，`broadcastMessage(serverNotice(...))` 提示"轮回降临，怪物刷新大幅提升"，并在 duration 后 cancel + 复位标记 + 提示消失。
  - `boolean isReincarnActive()`、`void deactivateReincarnation()`。
- 特殊图禁用：`isTown()` 为真，或 id 在禁列表（安全/活动图，先 isTown + 少量 id）。

### T3 道具使用分支（UseItemHandler.java）
- 在 :58-99 特判链加：
  ```java
  else if (itemId == ItemId.REINCARNATION_STONE) {
      if (!chr.getMap().activateReincarnation()) {
          chr.dropMessage(5, "当前地图无法使用轮回石碑（城镇/特殊图，或本图已有轮回）");
          c.sendPacket(PacketCreator.enableActions());
          return; // 不消耗道具
      }
      remove(c, slot); // 成功才消耗
      return;
  }
  ```
- 复用 USE_ITEM opcode（0x48），无需新增协议。

### T4 客户端可见性（不改动客户端代码）
- "轮回"存在感 = 全图 `broadcastMessage(PacketCreator.serverNotice(...))` 提示 + 地图刷怪激增（玩家直接看到怪物成批出现）。真正召唤物实体需新 mob id + 资源（live 无图标/模型），**本版用"提示+刷怪激增"表现召唤语义**，不发明 mob 资源。
- 图标：live 无 2430023 图标节点——道具在背包显示为默认/占位图标（客户端 ItemData 对缺图标有兜底），不影响使用。补图标属资源项，列为可选（需图标来源）。

### T5 写库（用户授权 INSERT）
- 目标：characterid=1（Admin），type=2，inventorytype=2，itemid=2430023，quantity=1，position=USE 背包空位，flag=0，expiration=-1，petid=-1，owner=''。
- 先 SELECT 角色1 USE 背包 position 占用来找空位（itemid>0 && inventorytype=2 的 position 集合），取最小空位（1..）。
- INSERT 后 SELECT 回读验证；**服务端需重载背包**（角色1在线时重启服务端或换线加载才生效）。

---

## 3. 验证门禁
- mvn 编译 0 error。
- INSERT 后查库：角色1 USE 背包有 2430023 ×1。
- 真机：角色1进非城镇图使用轮回石碑 → 道具消耗、全图提示"轮回降临"、怪物成批快速刷新、持续 duration 后停止；城镇图使用被拒（提示、不消耗）；同图重复使用被拒。
- 配置兜底：duration/tick 先常量（可后续挪 GameConfig）。

## 4. 风险与回滚
- 服务端改动：4 文件（ItemId/MapleMap/UseItemHandler + 可能 GameConfig），git diff 可回退。
- 写库：INSERT 一条 inventoryitems 记录，DELETE 该行即可回滚（记录 inventoryitemid）。
- 客户端无需改动/无需重新部署 exe（spawn 包已支持）。
- 真机未验：全部为源码/资源证据，使用前不宣称已闭环。

## 5. 待确认（已拍板，无阻塞）
用户已确认：做完整闭环、可改服务端、改完写库给角色1。按此执行。

---

## 6. 实施记录（2026-11-30 18:25）

### 已改（服务端 3 文件 + 文档）
1. `ItemId.java`：新增 `REINCARNATION_STONE = 2430023`（Wedding ring 段后）。
2. `MapleMap.java`：加 `AtomicBoolean reincarnActive` + `ScheduledFuture reincarnTask` + 常量（持续 120s、tick 2s）；`activateReincarnation()`（城镇/禁图拒绝、每图一个 CAS、立即 `instanceMapForceRespawn()` + 定时高频补刷 + 全图 serverNotice 提示 + 到期 `TimerManager.schedule` 一次性结束）、`deactivateReincarnation()`、`isReincarnActive()`、`isReincarnForbiddenMap()`。
3. `UseItemHandler.java`：加 `itemId == REINCARNATION_STONE` 特判（不可用提示且不消耗，成功才 remove）。
4. 产物：本 PLAN.md。

### 编译
- `mvn -q -pl gms-server -am compile -DskipTests` → EXIT=0，`ItemId.class` mtime 18:23 更新。

### 写库（用户明确授权 INSERT）
- 目标角色1=Admin（characters.id=1）；USE 背包空位 position=4。
- `INSERT INTO inventoryitems (type=2, characterid=1, itemid=2430023, inventorytype=2, position=4, quantity=1, flag=0, expiration=-1, petid=-1, ...)` → 1 row affected。
- 回读验证：`inventoryitemid=62388, characterid=1, itemid=2430023, position=4, quantity=1` ✓（回滚：DELETE FROM inventoryitems WHERE inventoryitemid=62388）。

### 部署状态（诚实）
- 实时查：游戏服务端**当前未运行**（8484 无监听、无 `org.gms.ServerApplication` 进程），所以无需重启；改动已编译进 `gms-server/target/classes`，**下次启动服务端即生效**。
- 本轮**未启动服务端**（启动是运维操作，可能与其他会话冲突，用户也未要求）；未改客户端 exe（spawn 包已支持，无需重新部署）。

### 真机复验（待用户，未验不宣称闭环）
1. 启动服务端后，角色1 USE 背包 position=4 应见轮回石碑（名称从 String/Consume.img:2430023 读取；图标节点 live 缺席，可能显示占位/默认图标——这是已知资源缺口）。
2. 在非城镇图使用 → 道具消耗、全图提示"轮回降临"、怪物成批快速刷新；2 分钟后提示"轮回消散"、刷怪恢复。
3. 城镇图/自由市场使用 → 提示不可用、道具不消耗。
4. 同图重复使用 → 提示"已有轮回"、道具不消耗。

### 已知边界（如实）
- **图标缺席**：live `Item/Consume/0243.img` 无 2430023 图标节点，背包可能显示占位；补图标需走 orange-wz 且需图标来源，本轮未做（属资源项，非逻辑闭环阻塞）。
- **"召唤物轮回"**用"全图提示 + 刷怪激增"表现，非独立怪物实体（live 无对应 mob 模型资源，不发明 mob id）。
- 持续时长/频率先常量（120s/2s），未挪 GameConfig（可后续配置化）。
- 全部为源码/编译/写库证据，**未启动服务端、未真机使用道具**；真机未验前不宣称闭环。

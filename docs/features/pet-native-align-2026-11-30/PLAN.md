# 宠物行为原生对齐 — 一次性完整 Plan（2026-11-30）

> 状态（2026-11-30 08:30）：**用户确认 T1–T5，已一次性实现 + 编译 + 部署，真机待验。**
> 部署 SHA `b5ff4b17deea3d7469809b455da9c50c`（核对一致）；备份 `MapleStory.exe.bak-before-pet-20261130`。
> 触发：用户反馈"宠物移动动画腿部频率很快"，要求检查宠物代码实现是否还有其他与原生不一致，并核对宠物装备包前置不可用槽位逻辑。
> 对照基准：MinMS 完整源码（`/e/project/MinMS/src/client/Character/Look/PetLook.cpp/.h`）+ Angel 083 注释；口径沿用 "s9 协议优先，原生语义对照"。

---

## 0. 结论先行

用户说的"腿频快"**不是帧延迟问题，是 stancebyte 映射整体错位 + 每帧 MOVE/STAND 翻转 reset 的双重 bug**。逐条对照 MinMS 后，共发现 **8 个确定性原生不一致**，其中 3 个直接导致腿频/朝向/状态错乱，2 个是物理跟随偏差，3 个是能力缺失。一次性全改。

---

## 1. 缺口清单（逐条行号级，原生对照）

### G1【致命】stancebyvalue 映射错位（腿频/状态全错的根）
- 当前 [PetLook.h:45-50](../../Character/Look/PetLook.h#L45-L50)：`valueh = value/2`，直接 `static_cast<Stance>`。value=2→1=STAND（应 MOVE）、value=4→2=JUMP（应 STAND）……整体错位。
- 原生 MinMS [PetLook.h:57-72](../../../../MinMS/src/client/Character/Look/PetLook.h#L57-L72)：`base = value & ~1`，switch `2→MOVE,4→STAND,6→JUMP,8→ALERT,10→PRONE,12→FLY,14/16→HANG`。注释明说"MOVE=0 枚举让 STAND 下行成 2/3，Angel 读成 walk，远端宠物看着一直在跑"。
- 影响：服务端下发的 stancebyte 全被解析错 → 宠物该站时跑、该走时跳，叠加 reset 就是"腿频很快"。

### G2【致命】flip 朝向相反（远端宠物镜像）
- 当前 [PetLook.cpp:176](../../Character/Look/PetLook.cpp#L176)：`flip = stancebyte % 2 == 1`（奇=左）。
- 原生 MinMS [PetLook.cpp:619-625](../../../../MinMS/src/client/Character/Look/PetLook.cpp#L619-L625)：`flip = (stancebyte % 2) == 0`（偶=左），注释"旧 odd=flip 把每只远端宠物镜像了"。
- 影响：所有宠物朝向左右颠倒。

### G3【致命】PET_LEASH=50 太窄 → 每帧 MOVE/STAND 翻转 reset
- 当前 [PetLook.cpp:90-109](../../Character/Look/PetLook.cpp#L90-L109)：阈值 ±50，`set_stance` 每次切换 `animation.reset()`（[:170]），短步每 tick 跨越阈值 → 动画不断 reset 回 stride 帧。
- 原生 MinMS [PetLook.cpp:371-373](../../../../MinMS/src/client/Character/Look/PetLook.cpp#L371-L373)：`PET_LEASH=80`，注释"Wider than 50 so a short step does not flip MOVE/STAND every tick (that reset the move clip back to the stride frame)"。
- 与 G1 叠加就是用户看到的"腿频快/卡在跑步姿势"。

### G4【中】动画步进无速度缩放
- 当前 [PetLook.cpp:156](../../Character/Look/PetLook.cpp#L156)：`animations[stance].update()` 固定 TIMESTEP=8ms。
- 原生 MinMS [PetLook.cpp:301-334](../../../../MinMS/src/client/Character/Look/PetLook.cpp#L301-L334)：MOVE/FLY 按 `|hspeed|/0.9` 缩放步进、下限 3ms，STAND 保持 WZ delay。
- 影响：宠物跑动节律不随速度变化。

### G5【中】跟随物理缺 cap/hold，hspeed 不归零
- 当前 [PetLook.cpp:75-76](../../Character/Look/PetLook.cpp#L75-L76)：`PETWALKFORCE=0.35`（无上限），`PETFLYFORCE=0.2`；STAND 分支（:106）只清 hforce，**不清 hspeed**。
- 原生 MinMS [PetLook.cpp:360-433](../../../../MinMS/src/client/Character/Look/PetLook.cpp#L360-L433)：`PET_DRAG=0.15/PET_CRAWL=0.32/PET_CHASE_RATIO=0.45`，追速按主人速度 cap，STAND 时 `hspeed=0`（:428，注释"残留 hspeed 让 STAND 仍广播 run 速度"）。
- 影响：宠物追到与玩家同速、站着还在滑行/广播错误速度。

### G6【中】WARP_DIST=150 太早瞬移
- 当前 [PetLook.cpp:84](../../Character/Look/PetLook.cpp#L84)：distance>150 直接 set_position。
- 原生 MinMS `PET_WARP_DIST=280`（:370，注释"Angel outer follow box ±300×±200"）。
- 影响：稍远就瞬移，不自然。

### G7【能力缺失】attribute/OWNER_SPEED/excluded/hungry/name_tag/chat_balloon
- 当前 PetLook 只有 itemid/name/uniqueid/stance/flip/animations（[PetLook.h:73-83](../../Character/Look/PetLook.h#L73-L83)），构造第 6 参 fhid **未使用**。
- 原生 MinMS [PetLook.h:74-81](../../../../MinMS/src/client/Character/Look/PetLook.h#L74-L81) 有 attribute（petspeed 任务 OWNER_SPEED）、excluded（拾取排除列表，按名字排序）、has_name_tag/has_chat_balloon（spawn 包下发）、hungry（饱食度→stand0 动画）。
- 影响：petspeed 任务不生效、排除列表无效、名牌/气泡开关不可配、饿了的待机动画没有。

### G8【宠物装备包前置槽位】存在但需核对完整性
- 当前 [UIEquipInventory.cpp:924-938](../../IO/UITypes/UIEquipInventory.cpp#L924-L938) `pet_slot_available()`：当前页无宠物 → 该页所有宠物格不可用（转粉）；[:940-964](../../IO/UITypes/UIEquipInventory.cpp#L940-L964) `slot_available()` 有 TAMEDMOB（骑兽技能）/SADDLE（需装骑兽）/SHIELD（双手武器）前置。
- [PetBodyPart.h:40-50](../../Character/Look/PetBodyPart.h#L40-L50) `is_pet_bodypart`：BP21-48 + 133（cash 拾取袋），TAB 表（:18-20）剔除 BP33（角色口袋）。
- 对照 MinMS：前置不可用槽位逻辑**存在且方向正确**（无宠物转粉、骑兽/鞍子依赖），但需确认一个点的原生语义：宠物装备页的槽位是否也应受"该宠物是否召唤"约束——当前按 tab 对应宠物判定（:937），符合 Angel CUIPetEquip 的 dword 判定。此项**基本对齐，无致命差异**，列为核对项而非必改。

---

## 2. 任务分解（ordered，全部本轮一次性完成）

### T1 — 修正 stance 映射与朝向（G1/G2）
- `PetLook.h stancebyvalue` 改为 MinMS 的 `value & ~1` switch 表。
- `PetLook.cpp set_stance(uint8_t)` flip 改为 `stancebyte % 2 == 0`。

### T2 — 跟随物理与动画原生化（G3/G4/G5/G6）
- leash 50→80、warp 150→280。
- 新增 `update_animation()`：MOVE/FLY 按 hspeed 缩放步进（下限 3ms），STAND 保持 WZ delay。
- 追速按主人 hspeed cap（0.45 比例 + crawl 下限），STAND 清 hspeed，FLASH force 调 0.15/0.12。
- Char.cpp 调 `pet.update(physics, get_position(), get_phobj().hspeed)` 传主人真实 hspeed（当前只传 pos，缺速度）。

### T3 — 能力补齐（G7，按价值取舍）
- 优先：attribute(OWNER_SPEED) + hungry stand0 + has_name_tag/has_chat_balloon（这些影响可见行为）。
- excluded（拾取排除列表）若服务端包已下发则接；否则预留。
- 构造签名扩展需同步 add_pet 调用点（LoginParser/CashShopParser/MapObjectHandlers）。

### T4 — 宠物装备包前置槽位核对（G8）
- 只核对、不大改：确认 pet_slot_available/slot_available/PetBodyPart 与 Angel 语义一致，补缺失的前置（若有）。

### T5 — 验证门禁
- 编译 0 error。
- 真机：宠物不再"腿频快/卡跑步姿势"、朝向正确、跟随自然不瞬移、有 petspeed 的宠物跟速、装备页无宠物转粉、骑兽/鞍子前置正确。
- 部署前实时核对 live SHA；部署后复验。

---

## 3. 涉及文件预估
- `Character/Look/PetLook.h/.cpp`（核心）
- `Character/Char.cpp/.h`（update 传 hspeed、add_pet 签名）
- `Character/Player.cpp`（petstance 上报，核对与 stance 映射一致）
- `Net/Handlers/MapObjectHandlers.cpp`、`LoginParser.cpp`、`CashShopParser.cpp`（add_pet/attribute 来源）
- `IO/UITypes/UIEquipInventory.cpp`（G8 核对/补缺）

## 4. 风险与回滚
- stance 映射改变会影响所有远端宠物显示（含玩家自己和他人），必须真机对照。
- 若 attribute 服务端包未提供，T3 相关字段用默认值，不影响 T1/T2 主修复。
- 回滚：本次改动为未提交工作区，按 git diff 逐文件回退；当前 HEAD 见执行时。

## 5. 待用户确认
1. 是否按 T1–T5 一次性实现（含 T3 能力补齐）？
2. T3 若服务端包无 attribute/excluded 字段，是否接受"预留接口 + 默认值"（不阻塞主修复）？
3. 是否授权部署 + 真机验证？

## 6. 实施记录（2026-11-30 08:30，已编译部署）

用户确认 T1–T5 全部。实施如下：

### 已改（逐条）
- **G1**：`PetLook.h stancebyvalue` 改为 `value & ~1` + switch 表（2→MOVE/4→STAND/…/14,16→HANG），对齐 MinMS PetLook.h:57-72。
- **G2**：`PetLook.cpp set_stance(uint8_t)` flip 改 `byte%2==0`（偶=左），对齐 MinMS:619-625 注释"旧 odd=flip 镜像远端宠物"。
- **G3/G5/G6**：`PetLook::update` 全面原生化——PET_LEASH 50→80、WARP_DIST 150→280、追速 cap（主人 45% + crawl 0.32 + drag 0.15）、FLY force 0.12、STAND 清 hspeed（残留会让宠物站着滑行+广播 run）、签名加 `char_hspeed` 参数；`Char.cpp` 调 `pet.update(physics,pos,phobj.hspeed)` 传主人真实速度。
- **G4**：新增 `update_animation(char_hspeed)`——MOVE/FLY 按 `|hspeed|/0.9` 缩放步进（下限 3ms），STAND/hungry 保持 WZ delay，对齐 MinMS:301-334。
- **G7**：构造签名扩 `nametag/balloon/attribute`（默认参数兼容旧调用）；`MapObjectHandlers` 把此前丢弃的 nametag/balloon 接线到 PetLook；draw 按开关显隐名牌/气泡；加 `hungry_anim`（src["hungry"]）+ `set_hungry`/`set_attribute`/`follows_owner_speed`（attribute 位 OWNER_SPEED=0x04）。**attribute 在 s9 addPetInfo 包中不存在**（grep 证实），故保持默认 0 = 预留接口，不影响主修复；fullness→hungry 实时同步未接线（需服务端 fullness 变化包，列为后续预留）。
- **翻转编码自洽（关键）**：发现 `Player.cpp:421` 宠物上报还是旧 `ordinal*2`，与新 stance 解析不互逆——新增 `PetLook::stance_to_wire()`（`base=(ordinal+1)*2 | 朝向位`），Player 改用它，确保其他客户端用原生 stancebyvalue 解析正确。手工验证：wire2→MOVE、wire4→STAND，MOVE ordinal0→2、STAND ordinal1→4，flip 互逆 ✓。
- **G8**：核对完成，前置不可用槽位逻辑存在且完整（[UIEquipInventory.cpp:337/359/642](../../IO/UITypes/UIEquipInventory.cpp) 转粉/改色/交互门禁；`pet_slot_available`/`slot_available`/`PetBodyPart` 与 Angel 语义一致），**无需改动**。

### 编译期处理
- 并行会话正在改 `UIBeautySalon.h`（一度 C2017 中间态）、`Icon.h`（cash 成员）、`UIWindowCashShop.*`——均未触碰，等其稳定后编译通过。
- 自身 2 处编译错误已修：Animation 无 `is_valid()` → 改用 `has_hungry_anim` 标志。

### 部署与验收信号
- 编译 0 error，SHA `b5ff4b17deea3d7469809b455da9c50c`（08:30 核对一致），备份 `MapleStory.exe.bak-before-pet-20261130`。
- 真机复验（待用户）：① 宠物不再腿频快/卡 stride 帧 ② 朝向左右正确（自己+他人视角）③ 跟随自然、不每帧瞬移、STAND 不滑行 ④ 名牌/气泡按开关显隐 ⑤ 有 petspeed 任务的宠物跟主人速度（若服务端下发 attribute，当前默认 0 故本项可能暂不生效=预留）。
- 真机未验，不声称已修复。

> 原生对照为源码证据（MinMS + Angel 注释 + s9 源码），真机效果未验。


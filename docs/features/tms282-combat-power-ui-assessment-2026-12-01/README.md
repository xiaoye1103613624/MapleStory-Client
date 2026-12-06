# 高版本战力系统 · 公式/显示/移植评估（2026-12-01）

> 用户目标：①战力显示给所有人 ②放在角色**脚下名字名牌下方**（NameTag）③问高版本装备战力显示能否移植。
> 本文只做证据与方案，未改任何代码，真机未验。

## 1. 战力公式（权威来源，已验证）

来源：[MapleStory Wiki Combat Power](https://maplestorywiki.net/w/Combat_Power)、[Nexon 官方指南](https://maplestory.nexon.com/Guide/N23GameInformation/Articles/390)、[台服 V260 公告](http://mp.weixin.qq.com/s?__biz=MzU0OTM0MjYzMA==&mid=2247503725&idx=1&sn=b317e59e504bc7366854c5d6be78999b)。

- 输入 = 主属性 + 副属性 + 攻击力/魔力 + 伤害% + Boss伤害% + 最终伤害% + 暴击伤害%，按武器类型系数修正。
- 包含：装备/星力/火花/潜能/内在/超级属性/联盟/HEXA 直接反映到属性的成长；精灵祝福、星力转换、正在使用的箭矢飞镖等。
- 不包含：等级、无视防御/属抗、神秘/原初之力、按职业变化的武器常数、Link/家族技能/消耗品的间接加成。
- 高版本在**角色信息 UI** 显示，按 `?` 看说明；V260（2024-04）起所有人可见、不可隐藏（[B站 KMS 1.2.382](https://www.bilibili.com/read/cv27215958/)）。

## 2. 当前端证据（行号级）

### 2.1 战力系统不存在
`grep 战力|CombatPower|battlePower` 全客户端源码 **0 命中**——端上无此系统。

### 2.2 脚下名字牌（NameTag）绘制
- `IO/Components/NameTag.cpp:252-283 draw()`：画底板（居中对齐，`text_left = position.x - text_width/2`）+ 调 `draw_label`。
- `IO/Components/NameTag.cpp:285-300 draw_label()`：画名字（tinted 时画 4 向描边 + inner）。
- **落点**：在 `draw_label` 之后加一行 `combat_text.draw(position + Point<int16_t>(0, 行高))` 即可在名字下方显示战力。

### 2.3 脚下名牌的数据源（关键：其它玩家）
- 其它玩家 spawn 包解析：`Net/Handlers/MapObjectHandlers.cpp:314-318` 读 `level` + `name` + `guildname` + guild logo 6 字节 + `recv.skip(8)`。
- 服务端写包：`gms-server/.../PacketCreator.java:2342 spawnPlayerMapObject()`：id(4)+level(2)+name(string)+guild(string)+logo(6B)+`writeForeignBuffs`+job+look+…
- **结论**：要让"所有人脚下名牌显示战力"，必须**改 spawn 包两端**：服务端在 spawnPlayerMapObject 写 `int combatPower`，客户端在 MapObjectHandlers 读该 int → 存入 Char 对象 → NameTag 绘制。**纯客户端做不出别人战力**（包里没有数据）。

### 2.4 角色信息卡（UICharInfo，非本次目标但相关）
- `IO/UITypes/UICharInfo.cpp:308-313` 画 name/level/job/fame/guild/alliance，`text_pos=(155,75)`、`row_height=18`。
- `IO/UITypes/UICharInfo.h:100 update_stats(..., guild, alliance)`；调用点 `Net/Handlers/PlayerInteractionHandlers.cpp:132`。
- guild/alliance（公会/家族）**已在显示**，不用移植。

### 2.5 装备战力显示（已确认存在）
[Nexon 日本官方装备指南](https://maplestory.nexon.co.jp/gameguide/item/arms/) 明确：装备 tooltip 有 **「③装着時の戦闘力増加量」**——显示穿戴该装备时的战力增加量 + 装备种类/武器类型。这是高版本 tooltip 功能，当前端 `IO/Components/EquipTooltip.cpp` 无此字段。

## 3. 移植方案（三块，需 Plan 对齐）

| 块 | 改动 | 风险 |
|---|---|---|
| A. 战力公式 | 客户端本地按 CharStats 算（主/副属性+att+dmg+boss+final+crit+武器系数）；服务端为"所有人"也需算并存 | 武器系数要按职业表逐职业核对；公式细节（星力重算/武器基础att归一化）复杂，非一次成型 |
| B. 所有人可见 | spawn 包两端加 `int combatPower`（服务端 `PacketCreator.spawnPlayerMapObject` + 客户端 `MapObjectHandlers`）；Char 存字段；NameTag 画第 2 行 | **协议改动**：两端必须同步，错位会导致 spawn 包解析全乱（参考 s9 exp 4B/8B 宽度错配导致白屏的教训） |
| C. 装备战力显示 | EquipTooltip 加"战力+X"行，需按装备属性估算其对总战力的贡献 | 单件装备战力增量依赖"当前角色属性基线"，算法复杂；先显示简单估算或标注"需完整装备栏数据" |

## 4. 决策点（需用户拍板）

1. **战力公式精度**：用官方完整公式（含武器系数/星力归一化，工作量大、需逐职业核对）还是简化版（主属性+att+dmg 等主要项，快速可用但数值与官服有偏差）？
2. **协议改动授权**：B 块要改 spawn 包两端（服务端+客户端），是否授权？这是"所有人可见"的必要条件。
3. **装备战力显示范围**：C 块是否本轮一起做？若做，接受"简化估算"还是等完整公式？
4. **真机验证**：协议改动后必须重启服务端+客户端点测（看别人名字下方战力是否正确、无 spawn 错位/白屏）。

### 2.6 协议插入点仲裁（逐字节对比，决定成败）

服务端 `PacketCreator.spawnPlayerMapObject:2342-2382` 字段序列：
`id(4) → level(2) → name(string) → guild(string)+logo(6B) → writeForeignBuffs → job(2) → addCharLook → 5110000数量(4) → itemEffect(4) → chair(4) → pos → stance → ... → team(1)`

客户端 `MapObjectHandlers.cpp:314-345` 对应消费：
`cid(4) → level(2) → name → guildname → logo(2+1+2+1=6B) → recv.skip(8)[foreign buffs前段] → morphed(4) → buffmask1(4) → buffvalue → buffmask2(4) → recv.skip(43)[buff] → mount(4) → recv.skip(61)[look] → job(2) → 5110000数量(4) → itemEffect(4) → ... → team`

**关键结论**：
- `recv.skip(8)` / `skip(43)` / `skip(61)` **都在消费 foreign buffs 与 look**，不是可复用保留字节 —— 早期"把 skip(8) 前4字节改成 read_int(combatPower)"的想法**作废**（会导致全端 spawn 包错位白屏，同 MEMORY.md 的 exp 4B/8B 教训）。
- **唯一安全插入点 = 包最末尾 `team(1)` 之后追加 `p.writeInt(combatPower)`；客户端在该 parse 函数读完所有现有字段（team 之后）追加 `recv.read_int()`**。两端必须同步，字节偏移写进实现报告。

## 5. 边界
- 全程只读取证，未改代码、未真机。
- 脚本引擎无 mob 头像 API 的教训同理：任何"高版本有但本端协议不支持"的显示，都要先确认数据来源（spawn 包/CHAR_INFO/本地），不能凭截图硬做。

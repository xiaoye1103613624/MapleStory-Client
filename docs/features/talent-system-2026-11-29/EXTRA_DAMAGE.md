# 额外伤害（固定值）— 最终实现逻辑（2026-11-29）

## 需求（用户四点拍板）
1. **真扣血**（1A）：追加一段真伤害，服务端结算、真实飘字、怪物真掉血。
2. **固定值非百分比**：额外伤害的数值就是一个固定伤害点数，**有值才算**，0 不计算不飘字。（用户纠正：不是"本次单段伤害的百分比"）
3. **来源 = 天赋 + 套装 + 潜能的总和**，无等级概念（显示/消费的是最终累加总和）。
4. **服务端权威**。

## 数据链（单一出口消费）
```
来源（天赋/套装/潜能）→ CombatStatModifier(EXTRA_DAMAGE, 固定点数)
  → CombatStatResolver: additive.merge(ADDITIVE) 累加 = 三来源总和
  → CombatStatProfile.extraDamage
     ├─ ① PacketCreator.setItemFinalDamageBonus 0x175 尾部第20字段 → 客户端面板 R1 显示
     └─ ② AbstractDealDamageHandler.applyAttack 每目标命中后追加一段真伤害
```

## 服务端改动（commit ed14cec10b）
| 文件 | 改动 |
| --- | --- |
| `combat/stat/CombatStatType.java` | 新增 `EXTRA_DAMAGE("extraDamage", ADDITIVE, "额外伤害", 0)`。**cap=0 且绝不进 clamp/buildExtras**（否则被夹成0）；ADDITIVE 分支不走 clamp。 |
| `combat/stat/CombatStatProfile.java` | 新增 `final int extraDamage` + 18参全参构造器。⚠️ final 字段委托链只能赋一次：16参构造器赋0，18参构造器完整展开赋值（不委托16参再赋）。 |
| `combat/stat/CombatStatResolver.java` | 构造 Profile 末尾加 `additive.getOrDefault(EXTRA_DAMAGE, 0)` 直出（三来源累加总和）。 |
| `net/.../AbstractDealDamageHandler.java:633` | 每目标主伤害后追加：`extra>0 && monster.isAlive()` → broadcast(PacketCreator.damageMonster) + map.damageMonster 真扣血。**每目标一次**（不按 hit 数放大）；不写回 attack.allDamage/numAttacked，天然规避 autoban。 |
| `combat/provider/TalentConfig.java` | `T_EXTRA_DAMAGE=22` → `new Entry(EXTRA_DAMAGE, 50)`，每级 +50 固定点（满级10级=500）。 |
| `util/PacketCreator.java` | 0x175 尾部 extras(13) 后追加第20字段 `writeShort(extraDamage)`，clamp[0,32767]。 |

**套装来源**：`SetTiersV2Parser.java:90-95` 遍历 `combatStats` 任意 key → `SetBonusStatProvider.fromKey("extraDamage")` 自动转 Modifier。tiers_json 配 `combatStats.extraDamage` 即生效，**代码零改动**。
**潜能来源**：全库 `ItemOptionData.OptionType` 无"额外伤害固定值" option id（只有 incDAMr 百分比伤害）。按 skill 门禁5「禁止想象修改」，**潜能来源标注未接**——框架支持（一旦有真实 id 映射即自动聚合），当前端无可映射数据。不臆造。

## 客户端改动（commit 9a97c2bd）
| 文件 | 改动 |
| --- | --- |
| `Character/CombatPanelStats.h` | `int32_t extra_damage`（第20字段） |
| `Net/Handlers/CommonHandlers.cpp` | extras 后 `if(available>=2) extra_damage=read_short()` |
| `IO/UITypes/UIStatsInfo.h/.cpp` | `StatLabel::EXTRA_DAMAGE` 接底图 row1 R"额外伤害"，`cps_ok ? to_string(extra_damage) : "-"` |

## 字段序（0x175 尾部，两端强一致，已逐字核对）
`... stance_prop(8218) → extras[13](8221-8224) → extraDamage(第20,writeShort) → return`
客户端 `CommonHandlers.cpp` 同序读取。两端必须同版本上线，漏读会整包错位。

## 2026-11-29 18:4x 追加：long 化 + 21e/突破上限
用户纠正：伤害体系已 long 化（DamageLinesConfig:8-19 契约 int32 vanilla + int64 真实值，EXACT_INT_CAP=2^53），额外伤害不该用 int/short/32767/INT_MAX 口径。一次改到位：
- **字段 long 化**：服务端 0x175 第20字段 `writeShort→writeLong`（上限 clamp 到 MAX_LIMIT_BREAK=2_100_000_000=21e）；客户端 `extra_damage int32_t→int64_t`、`read_short→read_long`（8B）。两端宽度逐字核对一致。
- **实际追加伤害 long 化**：`extraDmg = DamageLinesConfig.clampDamage(extra)`（夹到 2^53 cap）→ 再 `min(extraDmg, computeEffectiveDamageCap())`。即：额外值上限 21e（写入），实际打出上限 = 角色突破伤害上限（破功值+武器突破，clamp[0,21e]），**高于突破上限时取突破上限**（用户拍板）。走 `damageMonster(oid, long damage, skin)` long 重载真扣血。
- 提交：服务端 `95fd595608`、客户端 `4915d061`；客户端 live exe SHA `68C7E23A7268643DD421AD9B46BC74EA9AB4B953B116224CC3B58D348D70C993`（8秒未回滚）。

## 验证 / 边界
- 双端编译过；字段序逐字核对一致；最新客户端 live exe SHA `68C7E23A7268643DD421AD9B46BC74EA9AB4B953B116224CC3B58D348D70C993`（8秒复核未回滚）。
- **服务端未重启**：当前进程（PID 32904）classes 旧，本会话无 lithe MCP 工具，重启交 lithe 会话。重启后`@talent 22 N` 或套装配 extraDamage 才生效。
- **真机未验**：飘字、面板 R1、autoban 不误触发需真机确认。
- **2026-11-29 19:1x 修复**：真机反馈"面板额外伤害50但普攻只有55702一段"——根因主伤害 `damageMonster` 一击杀怪后 `isAlive()=false`，额外段守卫 `extra>0 && isAlive()` 吞掉第二个包（MapleMap.java:1369-1379 killMonster）。已去掉 isAlive 守卫，额外段怪死也照发飘字（广播带位置参数，死亡动画期间 oid 仍在可显示；map.damageMonster 内部自带 isAlive 守卫不会死怪重复扣血）。服务端 commit f943e41e90。
- 边界：extraDamage 上限 21e（writeLong，见上）；实际打出受角色突破伤害上限钳制。
- 每目标一次 vs 每 hit：固定值语义下按目标一次（按 hit 会放大 N 倍）。

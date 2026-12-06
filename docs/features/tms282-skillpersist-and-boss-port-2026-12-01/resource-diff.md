# 高版本 boss / 地图 / 技能 / 特效 资源差异（282.5 → live BeiDou-Client-xy）

> 只读取证，orange-wz MCP，零 IV `AAAAAA==`（源）/ GMS IV `TSPHKw==`（live）+ 128B key。
> 口径：源=台服繁体 WZ（打包），live=散 img + catalog。catalog 在客户端根 `catalog_*.json`（gbk 编码）。

## 1. Boss / Mob

来源：`String_000.wz/Mob.img/<ID>/name`（12721 数字 ID）；live=`catalog_Mob.json` 的 11056 唯一 ID。

- 宽口径（名含 boss/黑暗/混沌/军团/魔王，627 命中）：**已有 395 / 缺失 232**。
- 繁体精确口径（用户点名 boss）：

| Boss | WZ命中 | live已有 | 缺失 | 代表 |
| --- | --- | --- | --- | --- |
| 露希妲 | 22 | 13 | 9 | 8880150 有 / 8880140 有 |
| 黑魔法师 | 35 | 31 | 4 | 8880502 有 |
| 卡洛斯 | 47 | 9 | **38** | 8880800 有 / 8880804 缺 |
| 咖凌 | 33 | 2 | **31** | 8880837 有 / 8880838 缺 |
| 赛莲 | 53 | 11 | 42 | 8645122 有 / 8880604 受選的賽蓮 缺 |
| 守护天使绿水灵 | 8 | 6 | 2 | 8880700 有 / 9210051 混沌版 缺 |
| 威尔 | 27 | 21 | 6 | 2600800 有 |

**结论**：主形态大多已在 live，缺的是**高版本变体**（混沌/困难/受選/監視者/翼龍）。

## 2. Boss 地图

来源：`String_000.wz/Map.img/<地区>/<ID>/mapName`（21684 ID）；live=`catalog_Map.json` 的 26281 唯一 ID（路径 `Map/Map/MapN/<ID>.img`）。

- boss 标记词命中 559：**已有 383 / 缺失 176**。
- 缺失样本：`101050040 露希妲房間`、`160080100 守護天使綠水靈祭壇<混沌>`、`410009000 重現的真理的空間`。

## 3. 技能

来源：`String_000.wz/Skill.img/<ID>/name`（15304 ID，部分仅 bookName）；live=`catalog_Skill.json` 92 唯一 ID（97 文件/251 节点）。

- 282 技能 ID **15304** / live 已有 86 / **缺失 15218**。
- 6 转技能以 `VI` 后缀命名（946 命中，如 `1140009 終極攻擊VI`），live 均未找到。
- V282 新增"6 转共通 3 技"精确 ID **未验证**（源 WZ 无"共通/六转共通"字样，不编造）。

## 4. 特效

- 源 `Data/Effect`：72 个打包文件（Effect.wz/_Canvas_000~008/Particles）。
- live `catalog_Effect.json`：26 个 img / 1092 节点（BasicEff/CharacterEff/DamageSkin/MapEff/SetEff）。
- 口径不同（wz 包 vs 散 img 节点），**未做逐节点 diff**，仅数量对比。

## 5. 可移植性（结构性证据）

**实证**：
- live `8880150.img` 含 UOL（hit1/0=`../fly/0`）→ 必须整 img 搬，不能抠 canvas。
- `8880150.img/info/skill` 有 11 槽指向外部 Skill ID、`info.boss=1` → 单独搬 boss img 不带技能资源=技能空。
- 源 canvas 在共享池 `Mob/_Canvas/*.wz`（单包约 100MB×多份）→ 需连 canvas 格式对齐。
- `verify_canvas_formats(live 8880150.img)` = ARGB8888×193、flagged 0 → 本端 boss 全 ARGB8888。
- 源 mob 实体封在 `Packs/Mob_*.ms`，live 是散 img → 形态不同，必须转 key。

**分类**：
- **可搬（经 key 转换）**：纯字符串/数值节点、无外部引用的独立 img。
- **搬了是死数据**：① boss img 不带 `info.skill` 指向的技能 → 技能空；② 不带共享 canvas 池 → 帧缺失；③ 不带 boss 地图 → 无出场场景；④ 服务端无地图+怪+技能+掉落脚本整链 → 逻辑缺。
- 单独搬 boss img 的后果：客户端能显示怪形体，但技能/地图/掉落/AI 都不在 → "看得见打不动"的死数据。

## 6. 未验证

服务端 boss AI/掉落脚本链、源 `Packs/Mob_*.ms` 实体内容、6 转共通 3 技精确 ID、Effect 逐节点 diff、live 实际启用状态、catalog 副本一致性。

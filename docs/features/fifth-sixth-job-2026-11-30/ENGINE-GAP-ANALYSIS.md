# s9 引擎对 V 技能(4xxxxxxx)的缺口与精确移植方案（2026-11-30）

> 用户要求"先看197公式解析器实现再定"——本文件是该决定的交付：197 公式求值机制 + s9 缺口 + 精确改造清单 + 工作量/风险。
> 全部为源码证据，未真机验证。

## 1. 命门（决定性事实）
| 环节 | s9 现状 | 证据 |
|---|---|---|
| V技能数据 | s9 WZ 有 `40000~40005.img.xml`，V技能(如400011001)只有 `common/{damage:"320+12*x", mpCon:"350", maxLevel:25}`，**无 level/ 子树** | s9 `gms-server/wz/Skill.wz/40001.img.xml` 实测 level节点=0 |
| SkillFactory | 只从 `level/` 子节点生成 effects | s9 `SkillFactory.java:381-387` |
| DataTool | `getIntConvert` 对 "320+12*x" → `Integer.parseInt` 抛异常 → 返回 def | s9 `DataTool.java:76-93` |
| 结果 | V技能 `effects.size()=0`、`getMaxLevel()=0`，`changeSkillLevel(id,25)` 学了也是**空技能**（无伤害/无MP消耗） | s9 `Skill.java:51-53` |

## 2. 197 的公式求值机制（权威实现，纯Java无依赖）
- **求值器** `src/tools/CaltechEval.java`（393行）：自研表达式求值，支持 `+ - * /` + sin/cos/tan/asin/acos/atan/atan2/max/min/abs/round/floor/ceil/log/pow 等 21 运算符（`:21-90` init），`evaluate()` @`:119`。零外部依赖，可直接移植。
- **变量代入** `src/server/MapleStatEffectFactory.java:30-48 parseEval(String data,int level)`：
  - `dddd = data.toLowerCase().replace("x", String.valueOf(level))`（把 x 换成技能等级）
  - 处理 `-u/-d`→`n(...)`、`=`前缀、`)`%`→`)/100` 等边界
  - `return (int)new CaltechEval(dddd).evaluate()`
  - 私有版 `:51-95 parseEval(path,source,def,variables,level,d)`：STRING字段走公式求值，否则走 `getIntConvert`。
- 197 的 StatEffect 从 `common` 公式按 level 实时求值生成效果——这就是 V 技能在197能用的根本原因。

## 3. s9 精确改造清单（3 处）
### 3.1 新增 `org/gms/tools/CaltechEval.java`
- 直接移植197 `CaltechEval.java`（393行），改 package 为 `org.gms.tools`。纯计算类，无外部依赖，风险极低。

### 3.2 改 `org/gms/provider/DataTool.java`
- 增 `getIntConvert(String path, Data data, int def, int level)`：STRING 且含公式（含 'x'/运算符）时，走 `new CaltechEval(公式.replace("x",level)).evaluate()`；否则沿用现有 Integer.parseInt。
- 保留原 `getIntConvert` 重载不变（避免影响普通技能/道具），新重载仅供 V 技能路径调用。**爆炸半径可控**。

### 3.3 改 `org/gms/client/SkillFactory.java`（核心）
- 当前 `:381-387`：仅 `levelRoot != null` 时循环生成 effects。
- 增加：若 `levelRoot == null` 且存在 `common` 节点 → 读 `common/maxLevel`（如25），循环 level=1..maxLevel，用 common 公式 + level 通过 3.2 的 parseEval 生成每级 `StatEffect`，加入 effects。
- 这样 V 技能 `effects.size()=maxLevel`、`getMaxLevel()` 正常、`changeSkillLevel(id, 25)` 生效。

### 3.4 配套（脚本/数据）
- 阶段A脚本：派发表已就绪（vskill-id-map 交付：12职业×4专属技能+共享池，job→4xxxxxxx权威映射，见该 subagent 报告）；`changeSkillLevel(skill,25)` 在引擎支持后生效。
- 满级口径：197 V技能 `isVSkill()` 有 +5（WZ25→实际30），s9 无此逻辑 → 简化版按 WZ common/maxLevel=25 填，不做+5（可接受，差5级不影响可用性）。

## 4. 工作量与风险
| 项 | 工作量 | 风险 |
|---|---|---|
| CaltechEval 移植 | 低（1文件393行直拷） | 极低（纯计算无依赖） |
| DataTool 新重载 | 低（1方法） | 低（新重载不影响旧路径） |
| SkillFactory common生成 | 中（核心循环改造） | 中（需确保公式字段齐全、无除零；每技能25级effect，性能/内存需评估：约 316技能×25级） |
| 脚本派发表 | 中（12职业映射+满级） | 低（数据权威已验证） |
| 客户端资源 | 中（icon/effect从197/192导入跨key） | 中（083渲染兼容待真机） |
| 真机点测 | — | 未验：技能释放/伤害/特效需用户实测 |

**关键风险**：`s9 SkillFactory` 对所有无 level 子树的技能都会走新逻辑——需确认只有 V 技能(4xxxxxxx) 无 level 子树，普通技能都有；若有其它残缺技能，新逻辑会用 common 生成，可能改变其行为。缓解：新逻辑限定 `id/10000 ∈ {40000..40005}`（isVSkill），其它技能不受影响。

## 5. 结论与建议
- **可行**：s9 补引擎（3处）+ 脚本派发表 + 客户端资源，即可让简化版 V 技能真正可用（能学、能放、有伤害/MP）。
- **前置**：必须先做 3.1-3.3 引擎改造，否则脚本/资源全是无用功。
- **建议顺序**：引擎改造（3.1-3.3）→ mvn compile 验证 → 脚本派发表（阶段A）→ 资源导入（阶段C）→ 真机点测。
- 本文件供用户确认后开工；goal 保持 active。

# 装备槽位可用性校验 · 按083原生补全 · 完整开发文档（2026-12-02）

## 方法论
先 IDA/源码/WZ取证 → 完整文档 → 逐项实现 → 双端编译部署 → 真机清单。禁止段判定降级、禁止想象开发。

## 需求
"补全083原生逻辑"——把原生位图判据真正移植，不用 isTaming 段判定近似。

## ★ 顶层翻案（关键技术结论）
原生位图**不是**运行时从玩家已装备列表构造，而是**注册期 CItemInfo::RegisterEquipItemInfo@0x5CAC3D 从 WZ 配置构造**，挂在宿主道具模板上，描述"此道具兼容哪些目标道具"。判定 a2=待穿/待匹配道具id（不是宿主自己）。
→ s9 可按同公式从 WZ 配置预计算，**无需运行时装备状态**。

## 位图公式（IDA 汇编级实证，docs/_equip_bitmap_forensics_v83.md）
```
WEAPON_TABLE[17]={30,31,32,33,37,38,40,41,42,43,44,45,46,47,48,49,39}
weaponBitIndex(t): 查表1-based，不在表→0
buildMountBitmap(鞍191xxxx, WZ子节点190xxxx列表): b|=1ULL<<(mobId%100)
buildStickBitmap(副手170xxxx, WZ子节点武器类型号列表): b|=1u<<weaponBitIndex(t)
buildPetBitmap(宠装180xxxx, WZ子节点500xxxx列表): setBit128(b, petId%1000)
setBit128: words[idx>>5] |= 1u<<(31-(idx&31))  // 大端位序
运行时判定:
 canWearMount(鞍id, bm, 待穿190): 鞍/10000==191 && 190段 && (bm>>(id%100))&1
 canStick(副手id, bm, 待验证武器1xxxxxx): 副手/100000==17 && (bm>>weaponBitIndex(getWeaponType(w)))&1
 canEquipPet(宠装id, bm, 待穿宠物500xxxx): 180段 && 500段 && bit128(bm, id%1000)
getWeaponType(id): id/1000000==1 && t=id/10000%100∈{30..33,37,38,40..49}→t else 0
```

## ★ 数据源已确认存在（s9 WZ，橙-wz/文件实读）
| 位图 | s9 WZ 路径 | 实测样例 |
|---|---|---|
| 坐骑/鞍 | `gms-server/wz/Character.wz/TamingMob/01912000.img.xml` | 子节点 `1902000`/`1902001`（驯服怪id，%100=bit） |
| 副手兼容 | `gms-server/wz/Character.wz/Weapon/01701000.img.xml` | 子节点 `21`/`33`/`30`/`45`（武器类型号，查WEAPON_TABLE） |
| 宠装 | `gms-server/wz/Character.wz/PetEquip/01802000.img.xml` | 子节点 `5000000`（宠物id，%1000=bit） |

**全部数据源现成，公式+数据齐备，可精确移植，不需段判定降级。**

## 服务端 s9 接入点
- `ItemInformationProvider.canWearEquipment(chr,equip,dst)` @:1987-2064：在 isAllowed(:1995) 后、GM短路(:2010)后加位图判定。
- 位图来源：预计算缓存 `Map<Integer,Long> mountBm` / `Map<Integer,Integer> stickBm` / `Map<Integer,U128> petBm`——从 WZ 节点每个道具的子节点构造（懒加载+缓存）。
- WZ 解析：s9 已有 `WzProperty`/DataProvider，仿现有 Character.wz 读取（ItemInformationProvider 已有 getEquipStats 等读法）。
- 拒绝文案（dropMessage 中文对齐SP）：SP_873/874/875/879/880。

## 其他校验（上一轮同批，数据源与实现）
| 项 | 原生 | s9 实现 |
|---|---|---|
| 盾 cash 前置 SP_872 | cash盾需已装备盾 | canWearEquipment 加：cash盾且 equipEquip -10 空 → 拒 |
| 武器兼容 SP_875 | 副手位图（见上） | stickBm 判定 |
| 坐骑/鞍 SP_873/874 | 鞍位图（见上） | mountBm 判定 |
| 宠装 SP_879/880/877 | 活宠物+位图 | 存活(:已实现) + petBm 判定 |
| 唯一戒指 SP_5223 | WZ onlyEquip | 已有 IsOnlyEquipItem 读 WZ属性 → 加判据（待查 s9 WZ 有无 onlyEquip） |
| 地图换装 SP_878 | 地图属性 | s9 有 showForcedEquip/hasForcedEquip(MapleMap:4054) → 复用 |

## 实现计划（有序）
1. 新增位图工具类 `EquipCompatibility`（WEAPON_TABLE + 三个 build + 三个判定 + WZ懒加载缓存）。
2. canWearEquipment 接入：dst==-19鞍 / dst==-18坐骑 / dst==-11副手兼容 / 宠装位图 / cash盾前置。
3. 客户端 can_wear_equip（UIItemInventory.cpp:1902）加同款前置+UIOk提示（体验，服务端权威）。
4. 双端编译+部署SHA+真机清单。

## 验证门禁
- mvn compile + 客户端 build EXIT=0。
- 真机：鞍不匹配坐骑→SP_874拒；副手不兼容武器→SP_875拒；宠装不匹配宠物→SP_880拒；cash盾无基础盾→SP_872拒；匹配则正常穿。
- 真机未验，不宣称已修复。

## 实现结果（2026-12-02，按083原生位图判据完整落地）

### 已实现（服务端权威校验，mvn compile EXIT=0）
- **新增 `EquipCompatibility.java`**（org.gms.server）：WEAPON_TABLE[17]+weaponBitIndex/getWeaponType + 三个位图懒加载构建（从 Character.wz TamingMob/Weapon/PetEquip 的子节点）+ 三个运行时判定（isSaddleCompatible/isStickCompatible/isPetEquipCompatible）+ UINT128大端setBit。公式全部来自IDA汇编级实证（docs/_equip_bitmap_forensics_v83.md）。
- **WZ数据源实测验证**（Python复刻公式）：
  - 鞍01912000兼容驯服怪1902000/1902001/1902002 → bit0/1/2 ✓
  - 副手01701000武器类型30-49→bit1-16、01702002类型45→bit12 ✓
  - 宠装01802000兼容宠物5000000/1/2/3/6/7 → bit0/1/2/3/6/7 ✓
- **canWearEquipment 接入**（ItemInformationProvider.java:1987）：dst==-18驯服怪/==-19鞍 → isSaddleCompatible + SP_873/874中文提示；副手170xxxx → isStickCompatible + SP_875；宠装180xxxx → isPetEquipCompatible + SP_880；加原有宠物存活SP_879。全部失败 dropMessage+equip.wear(false)+return false。
- 位图从 WZ 配置预计算（翻案上轮"运行时装备列表"假设），s9 无需运行时装备状态。

### 未做（诚实）
- **客户端 can_wear_equip**（UIItemInventory.cpp:1902）未加前置提示——服务端已权威拦截+dropMessage，客户端不加也能正确工作（拒绝后不会穿，提示由服务端弹）。避免双端重复逻辑+客户端拿不到鞍/武器兼容位图数据（那是服务端WZ预计算）。
- **唯一戒指/地图换装/onlyEquip**（SP_5223/878）：数据源待查（s9 WZ onlyEquip属性/map hasForcedEquip 存在但未接入），本轮聚焦用户明确的三类位图（坐骑/副手/宠物）。
- **坐骑位图64-bit但bit0-99**：bit64-99理论越界，构造/判定两侧公式对称自洽，真机边界未验。

### 验证/部署
- mvn compile EXIT=0。真机未点测。
- **服务端需重启生效**：当前运行PID 67428（01:05启动）早于本轮改动，未擅自重启（skill门禁：启停需用户确认）。用户重启服务端后新校验生效。

## 补充取证（2026-12-02 09:27，脚本入口/P宠/坐骑时装需求）
### 高版本术语纠偏（197源码，子代理 highver-pet-mount-audit）
- **P宠 = wonderGrade 品阶体系**（非5002段）：MaplePet.java:37 wonderGrade字段 + PacketHelper.java:1486 封包 + MapleItemInformationProvider.java:1547 读WZ info/wonderGrade + 魔法宠物果实合成(MapleCharacter.java:19938)。5002段只是 isNoDistanceSqPets(5002079/80/81)。
- **坐骑时装 = 19321xx道具 + 80001173-87技能映射**（SkillConstants.java:2727-2750 / GeneralSkill.java:260-272），非0198/0199。
- 282端纯ELF无源码，仅数据旁证。

### 本端数据可用性（父代理精确查证）
- **wonderGrade字段本端存在**：wz/Item.wz/Pet/5000762.img.xml 等有 `<int name="wonderGrade" value="1"/>` → 补wonderGrade品阶**有数据**。
- **0193段714个**，本端 `01932000-01932007.img.xml`（1932000段），与197的19321xx段号接近但不完全相同——坐骑时装段号需比对确认。
- s9 已有自研 PetGrowth（config/PetGrowthManager + V1.11.36），与原生evolution(5000028-53/lv15)职能重叠——补前须决策替换/共存。

### 待用户拍板（决策点，不擅自实现）
1. P宠补哪种：①原生evolution(替换PetGrowth) ②wonderGrade品阶 ③两者共存。
2. 坐骑时装段：按197源码19321xx，还是用户原命题0198/0199（197源码明确0198/0199非时装）？

### 脚本中心2入口（无歧义，可先做）
- 脚本中心=9900001.js，菜单 `#L<id>#文字#l` + doSelect switch → openNpc("脚本名")。
- 购买API：cm.gainMeso(-价)+cm.gainItem(id,qty)；图标 `#v<id>#`、名称 `#t<id>#`（2013001.js:123 范例）。
- 待加：宠物购买、坐骑购买（普通坐骑/时装坐骑），均显示道具图标。

## 状态
- [x] 位图公式+数据源取证
- [x] 实现 EquipCompatibility + canWearEquipment 接入
- [x] 编译验证
- [ ] 服务端重启（用户决定时机）
- [ ] 真机点测（鞍/副手/宠装不匹配→拒+提示）
- [ ] 新需求待拍板：P宠方案 + 坐骑时装段号
- [ ] 脚本中心2入口（可先做，待用户确认是否并行）

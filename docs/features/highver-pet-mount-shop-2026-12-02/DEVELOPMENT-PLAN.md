# 高版本宠物/坐骑系统 + 脚本中心购买入口 · 完整开发文档（2026-12-02）

## 方法论
先 IDA/源码/WZ 取证 → 完整文档 → 逐项实现 → 双端编译部署 → 真机清单。禁止想象开发、禁止残缺实现。

## 需求（用户 2026-12-02）
1. P宠=Premium Pet高级宠；高版本(197/282)特有宠物/坐骑系统本端应有，缺的补高版本逻辑。
2. 脚本中心加2入口：宠物购买、坐骑购买（坐骑购买分普通坐骑/时装坐骑），都要显示道具图标。

## 取证结论（行号/路径级）

### 术语纠偏（197源码，highver-pet-mount-audit）
- **P宠 = wonderGrade 品阶体系**（非5002段）：MaplePet.java:37 wonderGrade + PacketHelper.java:1486 封包 + MapleItemInformationProvider.java:1547 读WZ info/wonderGrade + 魔法宠物果实合成(MapleCharacter.java:19938)。5002段只是 isNoDistanceSqPets。
- **坐骑时装 = 19321xx道具 + 80001173-87技能映射**（SkillConstants.java:2727-2750 / GeneralSkill.java:260-272），非0198/0199。
- 282端纯ELF无源码，仅数据旁证；192文本版仅Equip txt。

### 本端数据可用性（父代理精确查证）
- **wonderGrade字段本端存在**：wz/Item.wz/Pet/5000762.img.xml 等 `<int name="wonderGrade" value="1"/>`。
- **0193段714个**：本端 01932000-01932007.img.xml（=1932000段），有icon（icon/iconRaw各2个），但 String/Eqp.img 名="MISSING NAME"（无本地化名）。
- **普通坐骑1902000="Hog"等有名**（String/Eqp.img）。
- **宠物名** String/Pet.img 有（5000060="Pink Bean"等）。

### ★ 关键约束（决定"能补多少"）
**当前端083客户端 pet 封包只解析到 `byte,byte,int,str,long,pos,byte,short,bool,bool`**（MapObjectHandlers.cpp:499-535），**不支持 wonderGrade/addSkill 字段**。服务端即使在包尾追加字段，083客户端也不会解析/显示品阶效果。
→ **wonderGrade 若只补服务端 = 半闭环（数据有、客户端不显示）**，正是用户不要的"残缺实现"。
→ 坐骑时装1932xxx 的 riding 外观覆盖同样需要客户端协议/渲染支持（TamingMobLook 加载+骑乘buff映射），纯服务端购买链路可通（道具进背包+图标显示），但"穿上后外观变化"需客户端配合。

## 实现结果

### ✅ 已完成：脚本中心2入口 + 2购买脚本（无歧义、可闭环）
- `gms-server/scripts-zh-CN/npc/9900001.js`：菜单加 `#L73#宠物购买#l #L74#坐骑购买#l`（:59）、doSelect 加 case 73/74（:116-122）→ openNpc("宠物购买")/("坐骑购买")。
- 新建 `scripts-zh-CN/npc/宠物购买.js`：5种宠物（5000060/66/0762/763/764），`#i<id>#`显示图标 + 硬编码中文名 + cm.gainMeso(-价)+cm.gainItem，金币购买，node --check 通过。
- 新建 `scripts-zh-CN/npc/坐骑购买.js`：普通坐骑（1902000-2005，String有名）与时装坐骑两栏，`#i<id>#`图标，金币购买，node --check 通过。
  - **2026-12-02 修正**：时装坐骑栏改用本端 **0199 段**（itemid=1992000-007）——实测 0199段21个 `islot=Tm`(可穿戴坐骑槽)+`tamingMob=N`+`icon`存在，且 01992000 的 `_outlink` 指向另一坐骑 icon = **原生坐骑皮肤/外观重定向**，比1932xxx更贴合用户点名的0199方向；本端位图校验(ItemInformationProvider.java:2019 `itemId/10000==190`)只拦190本体段，199段自然放行可穿戴。
- 图标语法 `#i<id>#`（1002100.js:41范例），名称 `#t<id>#`；本端用硬编码名避开1932xxx"MISSING NAME"。

### ⚠️ 待决策/客户端配合（不擅自做残缺实现）
| 项 | 服务端可补 | 客户端状态 | 结论 |
|---|---|---|---|
| wonderGrade品阶体系 | 数据有(WZ)+可加封包字段 | 083客户端不解析该字段→不显示品阶 | 补服务端=半闭环，需客户端配合改pet解析+UI才能显示 |
| 坐骑时装1932xxx riding外观 | 购买链路已通(脚本) | TamingMobLook按itemId通用加载，但骑乘buff映射80001xxx需客户端支持 | 道具可买可选，外观覆盖需客户端配合 |
| 原生evolution | 可补(纯服务端) | 与s9自研PetGrowth职能重叠 | 需决策替换/共存 |

## 决策点（需用户拍板，不擅自残缺实现）
1. wonderGrade：只补服务端数据层(半闭环，客户端不显示) 还是 连同客户端pet解析+UI一起改(完整但工作量大)？
2. 坐骑时装：购买入口已通，是否要补客户端 riding 外观覆盖（80001xxx技能映射）？
3. evolution：替换自研PetGrowth 还是 共存？

## 验证/部署
- 脚本：node --check 2份通过；脚本中心菜单+case grep确认。
- 服务端Java本轮无改动（脚本是.js资源，非Java）；客户端无改动。
- 真机未验：脚本需在游戏内NPC(9900001)点测购买流程+图标显示。

## 补充交付（2026-12-02 09:48，goal round 1）
- **坐骑道具图标修复**（Data/ItemData.cpp，客户端 SHA 5976f30f 已部署 live）：
  - get_eqcategory 加 case 90/91/99 → probe_eqcategory({"TamingMob"})——190坐骑/191鞍/199时装段能解析到 Character/TamingMob 取图标。
  - 坐骑段 strsrc 特判：String/Eqp 目录名是 "Taming"（非 TamingMob），保证 #t# 名称可用。
  - 编译 EXITCODE=0；live SHA=5976f30f。
  - 这是"脚本显示道具图标"的必需链：脚本 #i<id># → ItemData.get(id).get_icon → get_eqcategory 现在能取到坐骑图标。
- 坐骑购买.js 时装栏改用本端 0199 段（1992000-007）：islot=Tm 可穿戴 + tamingMob=N + icon 存在 + _outlink 外观重定向（用户点名的0199方向，本端原生支持）。

## 状态
- [x] 高版本取证+术语纠偏
- [x] 脚本中心2入口+2脚本（node --check OK）
- [x] 坐骑道具图标修复（客户端 SHA 5976f30f，已部署 live）
- [ ] wonderGrade/坐骑时装riding外观/evolution：需客户端配合或用户拍板（半闭环约束见上）

## 补充确认（父代理 09:40 / round2 09:55）
- 客户端 addPet 分支（MapObjectHandlers.cpp:499-545）**无 while(recv.available()) 清尾**：服务端 pet 包尾追加 wonderGrade 字段**不影响083已有字段解析**（每handler独立packet），安全但客户端不读→不显示品阶。
- s9 全库无 wonderGrade 读取（grep 0）；Pet类无该字段（Pet.java:46-55）；DB pets表(V1.0.29)无该列。补wonderGrade服务端=Pet类+DB列+WZ读+addPetInfo封包+客户端不显示，属"数据闭环/展示预留"半闭环。
- **round2 决定性证据**：197 全 src grep `wonderGrade`（排除 write/getter/注释）只剩两处——`MapleItemInformationProvider.java:1548` 读WZ info/wonderGrade + `MaplePet.java:166` 构造传参。**wonderGrade 在197不参与任何数值计算**（不影响宠物属性/能力），它的功能 = 封包给客户端显示品阶 + 月光宝宝 wonderGrade==6 特判 + 魔法宠物果实合成门槛。**结论：P宠(wonderGrade)的价值全在客户端展示与合成入口；本端083客户端pet包不解析该字段，补服务端字段客户端不显示=对用户零功能价值，属必须连客户端改的完整工程，非可独立交付的服务端缺口。**

## objective 完成度判定（round2）
- ② 脚本中心2入口+2脚本显示图标：**完成**（含坐骑图标解析链 Data/ItemData.cpp case90/91/99 修复，客户端 SHA 5976f30f 已部署 live；0199 时装坐骑可穿戴链已证）。
- ① P宠wonderGrade：**查明"原生功能价值=客户端展示+合成"，本端客户端不支持该字段，服务端单独补无功能价值**——需用户明确是否启动"客户端pet解析+UI改造"这一完整工程（含Photoshop出图/改包），否则不应补无展示的字段。坐骑时装0198/0199：**已按0199段接入脚本购买+图标；riding外观覆盖属客户端协议改造，同上**。
- 因此 objective① 的"补本端缺失逻辑"在"不改客户端协议"前提下已无更多可闭环内容；继续需新增授权（客户端协议+UI工程）。


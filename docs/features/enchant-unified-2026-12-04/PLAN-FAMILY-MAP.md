# G2 根因修复底层文档 — UIEnchantUnified 27 族 ↔ 服务端真实 action 权威映射

> 性质：**READ-ONLY 取证 + 详细开发文档**。本文是 G2「族 id 双表冲突」的修复底层依据，零产品文件修改（唯一新增文件即本文）。
> 时间：2026-12-04。真机状态：**未验**（未进行真机双击/发包点测，所有结论均为源码 / 文档 / orange-wz 只读取证）。
> 证据纪律：逐条 file:line；区分「源头事实」与「推断」；区分「服务端真实支持」与「自造协议」。禁止想象。

---

## 0. 一句话结论（顶层设计）

**一个 byte 字段被塞进了两套坐标系**：`EnhanceActionPacket` 的第 1 个字段 `action`（`Net/Packets/EnhancePackets.h:19`），在服务端是**操作语义**（1=红魔方…21=星力、22=火焰，`EnhanceHandler.java:76-102`），在客户端 UI 却被**当作面板族索引** `family`（`UIEnchantUnified.cpp:400-406` 把 `family` 原样当 action 发，`UIEnchantUnified.h:50` 明写「action = 族 id 1..27」）。

双击入口（`UIItemInventory.cpp:1130-1151` 等）是**按服务端 action 语义选号**的（5062006→3 白金、4001839→21 星力、5820000→18 物品罐…），发包号本身正确；但这个号被 UI 拿去索引 `FAMILIES[]` 面板表 → **发的包对、开的窗错**。修复方向不是改发包号，而是**拆开「操作 action」与「面板 family」两个字段/两套映射**。

---

## 1. 权威源裁决（先定"谁说了算"）

| 源 | 内容 | 权威性判定 | 证据 |
| --- | --- | --- | --- |
| `BeiDou-Server_s9` `EnhanceHandler.java:76-102` | action 1..22 常量定义 + `handlePacket:179-265` 全量分发 | **唯一 action 编码权威**（服务端实际执行逻辑，自造协议的落地实现） | 本文 §2 |
| `RecvOpcode.java:226` / `SendOpcode.java:395` | `ENHANCE_ACTION(0x371D)` / `ENHANCE_RESULT(0x371E)` | opcode 配对权威；证明是**自造协议**而非 192 原生 | `PacketProcessor.java:154` 注册 handler |
| `CONTRACT.md:1-3` | 明写「192 二进制加壳，原生 opcode/概率不可静态取证。本契约是**自造协议**（用户 D3=A 接受）」 | 20 族表（`:25-48`）**是设计基线，不是官方协议**；仅作历史对照，不可当权威 | 与服务端 1..22 实际实现对照见 §2 |
| `UIEnchantUnified.cpp:53-83` FAMILIES | 27 族 = Enchant.img 节点名（面板/资源坐标系） | **面板族权威**（资源节点命名），但**不是 action 权威** | `UIEnchantUnified.h:5-6` 声明来自 TMS280 `Enchant.json` dump |
| orange-wz 实测 live `Enchant.img` | 顶层**实际 14 节点** | 资源现状权威；证明 27 族中仅部分有真面板 | 本文 §3.2 |
| 192/TMS282 原生协议 | 二进制加壳不可静态取证（CONTRACT.md:3、FULL-AUDIT.md:27 G11） | **不可取证，不作为本次依据**；官方 action 编码无从核对 | 不臆造 |

**关键裁决**：既然是两端自造协议，服务端 `EnhanceHandler` 就是 action 编码的**事实标准**。不存在"官方 action 表"可供对照——任何声称"按 192 官方 action"的说法都无证据，禁止采信。

---

## 2. 服务端真实 action 全集（逐 action 语义 / 载荷 / 材料 / 消耗 / 结果）

协议（`EnhanceHandler.java:6-8, 135-141`，`EnhancePackets.h:11-24`）：
`C→S 0x371D` = `byte action | short cashSlot | int cashId | short equipSlot | short matSlot | byte mode`；
`S→C 0x371E` = `sendResult(...)`（`EnhanceHandler.java:1001-1007`），`result` 0=失败 / 1=成功（`:110-111`）。
`mode`：0=执行 / 1=预览 / 2=应用预览（`:104-107`）。所有族"先校验全部材料再动手、失败不消耗"（`:32`）。

| action | 常量名(`:line`) | 语义 | 载荷关键字段 | 材料/校验 | 消耗与结果 |
| --- | --- | --- | --- | --- | --- |
| 1 | CUBE_RED `:76` | 红魔方洗潜能 | equipSlot + cashSlot/cashId | 需有效 Equip（`:164`） | 5 条潜能按 red tier-up 重随（`:814,868-870`）+ 消耗现金道具 1（`:273,960-971`） |
| 2 | CUBE_BLACK `:77` | 黑魔方洗潜能 | 同上；mode=0/1/2 Before/After | 同上 | black tier-up（`:863`）；预览缓存 `:120,755-772` |
| 3 | CUBE_PLATINUM `:78` | 白金魔方，潜能拉满 | 同上 | 同上 | maxOut 高价值 option + potState=4（`:798-811`） |
| 4 | CUBE_ADDITIONAL `:79` | 附加魔方 | 同上 | 同上 | bonus 行走 ADDITIONAL tier-up（`:823-824`） |
| 5 | CUBE_WHITE `:80` | 白附加魔方，Before/After | 同上 | 同上 | 附加 tier-up + 预览缓存 |
| 6 | CUBE_MIRACLE `:81` | 通用神奇魔方 | 同上 | 同上 | maxOut（`:798`） |
| 7 | CUBE_HYPER `:82` | 超级魔方 | 同上 | 同上 | tierUpRates default→red（`:868-870`） |
| 8 | CUBE_HEXA `:83` | 六角魔方 | 同上 | 同上 | 同上（注释声明，`:11`） |
| 9 | CUBE_10TH `:84` | 10 周年巨大魔方 | 同上 | 同上 | 同上 |
| 10 | HAMMER_GOLD `:85` | 金锤（vicious +1、槽 +1） | equipSlot + cashId | 需 Equip；vicious<2（`:900`） | 按 HAMMER_SUCCESS_GOLD 概率（`:904-908`）；成功 setVicious+1/setUpgradeSlots+1（`:911-912`） |
| 11 | HAMMER_WHITE `:86` | 白金锤 | 同上 | 同上 | 必成功（HAMMER_SUCCESS_WHITE，`:904-905`） |
| 12 | POTENTIAL_STAMP `:87` | 潜能印章，补 1 条潜能 | equipSlot + cashId | 需 Equip；potential1..3 有空槽（`:924-933`） | 写 POTENTIAL_MAX 到空槽；满 3 条失败（`:935`） |
| 13 | ADDITIONAL_STAMP `:88` | 附加潜能印章 | 同上 | 需 Equip；bonus1..2 有空槽（`:938-945`） | 写 bonus 空槽；满 2 条失败 |
| 14 | STONE_PURIFY `:90` | 石净化 | cashId=5060023 | 净化石+混沌箱各≥1（`:332-337`） | 扣 2 产 1（权重池 `rollByWeight`，`:343-346`） |
| 15 | JEWEL_CRAFT `:91` | 宝石炼金 | cashId+matSlot | 同种宝石≥2、等级<S（`:360-377`） | 按 JEWEL_RATE 成功产高一级/失败返原级（`:381-384`） |
| 16 | SYNERGY `:92` | 协同机（2048402 默认关） | cashId+matSlot | 配方输入≥2（`:398-416`） | 2→1 权重池随机（`:420-422`） |
| 17 | SCROLL_SYNERGY `:93` | 卷轴协同（204 卷轴 2→1） | cashId | USE 页 204xxx 总数≥2（`:435-454`） | 扣 2 卷轴，产 1 不可交易神秘卷轴书（`:458-472`） |
| 18 | ITEM_POT `:94` | 物品罐（药水回血 120%） | cashSlot+cashId=200xxxx | 药水存在（`:483-497`） | 回 HP/MP×1.2 + 扣药水 1（`:509-512`）；容量/时效显式预留（`:515`） |
| 19 | MASTERPIECE `:95` | 神奇铁砧/大师作品 | cashId=5062400, equipSlot=功能件, matSlot=外形件 | 铁砧≥1、两件 Equip 同部位不同槽（`:536-562`） | 扣外形件+铁砧，产功能件本体；外观同步预留（`:567-574`） |
| 20 | SOUL_COLLECTOR `:96` | 灵魂收集（两分支） | cashId 碎片 或 equipSlot 武器+matSlot 魂 | 分支A 碎片≥10；分支B 武器+魂道具（`:588-616`） | A: 10 碎片→1 Boss 魂；B: setSoul+watk/matk+N（`:598-635`） |
| 21 | STAR_FORCE `:99` | 星之力强化（197 移植） | cashId=4001839, matSlot=statMode(0/1/2/3), equipSlot | 需 Equip（`:164`）；材料由 `StarForceHandler.apply` 校验 | 自带消耗+装备同步+Profile 刷新（`:189-198`）；跳过通用消耗（`:269`） |
| 22 | FLAME `:102` | 涅槃火焰/火花（197 移植） | cashId=5064501/5064502, matSlot=品质上限 | 火焰 id 合法+持有≥1（`:203-208`） | 扣 1→`FlameRollHandler.roll(equip,cap)`（`:212-223`） |

> 备注：CONTRACT.md:25-48 的旧 20 族表（1红/2黑/3白金/4附加/5白附加/6神奇/7超级/8六角/9十周年/10金锤/11白金锤/12潜能章/13附加章/14石净化…20灵魂）与服务端 1..20 **完全对齐**；服务端在此基础上**新增 21 星力、22 火焰**（`:97-102`，2026-11-25 移植）。旧表可信，但它是**自造协议设计表**，不是官方表。

---

## 3. UIEnchantUnified 27 族完整清单 + 资源现状

### 3.1 27 族清单（`UIEnchantUnified.cpp:53-83` FAMILIES，节点名逐字来自 TMS280 `Enchant.json`，`UIEnchantUnified.h:5-6`）

| family | 节点名 | 中文名 | cpp 标 live | orange-wz 实测 live 存在 | 族语义（来源：cpp:105-131 hint / 节点内部控件） |
| --- | --- | --- | --- | --- | --- |
| 1 | common | 通用 | true | ✅ | 导航页：内部仅 `backgrnd/enchantTypeList/commonButton`（无独立强化流程） |
| 2 | starForce | 星之力 | true | ✅ | `costMeso/costItem/superior/button_protectDestroy/button:confirm`（`Enchant.img/starForce`）|
| 3 | scroll | 卷轴 | true | ✅ | `costScroll/costTrace/layer:waitEquipTrace`（砸卷/痕迹） |
| 4 | bonusStat | 附加属性 | true | ✅ | 附加属性重设 |
| 5 | potential | 潜能 | true | ✅ | `tierUpgrade/ceiling/button:confirm1/confirm3`（潜能洗练） |
| 6 | additionalPotential | 附加潜能 | true | ✅ | 附加潜能重洗 |
| 7 | exceptional | 非凡 | true | ✅ | 非凡强化 |
| 8 | hammer | 锤子 | true | ✅ | `layer:costInvenBox/button:confirm`（锤子升级） |
| 9 | magicEnchant | 魔法强化 | true | ✅ | 魔法强化 |
| 10 | soulWeapon | 灵魂武器 | true | ✅ | `button:confirmEnchanter/confirmSoul/layer:waitEquipSoul`（装魂） |
| 11 | fullScreen_uni | 全屏-统一结果 | false | ❌ | 结果页（全屏） |
| 12 | fullScreen_hexa | 全屏-HEXA结果 | false | ❌ | 结果页（全屏） |
| 13 | none | 无 | true | ✅ | 空/占位（节点存在，语义=无强化） |
| 14 | traceTransfer | 痕迹转移 | true | ✅ | 痕迹转移 |
| 15 | accessoryAugment | 饰物强化 | true | ✅ | 饰物强化 |
| 16 | augmentInterchange | 强化互换 | true | ✅ | 强化互换 |
| 17 | fullScreen_starForce | 全屏-星力结果 | false | ❌ | 结果页（全屏） |
| 18 | fullScreen_returnScroll | 全屏-返回卷轴 | false | ❌ | 结果页（全屏） |
| 19 | fullScreen_bonusStat | 全屏-附加属性 | false | ❌ | 结果页（全屏） |
| 20 | fullScreen_potential | 全屏-潜能结果 | false | ❌ | 结果页（全屏） |
| 21 | fullScreen_additionalPotential | 全屏-附加潜能 | false | ❌ | 结果页（全屏） |
| 22 | effect | 特效 | false | ❌ | 特效资源（非独立面板） |
| 23 | particle | 粒子 | false | ❌ | 粒子资源（非独立面板） |
| 24 | sound | 音效 | false | ❌ | 音效资源（非独立面板） |
| 25 | costItemID | 消耗道具 | false | ❌ | 消耗道具配置（非独立面板） |
| 26 | descScroll | 卷轴说明 | false | ❌ | 卷轴说明（非独立面板） |
| 27 | fullScreen_additionalUni | 全屏-附加统一 | false | ❌ | 结果页（全屏） |

### 3.2 orange-wz 取证（方法/参数/原始结论）

- 端点 `http://127.0.0.1:10012/mcp`（端口实测 OPEN；`start-mcp.bat` 存在于 `E:/project/orange-wz/`）；DSH 当前工具表无 `mcp__orange_wz__*`，按 AGENTS.md 同一端点用 streamable-http 直连只读取证（`initialize` → `tools/call` → `unload_all`）。
- key：`tools/_gms_key_128.b64`（B64_LEN=172、解码 128B、HEAD `EwAAAFIAAAAqAAAAWwAAAAgA`）；IV：GMS `TSPHKw==`（`UIEnchantUnified.h:7` 声明 live 包为 GMS key）；`load_files(paths=["E:/MXD/BeiDou-Client-xy/Data/UI/Enchant.img"], key={name:"gms",userKeyBase64:…,ivBase64:"TSPHKw=="}, exclusive:false)` → `isError:false, loadedCount:1`。
- `list_children(rootPath=…, nodePath="/")` → **顶层实际 14 节点**：`common / none / starForce / scroll / bonusStat / potential / additionalPotential / exceptional / soulWeapon / traceTransfer / accessoryAugment / augmentInterchange / hammer / magicEnchant`。
- 内部控件抽样（坐实族语义）：`starForce`=`backgrnd,layer:waitEquip*,tab,layer:summaryBox,summaryStar,layer:costMesoBox,costMeso,layer:costItemBox,costItem,button_protectDestroy,button:confirm,layer:chanceTime,layer:superior`；`potential`=`…,ceiling,tierUpgrade,button:confirm1,button:confirm3,tab:cost,costWz2CubePoint,bossLayer`；`scroll`=`…,costTrace,costScroll,button:confirm`；`hammer`=`…,button:confirm,layer:costInvenBox`；`soulWeapon`=`…,button:confirmEnchanter,button:confirmSoul`；`common`=`backgrnd,enchantTypeList,commonButton`。
- 收口：`unload_all` → `ok:true, rootCount:0`。**全程只读，未 mutate/save**。
- 文档自相矛盾（证据链缺陷，需修）：`UIEnchantUnified.h:9-11` 称 12 根节点（旧记录）、`cpp:67` 称「27 类均有真资源」、orange-wz 实测 14 节点——三者不一致，**以 orange-wz 实测为准**。

---

## 4. 双击入口 action 来源逐条对照（`UIItemInventory.cpp`，GBK/混合编码，行号按原文件）

> 原文件 `IO/UITypes/UIItemInventory.cpp` 非纯 UTF-8（0xb8/0xa7 等非法字节），取证用 GBK+errors=replace 只读副本 `_xy_test_temp/ench-map-forensics/UIItemInventory.utf8.cpp` 定位行号，未改原文件。

| 双击分支(原文件 line) | 道具 | 传入 `emplace<UIEnchantUnified>(N)` 的 N | 服务端 action 语义(N) | UI 打开的族(N) | 判定 |
| --- | --- | --- | --- | --- | --- |
| :997 | 2590004~2590018 灵魂附魔石 | 20 | 20=灵魂收集 | 20=全屏-潜能结果页 | **错**：窗错（应为灵魂面板，却开全屏结果页） |
| :1012 | 2048403 卷轴协同 / 20484xx 协同机 | 17 / 16 | 17=卷轴协同,16=协同 | 17=全屏-星力页 / 16=强化互换 | **错**：窗错 |
| :1093 | 5820000/5820001 药水罐 | 18 | 18=物品罐 | 18=全屏-返回卷轴页 | **错**：窗错 |
| :1098 | 5821000 罐子扩充器 | 18 + node_override="PotEmbiggener" | 18=物品罐 | 节点覆盖救回，但 family 仍 18 | **部分对**：靠 override 显示，family 语义仍错 |
| :1114 | 5062001/2/3,5062101/2/3 灵魂 | 20 | 20=灵魂收集 | 20=全屏-潜能结果页 | **错**：窗错 |
| :1130 | 5062006/5062005 白金/惊人魔方 | 3 | 3=白金魔方 | 3=卷轴 | **错**：窗错（发对包、开卷轴窗） |
| :1131 | 5062010/5062090 黑/记忆魔方 | 2 | 2=黑魔方 | 2=星之力 | **错**：窗错 |
| :1132 | 5062503 白附加魔方 | 5 | 5=白附加 | 5=潜能 | **错**：窗错 |
| :1133 | 5062500/5062501 附加魔方 | 4 | 4=附加魔方 | 4=附加属性 | 表述接近但**族≠action 坐标系** |
| :1134 | 5530111/124/341 潜能印章 | 12 | 12=潜能印章 | 12=全屏-HEXA结果页 | **错**：窗错 |
| :1135 | 5530268/269/342 附加印章 | 13 | 13=附加印章 | 13=none | **错**：窗错 |
| :1136 | 5062400 神奇铁砧 | 19 | 19=大师作品 | 19=全屏-附加属性页 | **错**：窗错 |
| :1137 | 5060023 混沌净化石 | 14 | 14=石净化 | 14=痕迹转移 | **错**：窗错 |
| :1138 | 5064501/5064502 涅槃火焰 | 22 | 22=火焰 | 22=effect（资源族，非面板） | **错**：窗错 |
| :1139 | 其余 5062xxx | 6 | 6=通用神奇魔方 | 6=附加潜能 | **错**：窗错 |
| :1266 | 4001536/4036444/4001603~12 灵魂结晶/碎片(ETC) | 20 | 20=灵魂收集 | 20=全屏-潜能结果页 | **错**：窗错 |
| :1328 | 4001839 星星 | 21 | 21=星之力 | 21=全屏-附加潜能页 | **错**：窗错（截图"潜能/附加潜能窗"根因之一） |

**对照结论**：**所有分支传入的 N 都是"服务端 action 号"（按 CONTRACT 旧表+21/22 扩展选号，发包正确）**；但 UI 构造函数把 N 当 `family` 索引 27 族面板表，**绝大多数分支打开的是完全不相干的全屏结果页/占位族**。这就是 G2「双击打开都有问题」的真实机制。唯一"看起来对"的是 :1093/:1098 靠 `node_override` 手动指定了资源节点。

---

## 5. 正确映射表（27 族 → 服务端 action，逐族定性）

> 三分类：**【直连】**服务端已有 action 可直接对应；**【需新增】**服务端无对应 action，须新增；**【占位】**UI 族本身就是资源/结果页/导航，不该发 action。
> 注意方向：修复时**服务端 action 由"操作类型"决定（见 §4），UI 面板由"族"决定（见 §3）**，两者必须解耦，不能用一个数字互推。

| family | 面板语义 | 对应服务端 action | 分类 | 证据 / 说明 |
| --- | --- | --- | --- | --- |
| 1 common | 通用导航页 | — | 【占位】 | `common`=enchantTypeList 导航，不是操作流程；不发 action |
| 2 starForce | 星之力 | **21** | 【直连】 | `STAR_FORCE` `:99`；双击 4001839 已发 21（`:1328`），仅面板索引需按族=2 打开 |
| 3 scroll | 卷轴/痕迹 | —（砸卷走 `SCROLL_EQUIP`，卷轴协同走 17） | 【占位/旁路】 | CONTRACT.md:50「卷轴强化走已有 SCROLL_EQUIP，不在本契约」；`EnhanceHandler.java:433` 注释同理 |
| 4 bonusStat | 附加属性 | 4(CUBE_ADDITIONAL)/5(CUBE_WHITE)/13(附加印章) 之一 | 【直连·多选】 | 需按玩家放入的道具决定具体 action，不能由族唯一确定 |
| 5 potential | 潜能 | 1/2/3/6/7/8/9(魔方族) 或 12(潜能章) | 【直连·多选】 | 同上，action 由道具决定（`:1130-1139`）|
| 6 additionalPotential | 附加潜能 | 4/5(附加魔方) 或 13(附加印章) | 【直连·多选】 | 同上 |
| 7 exceptional | 非凡 | — | 【需新增】 | 服务端无 exceptional action（`:76-102` 全集无此项） |
| 8 hammer | 锤子 | **10 / 11** | 【直连·多选】 | 金锤/白金锤（`:85-86`）；注意 557 锤子双击当前走 `UIViciousHammer` 独立窗（G7），未进本面板 |
| 9 magicEnchant | 魔法强化 | — | 【需新增】 | 服务端无对应 action |
| 10 soulWeapon | 灵魂武器 | **20** | 【直连】 | `SOUL_COLLECTOR` 分支 B 装魂（`:607-635`） |
| 11 fullScreen_uni | 结果页 | — | 【占位】 | 全屏反馈资源，不发 action |
| 12 fullScreen_hexa | 结果页 | — | 【占位】 | 同上 |
| 13 none | 无 | — | 【占位】 | 节点存在但语义=无强化 |
| 14 traceTransfer | 痕迹转移 | — | 【需新增】 | 服务端无 traceTransfer action；`InheritActionPacket`（`:1030`）是另一条链，不在 EnhanceHandler |
| 15 accessoryAugment | 饰物强化 | — | 【需新增】 | 服务端无对应 action |
| 16 augmentInterchange | 强化互换 | **16**(SYNERGY) 仅语义近似 | 【需新增·勿混用】 | 服务端 16 是协同机（道具 2→1），非"强化互换"；不可直接映射 |
| 17 fullScreen_starForce | 结果页 | — | 【占位】 | 同上 |
| 18 fullScreen_returnScroll | 结果页 | — | 【占位】 | 同上；注意双击药水罐传的 18 是**服务端 ITEM_POT**，与本族同名数字纯属巧合 |
| 19 fullScreen_bonusStat | 结果页 | — | 【占位】 | 同上；5062400 铁砧传 19 是**服务端 MASTERPIECE**，同族数字巧合 |
| 20 fullScreen_potential | 结果页 | — | 【占位】 | 同上；灵魂传 20 是**服务端 SOUL_COLLECTOR**，巧合 |
| 21 fullScreen_additionalPotential | 结果页 | — | 【占位】 | 同上；星星传 21 是**服务端 STAR_FORCE**，巧合（截图错窗根因） |
| 22 effect | 特效资源 | — | 【占位】 | 非独立面板；5064501/2 火焰传 22 是**服务端 FLAME**，巧合 |
| 23 particle | 粒子资源 | — | 【占位】 | 非独立面板 |
| 24 sound | 音效资源 | — | 【占位】 | 非独立面板 |
| 25 costItemID | 消耗道具配置 | — | 【占位】 | 非独立面板 |
| 26 descScroll | 卷轴说明 | — | 【占位】 | 非独立面板 |
| 27 fullScreen_additionalUni | 结果页 | — | 【占位】 | 同上 |

**三类汇总**：
- 【直连】family 2→21(星力)、4/5/6→魔方/印章族多选、8→10/11(锤)、10→20(灵魂)，以及服务端 14/15/17/18/19/22（石净化/炼金/卷轴协同/物品罐/铁砧/火焰）在 UI 27 族里**没有专属面板**（当前靠 node_override 或错窗凑合）——这是"27 族面板表"与"22 action 操作表"天然不同构的客观事实。
- 【需新增】family 7(非凡)、9(魔法强化)、14(痕迹转移)、15(饰物强化)、16(强化互换)——服务端 EnhanceHandler 无对应 action；若要开这些面板须新增服务端 action + 逻辑，或明确标"仅预览/预留不发"。
- 【占位】family 1/11/12/13/17/18/19/20/21/22/23/24/25/26/27——结果页/资源/导航/无，不该发 action；其中 18~22 的族号与服务端 action 数字**纯属巧合撞号**，是本次冲突最危险的地方。

---

## 6. 端到端修复方案（file:line 级，按 G 编号）

> 本节是**后续实现**的详细修改点，本文不改代码。所有行号取自当前工作树（取证时点 2026-12-04）。

### G2（P0，本文档主目标）— 拆开 action 与 family 两字段
- **根因**：`UIEnchantUnified.cpp:400-406` `EnhanceActionPacket(family, …)` 把族号当 action 发；`UIEnchantUnified.h:50` 注释固化了错误等价。
- **改法（方案 A，推荐，最小协议改动）**：
  1. `UIEnchantUnified.h` 增加成员 `uint8_t action`（服务端操作号）与 `uint8_t family`（面板族），构造签名 `UIEnchantUnified(uint8_t action, uint8_t family, const std::string& node_override="")`。
  2. `UIEnchantUnified.cpp:400-406` 改发 `EnhanceActionPacket(action, …)`（`action` 由双击入口按道具传入，保持 §4 现有选号不变 → 发包行为不变）。
  3. 面板节点解析（`:188-255` 用 `resolved_node`）改按 `family` 取 `FAMILIES[]`，不再用 `action` 索引。
  4. `UIItemInventory.cpp` 各双击分支：`emplace<UIEnchantUnified>(服务端action, 面板族, node_override)`——按 §4/§5 双号传入。例：4001839 → `(21, 2)`；5062006 → `(3, 5)`；5820000 → `(18, 18 无专属面板→用 node_override 或空态)`。
  5. 修订 `UIEnchantUnified.h:50` 注释：「action=服务端操作号(1..22)，family=Enchant.img 面板族(1..27)，二者独立」。
- **改法（方案 B，协议加字段）**：`EnhanceActionPacket` 增加 `byte family` 一字段（`:19-24` 后），服务端 `EnhanceHandler.java:135-141` 同步读、`sendResult` 回传族供结果页定位。需双端同步，改动面大，除非需要服务端按族分流否则不选。
- **验收门禁**：G2 完成后逐条核对 §4 全部 17 分支「发包号不变 + 打开族正确」；服务端 `EnhanceHandler` 无需改动（方案 A）。

### G1（P0）— 面板内双击装备槽无响应
- 根因：FULL-AUDIT.md:17「UIEnchantUnified 类内无 doubleclick/send_cursor，只有 send_icon 拖放 + E 键」。
- 改法：`UIEnchantUnified.h` 声明 `void doubleclick(Point<int16_t>) override`；cpp 实现：命中 `item_lt..item_rb`（`:220-221`）装备槽区域时，从 `UIItemInventory` 读选中装备槽写入 `equip_slot`（参考 `:380-390` 现有 send_icon 逻辑），并清空旧 `cash_slot/cash_id` 防串料。真机点测前列为 P0 阻塞。

### G3（P1）— Esc 白名单
- 根因：FULL-AUDIT.md:19「ENCHANTUNIFIED 未进 Esc 白名单(UI.cpp:486-548)，靠 close_top_window 兜底」。
- 改法：在 `IO/UI.cpp:486-548` 的 Esc 白名单 switch 增加 `case UIElement::Type::ENCHANTUNIFIED` → `deactivate()`。低风险单点。

### G4（P1）— 确认按钮空长条
- 根因：cpp:223-229 — 资源无 `button:confirm` 时 fallback 到 `common/commonButton`，再失败造 `AreaButton`（无贴图/无文字）；空态 :250-251 同样是裸 AreaButton。orange-wz 实测多数族有 `button:confirm`（starForce/potential/scroll/hammer），但 common 无 → 空长条来自 fallback。
- 改法：确认按钮统一走 `MapleButton`（复用其他族现成的 `button:confirm` 帧），`try_maple_btn` 失败时用带文字的 `Text` 覆盖层标注「确认」，禁止裸 AreaButton 直接呈现。行号 `:228-229/:250-251`。

### G5（P1）— 重复双击重建实例导致已放装备归零
- 根因：FULL-AUDIT.md:21「无条件 remove+emplace(UIItemInventory.cpp:996/1092/1265/1327) 重建实例；仅 :1143-1148 一处幂等」。
- 改法：把所有 `remove+emplace<UIEnchantUnified>` 统一为 :1143-1148 的幂等模板（先 `get_element`，同 action+family+节点则 `makeactive()` 并保留 `equip_slot`）。覆盖 :997/:1012/:1093/:1098/:1114/:1266/:1328。

### G7（P0）— 双击 557 锤子无反应
- 根因：`Util/UiWindowOpen.h:21-27` — `open_window_gated` 在 `UiAssetResolve::usable(root)` 假时直接 `return false`，**跳过 emplace**；`UIItemInventory.cpp:1170` 双击 557 走此路径。
- 改法：锤子入口不依赖 `open_window_gated` 的资源门控（或先确保 `ViciousHammer` 资源节点可用）；改为与本面板一致的无门控 `emplace`，资源缺失走空态可见（`UIEnchantUnified.cpp:244-253` 模式）。行号 `UIItemInventory.cpp:1170` + `UiWindowOpen.h:21-27`。

---

## 7. 端到端文档补全大纲（后续执行顺序）

1. `docs/features/enchant-unified-2026-12-04/README.md`（新建）——统一面板最终实现逻辑：双字段模型、27 族↔22 action 映射表（引用本文 §5）、双击分派表（§4）。
2. `xy_docs/enchant-unified/需求文档.md` / `开发详细文档.md` / `测试文档.md`（按 skill 门禁 19）——业务流程现状 vs 目标、修改点清单、真机测试用例。
3. `notes/client-path.md`——live `E:\MXD\BeiDou-Client-xy\`、server `E:\project\BeiDou-Server_s9\`。
4. `evidence/`——本文 orange-wz 原始回包摘要（14 节点、内部控件）、服务端 action 常量截图级引用（`EnhanceHandler.java:76-102`）。
5. 旧文档 `ui004-enhancement-ui-port-2026-11/CONTRACT.md` 加「21/22 扩展 + 27 族面板表与 action 表非同构」勘误，不覆盖原文（历史证据链保留）。
6. 测试文档须逐条列 §4 全部双击分支「发包号 + 打开族 + 真机点测结果（未验标未验）」。

---

## 8. 验证门禁 + 风险与回滚

### 验证门禁（实现后逐条过）
| 门禁 | 检查 | 证据要求 |
| --- | --- | --- |
| 静态映射一致性 | §4 全部双击分支传双号、发 bit 不变 | grep `EnhanceActionPacket(` 第一参数==服务端 action |
| 编译 | 客户端 C++ 构建过；服务端 `mvn` 构建过（若改服务端） | 构建输出 |
| 服务端回归 | 不改服务端时无需；若方案 B 则跑 EnhanceHandler 单测 | 测试输出 |
| orange-wz 抽样 | 若动资源：改前 query、改后 verify、save_as 异路径、unload_all | MCP 回包 |
| 真机点测 | 17 个双击分支逐个：发包正确 + 面板正确 + 放装备不归零 + Esc 可关 + 557 锤子开窗 | 真机截图/日志；**未做不得宣称完成** |
| 文档同步 | §7 大纲文件齐全、CONTRACT 勘误落盘 | 文件清单 |

### 风险
- **最高风险**：方案 A 若 `action` 与 `family` 传错，会导致"发对包开错窗"变成"发错包"——必须逐分支双人核对 §4 表。
- **撞号混淆**：family 18~22 与 action 18~22 数字相同但语义无关（§5），代码里必须用不同变量名区分，禁止共用 `family` 变量。
- **27 族资源不齐**：live 实际仅 14 节点，其余族打开走空态（cpp:244-253）；不得因空态误判为 bug 而硬填 action。

### 回滚
- 方案 A 纯客户端改动：`git revert` 对应 commit 即恢复；服务端零改动 → 无服务端回滚风险。
- 若走方案 B（协议加字段）：须**同时回滚客户端 + 服务端**，否则旧客户端发的 12 字节包会被新服务端按 13 字节读错 → 全族失效；故除非硬需求不选 B。
- 资源若被动：保留改前 SHA（`live Enchant.img` 4,154,034 B）与 staging 副本，原子替换回滚。

---

## 9. 本文证据清单（可复核）

| 结论 | 证据 |
| --- | --- |
| 双表冲突机制 | `UIEnchantUnified.cpp:406` + `UIEnchantUnified.h:50` + `EnhanceHandler.java:76-102` |
| 服务端 action 1..22 全集 | `EnhanceHandler.java:76-102,179-265`（逐族实现 `:325-637,750-949`） |
| 协议 opcode 自造定性 | `CONTRACT.md:1-3`；`RecvOpcode.java:226`；`SendOpcode.java:395`；`PacketProcessor.java:154` |
| 27 族清单 | `UIEnchantUnified.cpp:53-83`（源 `UIEnchantUnified.h:5-6` 的 TMS280 Enchant.json） |
| live 仅 14 节点 | orange-wz `list_children(nodePath="/")` 实测（GMS IV TSPHKw== / 128B key） |
| 双击 17 分支选号 | `UIItemInventory.cpp:997,1012,1093,1098,1114,1130-1139,1266,1328`（混合编码副本定位） |
| G1/G3/G4/G5/G7 | `FULL-AUDIT.md:17,19,20,21,23`；`UIEnchantUnified.cpp:223-229,250-251`；`Util/UiWindowOpen.h:21-27` |

> **真机未验声明**：本文全部结论为源码 / 文档 / orange-wz 只读取证，未进行任何真机双击、发包、点测；所有"修复方案"均为待实现的详细设计，需按 §8 门禁验证后方可宣称完成。

# 全装备槽位可用性校验 · 只读取证报告（2026-12-02）

> 性质：**只读取证，未改任何代码**。真机未验——所有结论为 IDB 反汇编 + 源码行号级证据，未经客户端/服务端实机点测。

取证范围：
- Angel v83 IDB：`E:/MXD/反编译IDA/v83/`Angel.i64`（IDA MCP 13337，`server_health` 实证 imagebase=0x400000、Hex-Rays 就绪、输入 `C:\Users\Admin\Desktop\v83 Server\`Angel.exe`）。
- BeiDou-Server_s9：`E:/project/BeiDou-Server_s9/gms-server/src/main/java/`。
- MinMS：`E:/project/MinMS/src/client/`（C++ 客户端；所谓 106 个 .java 全在 `third_party/oboe` 示例，与穿戴无关）。

---

## 1. Angel IDA 全量可用性文案与穿戴前置函数

### 1.1 方法学（为何不能用"字符串 0 命中"下结论）

- `entity_query(kind=strings, regex=SP_87|SP_88|...)` → data=[]，total=0；`entity_query(kind=names/globals, filter=SP_87*)` → data=[]。
  **不代表没有**：Hex-Rays 反编译中 SP 编号是**枚举常量显示名**（`v105 = SP_878_...`），不是 IDB strings/names 实体。
- `search_text(pattern="SP_8")` 全库扫描返回 `cancelled:true, n=0`（大 .text 段扫描被工具 deadline 取消）。
- 正确抓手：符号枚举 → `entity_query(functions)` 拿 CDraggableItem 全部 13 个函数 → `decompile` 拿带 `/*0xNNNN*/` 地址锚点的伪码 → 逐条提取 SP 赋值与触发条件。

### 1.2 CDraggableItem 函数表（entity_query 实证）

| 函数 | 地址 | 大小 |
| --- | --- | --- |
| `OnDropped@CDraggableItem` | 0x4ef140 | 0xbe5 |
| `OnDoubleClicked@CDraggableItem` | 0x4efd25 | 0x1020 |
| `GetOffEquipItem@CDraggableItem` | 0x4f11b4 | 0x7a4 |
| `WearEquipItem(CUIEquip*,CUIItem*,JJ)` | 0x4f1a93 | 0xd4 |
| `WearEquipItem(JJ)` ← **主穿戴校验** | 0x4f1c2d | 0xfd6 |
| `MoveItemSlot@CDraggableItem` | 0x4f3057 | 0xed |
| `ThrowItem@CDraggableItem` | 0x4f31a5 | 0x70f |
| `MapFuncKey@CDraggableItem` | 0x4f38f4 | 0x303 |
| `UnmapFuncKey@CDraggableItem` | 0x4f3bf7 | 0x1c6 |
| `PutItem(TradingRoomDlg)` | 0x4f3ef4 | 0x188 |
| `PutItem(PersonalShopDlg)` | 0x4f41b9 | 0x196 |
| `MoveItemToInventory` | 0x4f4b49 | 0x6e |
| `CanPerformAction@CDraggableItem` | 0x4f5697 | 0x66 |

### 1.3 全量 SP 文案 → 触发地址 → 归属函数（WearEquipItem@0x4f1c2d 反编译原文）

| SP 编号 | 文案（枚举名直译） | 触发地址 | 归属函数 | 触发条件 / 槽位 a3 |
| --- | --- | --- | --- | --- |
| SP_5454 | THIS_ITEM_CAN_ONLY_BE_EQUIPPED_ON_EVAN | 0x4f1d41 | WearEquipItem | 职业前缀 22xx 或 2001 才允许 1000–1003 段（Evan 限定） |
| SP_5223 | YOU_CAN_ONLY_BE_EQUIPPED_WITH_1_UNIQUE_EQUIPPED_ITEM | 0x4f1d8b | WearEquipItem | `IsOnlyEquipItem(Data) && IsEquiped(Data)`，WZ `onlyEquip` 属性（@0x5d4c4d） |
| SP_878 | YOU_CANNOT_CHANGE_YOUR_EQUIPMENT_ON_THIS_MAP | 0x4f1e4e | WearEquipItem | `ForcedStat::IsForced(v123+2947)`；卸装同文案 @0x4f1368 |
| SP_4266 | YOU_MAY_ONLY_EQUIP_ONE_WEDDING_RING | 0x4f2142 | WearEquipItem | 1112803/06/07/09 已装备同类；卸装 @0x4f1569 |
| SP_869 | ONLY_ONE_COUPLE_RING_CAN_BE_EQUIPPED | 0x4f2012 | WearEquipItem | 11120 系列已装备；卸装 @0x4f141b |
| SP_870 | YOU_MAY_ONLY_EQUIP_ONE_FRIENDSHIP_RING_AT_A_TIME | 0x4f2083 | WearEquipItem | 11128 系列已装备；卸装 @0x4f14be |
| SP_871 | YOU_NEED_TO_EQUIP_YOURSELF_WITH_AN_ITEM_TO_USE_IT | 0x4f2192 | WearEquipItem (a3==11) | 1700000 段（盾类）且当前盾槽 `v40==0` → 需先装备基础盾 |
| SP_875 | THIS_ITEM_IS_NOT_AVAILABLE_WITH_THE_WEAPON_YOURE_CURRENTLY_USING | 0x4f21b6 | WearEquipItem (a3==11) | `!IsAbleToStickWithWeapon(EquipItem, 当前武器)` |
| SP_876 | YOU_MAY_NOT_USE_THE_ITEM_WITH_THE_CASH_ITEM_YOURE_CURRENTLY_EQUIPPED_WITH | 0x4f2271 | WearEquipItem (a3==11, 非 16/17 段) | `!IsAbleToStickWithWeapon(当前cash装, Data)` |
| SP_872 | YOU_ARE_ABLE_TO_USE_THIS_ONLY_WHEN_YOU_ARE_WEARING_A_SHIELD | 0x4f2301 | WearEquipItem (a3==10) | cash 盾类且当前盾槽 `v56==0` → 需已装备盾 |
| SP_879 | YOU_DO_NOT_CURRENTLY_HAVE_A_PET_THAT_IS_ALIVE | 0x4f2612 | WearEquipItem (宠物槽组) | `(v132[1975]+N)==0` 或 `...+16)==0`（无 summoned/活宠物） |
| SP_880 | THE_PET_IS_UNABLE_TO_WEAR_THE_EQUIPMENT | 0x4f27b4 | WearEquipItem (宠物槽组) | `!IsItemSuitedForPet(EquipItem, 宠物ID)` |
| SP_877 | THIS_ITEM_CANNOT_BE_EQUIPPED_WITH_YOUR_CURRENT_PET | 0x4f290f | WearEquipItem (宠物槽组) | `!IsAbleToEquip` 且 is_correct_bodypart(14) 或宠物不匹配 |
| SP_868 | YOUR_STATS_ARE_TOO_LOW_TO_EQUIP_THIS_ITEM | 0x4f2923 | WearEquipItem (通用) | `!IsAbleToEquip(性别/等级/职业/STR/DEX/INT/LUK/人气/…)` |
| SP_873 | YOU_MUST_HAVE_A_TAMED_MONSTER_IN_ORDER_TO_EQUIP_THIS | 0x4f295b | WearEquipItem (a3==18) | `*(v128+24)!=0 && *(*v134+379)==0`（鞍已占但无驯服怪） |
| SP_874 | YOU_MUST_BE_EQUIPPED_WITH_A_SADDLE_TO_EQUIP_THIS | 0x4f2a1a | WearEquipItem (a3==19) | `*(v128+24)!=0 && *(*v134+387)==0`（座骑已占但无鞍） |
| SP_3818 | YOU_CAN_RIDE_THE_TAMED_CASH_MONSTER_WHEN_IT_IS_EQUIPPED_WITH_A_CASH_SADDLE | 0x4f29c0 / 0x4f2a91 | WearEquipItem (a3==18/19) | cash 坐骑/鞍的 `IsItemSuitedForTamingMob` 不匹配（chatlog 而非 modal） |
| SP_867 | YOU_CANNOT_TRADE_THIS_ITEM_AFTER_EQUIPPING_DO_YOU_STILL_WISH_TO_EQUIP | 0x4f2b0b | WearEquipItem (通用) | `sub_5D57BC(Data)` 且未确认 → YesNo 确认框 |
| SP_266 | YOU_CANT_DO_IT_RIGHT_NOW_CATCH_YOUR_BREATH_AND_THEN_TRY_AGAIN | 0x4f56bc | CanPerformAction@0x4f5697 | `(CUserLocal+1388)>0` 冷却中 |
| SP_66 | YOU_CANT_DO_IT_ONCE_YOURE_DEAD | 0x4f56db | CanPerformAction@0x4f5697 | `(CUserLocal+1392 & 0xFFFFFFFE)==0x12` 死亡 |

来源：`angel-corewindow-facts.md:386-402` 给出归属 CDraggableItem 的 SP 清单；上表触发地址全部来自 IDA MCP `decompile(0x4f1c2d)` / `decompile(0x4f5697)` 返回伪码的 `/*0x...*/` 锚点。其他重载 `WearEquipItem@0x4f1a93` 是薄封装：只做 `is_correct_bodypart` 后转调主函数（0x4f1b57）；`MoveItemSlot@0x4f3057` 只做 `CanSendExclRequest` + 坐标解析 + 槽位不同检查；`GetOffEquipItem@0x4f11b4` 复用 SP_878/869/870/4266 + is_correct_bodypart。

### 1.4 底层判定函数（符号 + 反汇编实证）

| 函数 | 地址 | 语义 |
| --- | --- | --- |
| `EQUIPITEM::IsItemSuitedForTamingMob` | 0x4b1113 | 自身 itemId/10000==191（鞍）&& 目标/10000==190（驯服怪）&& `(this+72) & (1<<(a2%100))` 位图 → 鞍/坐骑 ID 段与位掩码绑定 |
| `EQUIPITEM::IsAbleToStickWithWeapon` | 0x46d39c | 自身/100000==17（170xxxx 盾/副手段）&& `(1<<sub_46D3DB(a2)) & (this+116)` → SP_875 武器兼容位图 |
| `EQUIPITEM::IsItemSuitedForPet` | 0x46d408 | 自身/10000==180（宠物装备）&& 目标/10000==500（宠物）&& 128 位位图 `setBitNumber(a2%1000)` → SP_880 |
| `CItemInfo::IsAbleToEquip` | 0x4f2cee | 性别/等级/职业/STR/DEX/INT/LUK/人气 等综合（主函数 @0x4f28b0 调用）→ SP_868/877 |
| `CItemInfo::IsOnlyEquipItem` | 0x5d4c4d | 读 WZ `SP_5110_ONLYEQUIP` 属性 → SP_5223 |
| `CItemInfo::GetExclusiveWeaponShieldBodyPart` | 0x4f2f55 | 武器/盾互斥槽位计算（@0x4f2376 调用） |
| `CItemInfo::GetExclusiveClothesBodyPart` | 0x4f2fdc | 上下衣互斥槽位计算（@0x4f2385 调用） |

主函数内部双向坐骑/鞍校验（反汇编原文）：a3==18 分支 `IsItemSuitedForTamingMob` @0x4f1eac / @0x4f1fa4；a3==19 分支 @0x4f1f51 / @0x4f1fa4。宠物槽组：a3==14/30/38 走 `GetActivePetItemSlot(0/1/2)`（@0x4f241f/0x4f244e/0x4f2497），再按槽位 `v132[1975]+{1,3,5}` 判宠物存在/存活，再 `IsItemSuitedForPet` @0x4f25da。

---

## 2. 槽位 → 前置条件 → 拒绝文案 映射表（原生）

| 槽位 a3（BP） | 原生前置条件 | 拒绝文案 | 触发地址 |
| --- | --- | --- | --- |
| 通用 | Evan 职业前缀限制（1000–1003 段） | SP_5454 | 0x4f1d41 |
| 通用 | WZ `onlyEquip` 唯一装备未占用 | SP_5223 | 0x4f1d8b |
| 通用 | 当前地图非强制换装限制 | SP_878 | 0x4f1e4e |
| 通用 | 等级/属性/人气/性别/职业满足 | SP_868 | 0x4f2923 |
| 通用 | 装备后不可交易确认（YesNo） | SP_867 | 0x4f2b0b |
| 戒指（11120/11128/1112803 系列） | 唯一情侣/友谊/结婚戒指 | SP_869/870/4266 | 0x4f2012/0x4f2083/0x4f2142 |
| **10（盾 SHIELD）** | cash 盾需已装备盾 | SP_872 | 0x4f2301 |
| **11（武器 WEAPON）** | 170xxxx 盾/副手需先有基础盾 + `IsAbleToStickWithWeapon` 对当前武器兼容；cash 装备冲突另判 | SP_871 / SP_875 / SP_876 | 0x4f2192 / 0x4f21b6 / 0x4f2271 |
| **18（TAMED_MOB 坐骑）** | 需有驯服怪（且鞍/坐骑位图匹配） | SP_873 / SP_3818 | 0x4f295b / 0x4f29c0 |
| **19（SADDLE 鞍）** | 需已装备鞍（且鞍/坐骑位图匹配） | SP_874 / SP_3818 | 0x4f2a1a / 0x4f2a91 |
| **宠物装备 14/21–48（BP 组）** | 需有活着的召唤宠物 + `IsItemSuitedForPet` + `IsAbleToEquip` | SP_879 / SP_880 / SP_877 | 0x4f2612 / 0x4f27b4 / 0x4f290f |

客户端穿戴链路：`OnDoubleClicked@0x4efd25` → `WearEquipItem(CUIEquip*,CUIItem*,JJ)@0x4f1a93`（仅 is_correct_bodypart）→ `WearEquipItem(JJ)@0x4f1c2d`（全部前置校验）→ `CWvsContext::SendChangeSlotPositionRequest` @0x4f2b84。卸装链路 `GetOffEquipItem@0x4f11b4` 独立实现相同戒指唯一性 + 地图限制 + 互斥槽位计算。

---

## 3. BeiDou-Server_s9 服务端

### 3.1 `canWearEquipment(Character, Equip, int dst)` 全文

文件：`E:/project/BeiDou-Server_s9/gms-server/src/main/java/org/gms/server/ItemInformationProvider.java:1987-2064`（叠代重载 `:1893-1967` 用于登录时批量穿装备，同样只有等级/属性/人气）。

| 行号 | 校验内容 |
| --- | --- |
| 1990-1993 | 婚礼戒指：仅 `hasJustMarried()` 时拒绝（地图限制，唯一一处接近 SP_878 的语义，但仅针对婚戒） |
| 1995-2008 | `EquipSlot.getFromTextSlot(islot).isAllowed(dst, isCash(id))` → 槽位类型归属；不匹配时 `equip.wear(false)` + GM 黄字 + `PACKET_EDIT.alert` + 日志（**这是"拒绝"，不是前置条件**） |
| 2010-2013 | GM/SUPERGM 短路直接通过 |
| 2030-2051 | `reqLevel`/`reqDEX`/`reqSTR`/`reqLUK`/`reqINT`/`reqPOP` 对角色属性 |
| 2054-2063 | 不满足时 `dropMessage(1,"你的属性或等级不足以装备此物品。")` + return false；满足 `equip.wear(true)` |

**结论：零坐骑/鞍/驯服怪/宠物存活/武器兼容/盾前置/地图换装/唯一戒指校验**（婚戒地图限制除外）。

### 3.2 `equip(Client, short src, short dst)` switch 全 case

文件：`.../client/inventory/manipulator/InventoryManipulator.java:532-937`。

| 行号 | 分支 | 性质 |
| --- | --- | --- |
| 542-553 | 性别限制（配置开关 `use_equipment_gender_limit`） | 前端配置门，非原生前置 |
| 554-560 | `canWearEquipment` + 探险家/骑士团坐骑互斥（`isExplorerMount/isCygnusMount`） | 唯一"坐骑相关"校验，仅职业互斥，**非驯服怪/鞍校验** |
| 611-622 | `case -6`：脱下整体上衣时若下衣是 overall 则自动卸 | **自动卸冲突** |
| 623-633 | `case -5`：穿上整体上衣时若下衣是 overall 则自动卸 | **自动卸冲突** |
| 634-644 | `case -10`：装武器时若已有双手武器则自动卸 | **自动卸冲突** |
| 645-655 | `case -11`：装双手武器时若已有盾则自动卸 | **自动卸冲突** |
| 656-660 | `case -18`：坐骑槽 `chr.getMapleMount().setItemId(source.getItemId())` | **仅赋值，零前置校验**（漏洞点：无驯服怪/鞍校验） |
| 无 `-19` case | 鞍槽无特殊处理 | **完全无校验** |
| 无宠物装备 case | BP14/21–48 走 PET_EQUIP 槽位归属 | **完全无宠物存活/兼容性校验** |

### 3.3 `EquipSlot.isAllowed`（唯一槽位准入）

文件：`.../constants/inventory/EquipSlot.java:126-142`。`PET_EQUIP` → `isPetEquipStorageSlot`（:97-116）；其他精确匹配 `allowed[]`，cash 镜像由 `allow-100` 推导；注释 :118-125 明确禁止恢复 catch-all（S10「帽子装备到宠物」事故）。**只有槽位归属，无条件语义。**

### 3.4 服务端全局搜索结论

`grep -rn 'isItemSuitedForTaming|isSaddle|IsAbleToStick|tamedMob'` 全 `gms-server/src/main/java` → 零命中。`getMapleMount()` 命中处（PacketCreator.java:2304/2399-2405/3217, PlayerLoggedinHandler.java:543, UseMountFoodHandler.java:48, Character.java:4018/7271-7274/7352-7359）均为显示/存档/疲劳逻辑，**非穿戴前置校验**。

---

## 4. MinMS 客户端

| 文件:行号 | 内容 | 前置校验 |
| --- | --- | --- |
| `src/client/IO/UITypes/UIItemInventory.cpp:320-357` | 双击穿戴：itemId/10000∈[180,183] → `PetEquipItemPacket`；否则 `EquipItemPacket` | **无**（仅分流宠物装备） |
| `src/client/IO/UITypes/UIItemInventory.cpp:947-981` | 拖拽到装备槽：`is_pet_equip(eqslot)` → PetEquipItemPacket；否则 `eqsource==eqslot` → EquipItemPacket | **无**（仅槽位一致性） |
| `src/client/Character/Inventory/Inventory.cpp:566-599` | `find_equipslot`：WZ `get_eqslot()` + 宠物装备段分流 + 戒指层选择 | **无**（纯映射） |
| `src/client/Net/Packets/InventoryPackets.h:68-101` | `EquipItemPacket` / `PetEquipItemPacket` 仅构造 MoveItemPacket | **无** |
| `src/client/IO/UITypes/UIEquipInventory.cpp:78-79` | TAMEDMOB/SADDLE 有 icon position（UI 显示层） | 仅布局，无校验 |
| `src/client/IO/UITypes/UIEquipInventory.cpp:203-237` | 宠物 HP/MP 药槽 disabled 态（显示层） | 仅显示态，非穿戴前置 |

MinMS 是纯客户端（无 Java 服务端；106 个 .java 全在 `third_party/oboe` 测试 App）。**显示层与发包层均无对应原生前置校验**，仅宠物装备/普通装备的槽位分流。

---

## 5. 完整缺口台账

| 槽位 | 原生条件（Angel） | 服务端 s9 现状 | MinMS 现状 | 要补什么 |
| --- | --- | --- | --- | --- |
| 通用 onlyEquip | WZ `onlyEquip` 唯一装备（SP_5223@0x4f1d8b） | 无 | 无 | s9 canWearEquipment 加 `onlyEquip` 属性校验 + 提示；MinMS 显示层可选 |
| 通用 地图限制 | `ForcedStat::IsForced`（SP_878@0x4f1e4e） | 无（仅婚戒 hasJustMarried :1990） | 无 | s9 加地图 forced 标记判定（需确认服务端是否有对应字段） |
| 通用 属性不足 | `IsAbleToEquip`（SP_868@0x4f2923） | **已有**（:2030-2061） | 无（不发包前拦） | 服务端已闭环；MinMS 可选显示层提示 |
| 通用 不可交易确认 | `sub_5D57BC` + YesNo（SP_867@0x4f2b0b） | 无 | 无 | 纯客户端交互，服务端无需补；MinMS 可选确认框 |
| 戒指唯一性 | 11120/11128/1112803 系列互斥（SP_869/870/4266） | 无 | 无（仅戒指层选择 Inventory.cpp:582-594） | s9 加戒指 ID 系列唯一校验；MinMS 显示层可选 |
| EVAN 限定 | 职业前缀 22xx/2001（SP_5454@0x4f1d41） | 无 | 无 | s9 如需对齐原生则加职业段校验 |
| **10 盾** | cash 盾需已装备盾（SP_872@0x4f2301） | 无 | 无 | s9 加"装备 cash 盾时盾槽非空"校验；MinMS 显示层可选 |
| **11 武器/副手** | 需先有基础盾 + `IsAbleToStickWithWeapon@0x46d39c` 位图兼容（SP_871/875/876） | 仅"装双手武器自动卸盾"(:645-655)，**无兼容位图校验** | 无 | s9 加 170xxxx 段与当前武器的兼容位图（需 WZ `weaponStick`/类似字段）；MinMS 可选 |
| **18 坐骑/驯服怪** | 需驯服怪 + `IsItemSuitedForTamingMob@0x4b1113`（191/190 ID 段 + 位图），SP_873/3818 | `case -18` 仅 `setItemId`(:656-660)，**零校验**；探险家/骑士团互斥 :557-560 不算 | 无（UI 有 icon :78） | s9 加 `getMapleMount()!=null` + 鞍/坐骑 ID 段位图校验；MinMS 显示层可拦 |
| **19 鞍** | 需已装备鞍 + 同上位图，SP_874/3818 | **无 -19 case，零校验** | 无（UI 有 icon :79） | s9 加鞍槽非空 + 位图校验 |
| **宠物装备 14/21–48** | 需活宠物 + `IsItemSuitedForPet@0x46d408`（180/500 ID 段 + 128 位图）+ `IsAbleToEquip`，SP_879/880/877 | `PET_EQUIP` 仅槽位归属（EquipSlot.java:97-116/127-129），**零存活/兼容校验** | 无（仅 pet_index 分流 :333-352/952-971） | s9 加宠物存活 + `IsItemSuitedForPet` 等价位图校验；MinMS 显示层可拦 |
| 上下衣互斥 | `GetExclusiveClothesBodyPart@0x4f2fdc` | **已有自动卸**（:611-633，语义等价但方式不同） | 无 | 服务端已闭环（自动卸替代拒绝） |
| 双手武器/盾互斥 | `GetExclusiveWeaponShieldBodyPart@0x4f2f55` | **已有自动卸**（:634-655） | 无 | 服务端已闭环（自动卸替代拒绝） |

### 真机未验声明

本报告**未做任何真机点测**：未启动 Angel 客户端、未启动 s9/MinMS、未发包验证任何拒绝文案。所有"漏洞"结论是源码/反汇编静态证据层面的**缺失认定**，不等同线上实际可利用性结论（例如服务端可能有未发现的包层拦截面，或客户端 UI 天然阻止某些操作）。要转成"可复现漏洞"需在实机发包（如直接构造 -18/-19/宠物槽 MoveItemPacket）验证。

---

## 附：本次执行的只读命令与证据文件

- IDA MCP：`initialize` → `server_health`（idb_path=`E:\MXD\反编译IDA\v83\`Angel.i64`）→ `tools/list` → `entity_query(functions, regex=CDraggableItem.*)` → `decompile(0x4f1c2d/0x4f1a93/0x4f11b4/0x4f5697/0x4f3057)` → `lookup_funcs`/`decompile` 判定函数。
- 反编译落盘（临时证据，可删）：`E:/project/_decomp_0x4f1c2d.json` 等、`E:/project/_chk_*.json`、`E:/project/_lookup_checks.json`。
- 源码读取：`ops_inspect_local_file` 读 s9 `InventoryManipulator.java:500-699`、`ItemInformationProvider.java:1880-2085`、`EquipSlot.java:19-154`、MinMS `UIItemInventory.cpp:320-364/945-984`、`Inventory.cpp:560-619`、`UIEquipInventory.cpp` grep。

# 现金装备 + 技能 Tooltip + 一批 UI/资源问题（2026-11-29/30）

> 用户批量反馈多轮问题，按「点到面、一次性改完」要求合并处理。
> 证据：源码 + MinMS 原生参考 + orange-wz/nx 资源实测 + 截图逐像素量测（PIL）；**未真机点测**。
> 本批 HEAD 基线 `9a97c2bd` 之后；并行会话 nxcache-perf 期间构建活跃，产物独立目录隔离。

## A. 现金装备穿戴替换普通装备 —— 客户端 BUG（原生是独立镜像槽共存）
**原生**：普通装备 `-BP`、现金装备 `-(100+BP)`（CASH_OFFSET=100），同 BodyPart 不同层共存。
- `MinMS/.../InventoryPackets.h:68-81`、`Equipslot.h:75-77`、`CharLook.cpp:52-70`。
- s9 服务端 `EquipSlot.java:126-142 isAllowed()` 的 `slot==allow-100` 已支持现金镜像位，无需改服务端。
**修复**：`Net/Packets/InventoryPackets.h` `EquipItemPacket(src,dest,bool cash=false)` → `-(wire_bodypart(dest)+(cash?100:0))`；
`Data/EquipData.{h,cpp}` 加 `is_cash()`；3 个主穿戴入口传 cash（`UIItemInventory.cpp:884/1511/2246`，用 `EquipData::get(item_id).is_cash()` 或 ItemIcon 的 `cashitem`）。
特殊装备窗（addon/android/totem/mysticbadge/equip inventory）保持默认 false。
**预留 P1（未做，高风险）**：`CharLook.cpp:25-38` 忽略 `maskedequips` + `CharEquips.h:71` 每槽单指针 → 现金外观覆盖普通外观。需真机验证后再做双层。

## B. 现金图标角标 —— 原生有，当前端缺（已修）
原生 MinMS `Icon.cpp:30-39,55-78` 在 32×32 格右下叠 `UI/CashShop.img/CashItem/0`（13×13, origin(12,12)）。
资源实测：`UI.nx` 的 `CashShop.img/CashItem/0` = 13×13 bitmap ✅。
修复：`IO/Components/Icon.{h,cpp}` 加 `cash` 成员 + `set_cash()` + `draw()` 叠角标；
`UIItemInventory.cpp:616`、`UIEquipInventory.cpp` 设置（`ItemData::is_cashitem()`）。

## C. 技能 Tooltip 三项（已修，`IO/Components/SkillTooltip.cpp`）
1. 标题未居中：`name` CENTER（:132）但 draw x=102（左对齐残留）→ 改 `TITLE_CENTER_X=155`（框体中心）。
2. 未国际化：`[Master/Current/Next Level]` 硬编码 → `locale/{zh-CN,en-US}.ini` 加 `skilltooltip.master/current/next`，改 `Locale::format`。
   （描述正文来自 String.nx，数据侧若为英文 C++ 不改——非本轮范围。）
3. 贴底无留白：leveldesc 的 +11 泄漏 + 背板顶 -6/底 +14 不对称 → 背板顶底各 12px（`EquipTooltip` 同口径），leveldesc 去 +11。

## D. 重新登录自动整理背包？—— 无此代码路径（如实答复，未改代码）
服务端 `Character.java:7128-7136` 按 DB position 原样装载（`addSlotFromDB` 用 position 作 key）；
客户端 `Inventory.cpp:195-201` 用 `std::map<int16_t,Slot>` 按绝对槽位存，无 sort。
登录流程无任何 SortItemsPacket/GatherItemsPacket dispatch（仅 `UIItemInventory.cpp:704/710/1435/1440` 显式整理键触发）。
结论：是**上次会话显式整理过并落库**（`InventorySortHandler` 压实 1..N + `ItemFactory:362` 持久化），重登按槽位显示，观感像"自动整理"。DB 只读快照显示槽位已压实 1..N 且稳定。

## E. 飞镖/高版本箭矢图标 —— 资源未同步（脚本备好，待用户关客户端后执行）
截图道具实证 = **2070023 火焰飞镖**（String.nx 的 name/desc 逐字匹配）。
`ItemTooltip.cpp:65-67/131-136` 用 `ItemData::get(id).get_icon()`，空贴图则画空灰框无降级。
orange-wz + nx 实测：live `Item/Consume/0207.img` 只有 02070000..02070018，**02070023/24/25 节点整条缺失**（String 文案有 → 故有名字没图标）；
`0206.img` 同样缺 2060008..2060011、2061005/6/9。根因＝高版本 Item 美术节点未同步，代码无法修复。

**资源源全端搜索结论（orange-wz 只读实测）**：192/095/186/**BeiDou-Client_S9** 都有这些节点且有真像素。
最省事源 = `E:\MXD\BeiDou-Client_S9\Data\Item\Consume\{0207,0206}.img`（GMS key + TSPHKw==，与 live 同规格，**无需换 key**）。
例外：`2061005`/`2060007` 本地所有源都无 → 只能走小册子 `https://mxd.dvg.cn/dbsource/icon/item/<id>.png`。
小册子 API 直连需签名（`bad_signature`），须经页面搜索框；历史流程见 `docs/features/server197-full-port-2026-11/notes/item-icons-booklet-2026-11-26.md`。

**已执行（用户关客户端后，2026-11-30 00:50+）**：
- `tools/_sync_dart_arrow_icons.py`：从 S9 源补 0207.img 6 个（02070019/20/21/23/24/25）、0206.img 6 个（02060008/09/10/11、02061006/09），全 ALL OK、重载验证通过、备份 `.bak_dartarrow_20261130`。
- `tools/_apply_booklet_dart_2070022.py`：飞镖 02070022 本地全端无 → 小册子 `https://mxd.dvg.cn/dbsource/icon/item/2070022.png`（37×36 RGBA）补入，重载验证通过、备份 `.bak_booklet_20261130`。0207.img 最终 39913 B。
- 最终重读验证：13 个节点全部返回有效 CANVAS。
- **未补**：`2060007`/`2061005` —— 小册子道具页 `item_info.php?id=` 也 404（无效/占位 id，String 无名字，游戏内不会出现），无需补。
- 客户端已关时执行，资源文件未锁；**未真机点测**（需用户重开客户端验收 tooltip 图标）。

## F. 宠物图标/说明缺失 —— 路径路由错误（已修）
`Data/ItemData.cpp:64-68` 把 500xxxx 宠物一律当 Cash 读 `Item/Cash/0500.img`（不存在），真资源在 `Item/Pet/500xxxx.img` + `String/Pet.img`（orange-wz 实测有像素/name/desc）。
修复：case 5 里 `get_item_prefix(itemid)==500` 时改读 `Item["Pet"]["<7位id>.img"]["info"]` + `String["Pet.img"][id]`。
（5000000 因 Cash.img 碰巧同名只空图标，5000001/5000020 连名字/说明都空——同源。）

## G. 整容「原型」按钮点击无效 —— 同坐标双按钮连点抵消（已修）
对象 = `UINpcTalk` AskAvatar 皮肤；「原型」=`AVATAR_OFF`(id20)@(172,281)，`AVATAR_ON`(id21)@同坐标（IDA 证实原生同坐标、靠单消息派发）。
旧 `UIElement::send_cursor` 遍历 std::map 全按钮无 break：点一次先触发 OFF 翻转、再触发 ON 翻转回来 → 净效果抵消 = 「点了没反应」。
修复：`IO/UIElement.cpp` 加 `click_consumed`，单次点击只派发一个按钮（hover 复位不变；正常单按钮场景零影响）。
**角色名居中**：源码公式 `name_x = position.x+123+173/2` vs 蓝条中心 209.5，仅差 0.5px（已居中）。用户「明显不居中」无法由源码解释（live origin/缩放未知），**未改**，待真机复核。

## H. 商店布局 —— 只修有双重铁证的行距（已修），x 偏移待真机量测（未改）
真机截图（23-59-09）PIL 逐像素量得底板蓝带行间隔 = **40px**（129/169/209…），MinMS 原生 UIShop 亦 40；代码 `item_step=42` → 逐行 +2px 下漂（用户「越往下越偏右下」根因）。
修复：`UIShop.cpp` `item_step=42→40`、两处 `116+42*i→116+40*i`、`slot_by_position` 改 40 步长公式化。
**未改的 x 偏移（图标居中/名称价格/滚动条/按钮/页签）**：subagent 的 dx/dy 是「源码常量 vs 底板推算」，截图为缩放/裁剪图（350/475 vs 原生 419×306），坐标系不可靠；vision 本轮限流无法量测。盲改必引入回归，故保留，待用户给**原生 1x 未裁剪商店截图**后精调。

## 验证与产物
- 隔离构建 `/p:IntDir`：`build-eight-issues-20261129/MapleStory.exe` SHA `ccd1713a4780162429d76d30dcd488e191918157dc69830e778cb77427fd48e7`，EXITCODE=0（含并行会话已落地的其它改动）。
- 改动文件（本批）：ItemData/EquipData/Icon/SkillTooltip/UIElement/UIItemInventory/UIEquipInventory/UIShop/InventoryPackets/locale + 上批 Stage/Npc/Spawn/UINpcTalk/WeatherLamps/GraphicsGL/DiagTrace。
- **已部署**（2026-11-30 00:33，用户授权）：备份旧 live（`7fa926bc…`）→ `_backup_uibatch_20261130_003310\` → 覆盖为 `ccd1713a…`，T+8s 复核一致、无回滚；live 配置 `nxcache:false` 保持不变。
- 未真机点测；全部按用户要求区分源码/资源证据与真机验证。

## 部署后验收清单
1. 穿现金装备不再替换普通装备；背包/装备槽现金道具右下有 CashItem 角标。
2. 技能 tooltip 标题居中、zh/en 切等级标签变化、文字与底框对称留白。
3. 商店列表不再逐行下漂（行距 40）。
4. 整容「原型」按钮点击有反应。
5. 宠物图标/名字/说明恢复（500xxxx）。
6. 待用户提供资源：飞镖 2070023 与高版本箭矢 206 段的 Item/Consume 节点同步。
7. 待用户提供原生 1x 未裁剪商店截图：精调图标居中/名称价格/滚动条/按钮/页签 x 位置。

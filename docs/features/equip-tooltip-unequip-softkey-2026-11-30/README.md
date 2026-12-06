# 戒指tooltip/现金卸载/软键盘输入 ESC闪退 一次性修复（2026-11-30）

用户真机报告 4 类问题，全部源码只读取证→修复→编译→部署。真机未验不宣称已修复。

## 1. ESC 闪退（P0）
- 根因：`UISoftKey::deactivate()`（UISoftKey.cpp:225）只 `UI::remove(SOFTKEYBOARD)`，**没清 Textfield 焦点**。Text 模式 update 里 `set_state(FOCUSED)`，关窗后 focusedtextfield 悬空指向已析构 Textfield → 下一帧 UI::send_key（UI.cpp:340）访问野指针 → 闪退。
- 修复：deactivate 开头加 `UI::get().remove_textfield()`（与 UISpeedQuiz:1462/UIInitialQuiz:1765/UINpcTalk 关窗口径一致）。

## 2. 弹窗无法输入（P0）
- 根因：UISoftKey 只 `textfield.set_state(FOCUSED)`，**从没调 `UI::get().focus_textfield(&textfield)`**。UI::send_key 只把键发给 focusedtextfield，所以物理键盘/软键盘输入都进不了本框。对比 UISpeedQuiz(UIMiscShells.cpp:1453) 等内嵌输入框都调了。
- 修复：UISoftKey 构造末尾，mode!=Pic 时 `UI::get().focus_textfield(&textfield)`。Pic（二级密码）保持仅鼠标点键。

## 3. 现金装备双击/拖拽卸载不了
- 根因（三方闭环）：穿戴发镜像槽 -(BP+100)（InventoryPackets.h:77-80），服务端 EQUIPPED 容器 key=-107（InventoryManipulator.java:685/693）；下发 modifyInventory 写原值 -107（PacketCreator.java:2872，不经 addItemInfo 归一化）→ 客户端 ItemParser:110-114 取反入库 key=107 → 显示 update_slot:475 读 slot+100=107 ✓。但卸载 UnequipItemPacket（:86-92）无 cash 参数，发 -BP=-7 → 服务端 getItem(-7) 查不到 key=-107 → 静默失败。双击/拖拽同源于此。
- 修复：`UnequipItemPacket(src, dest, bool cash=false)`，cash=true 发 `-(wire_bodypart(src)+100)`。三个调用点传 cash：UIEquipInventory.cpp 右键卸载(:644)/U·S键(:595)/拖拽 drop_on_items（EquipIcon 加 cash 成员，构造从 update_slot 的 is_cash 传入）。判 cash 统一用 `get_item_id(EQUIPPED, slot+100)!=0`（与 update_slot 同源）。
- 辅助面板（UIAddonEquip/AndroidEquip/MysticBadge/TotemEquip）本身不显示 cash 层，卸载改动对它们无意义，本次未动，标注为独立问题。

## 4. 戒指槽 tooltip 显示别的装备
- 根因：图标层 update_slot（UIEquipInventory.cpp:474-481）现金装优先读镜像槽 +100；但 tooltip 主取数 EquipTooltip.cpp:723-726 只按逻辑槽 get_equip，没读 cash 镜像 → cash 戒指取空 → :1184 `if(!oequip) return` → 文本字段保留上次悬停装备 → "划到戒指槽显示别的装备"。用户猜测"因为现金装备不显示 tooltip"方向正确。
- 坐标/槽位识别均正确（子代理逐项证伪 iconpositions 重叠、slot_by_position 串格）。
- 修复：EquipTooltip.cpp:723-726 对齐图标层口径——EQUIPPED 且 invpos>0 且非 POCKET 时，cash 镜像（+100）优先、普通兜底。未加空值强制清理（主修复后空槽走 clear_tooltip，避免引入回归）。

## 编译/部署
- 客户端 build EXITCODE=0，SHA `50bd7380`，已部署 live（部署前 live 为 87c1d58f，登录器反复回滚 exe，历史坑复现）。
- 服务端本轮无改动。

## 喇叭弹窗定性（图1）
- 弹窗是 UISoftKey 家族（左上"SOFT KEYBOARD"是它的标题栏/键帽面板）。按钮：键帽 37 + 退格/回车/大小写/左右Shift + 右上关闭钮（X/ESC 同义）。
- "弹窗无法输入"=第2项（未注册焦点）、"ESC闪退"=第1项，均已修。
- 左上软键盘面板：只有喇叭两处调用点（UIMegaphoneBasic/UIItemMegaphone）在上轮改了 TextNoPanel 不画键帽；截图这个弹窗走的是**其它 UISoftKey 调用点**（如 NPC 对话 AskBoxText 的"请输入想说的内容"），仍是 Text 模式带键帽面板。若要这类窗也纯物理键、不画键帽，需知道是哪个功能触发的，再把对应调用点改 TextNoPanel——本轮未改（避免误伤需要鼠标点键的场景）。
- 弹窗具体文字（"请你输入想说的内容"等）不在客户端源码/locale，来自服务端 NPC 脚本下发；要精确解释某句需用户提供触发场景。

## 真机复验（未验）
1. 双击/拖拽现金装能卸下、发送到服务端 -107
2. 划到 cash 戒指槽 tooltip 显示该戒指本体、不再串别的装备
3. 软键盘输入文字可打入、ESC/X 关窗不闪退
4. 喇叭/各类输入框焦点与物理键盘

## 诚实边界
全部为源码只读取证 + 编译 + 部署证据，未真机发包/点测，不宣称已修复。登录器仍可能回滚 exe，重验前须实时核对 live SHA=50bd7380。

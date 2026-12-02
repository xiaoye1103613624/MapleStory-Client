# 装备槽双装备 tooltip（同槽 cash+普通）完整开发文档（2026-12-02）

## 方法论（用户规矩）
先 IDA/MinMS/源码取证 → 出完整文档 → 逐项实现 → 编译部署 → 真机清单。禁止想象开发。UI 组件位置/间距对齐原生。

## 需求与拍板
- 需求：装备槽同时穿戴时装(cash)+普通装备时，tooltip 同时展示两件，各自完整逻辑（图标/边框/属性/需求/描述），和单件一样。
- **拍板顺序**：用户选【时装在上 / 普通在下】（=MinMS，与 Angel 原生相反）。忠实实现按用户指示。
- 用户原话"并排"实为垂直堆叠（上/下），按 MinMS/原生垂直堆叠（Y偏移）实现。

## 取证结论（行号/地址级）

### Angel v83（IDA 实证，证实原生支持双件）
- hover 入口 `CUIEquip::OnMouseMove@0x7fe9bb`：读普通装 `GetItem(-v24)`(:0x7fea1b) + cash装 `GetItem(-100-v24)`(:0x7fea44，镜像偏移100)。
- 双装分支 `0x7feb0b` 调 `SetToolTip_Equip2(...,a4=普通,a5=cash,a6=1垂直,a7=0)`。
- 合成 `SetToolTip_Equip2@0x8eba5b`：两次调 `SetToolTip_Equip`——第一件到(0,0)（先画=上），第二件到(x, y=第一件高度)（后画=下）；总宽=max(两件宽)、总高=两件高之和；屏幕钳制 800×600。普通先画在上、时装后画在下（用户要求反过来）。
- 每件的边框/属性各自走完整 `SetToolTip_Equip@0x8e8252` → `MakeLayer@0x8f3141` → `DrawToolTip_Equip@0x8ed0d2`。

### MinMS（现成参照实现）
- 两实例：`eqtooltip`(cash) + `eqtooltip_under`(普通)（`UIStateGame.h:84-85`），`dual_equip_tooltip` flag(:92)。
- 取数 `UIStateGame.cpp:779-826`：`cash_pos=to_cash_equipped(slot)=100+slot`、`normal_pos=slot`；两处 `get_item_id(EQUIPPED,…)`；都有→双set+flag；单件分支各自。
- 绘制 `UIStateGame.cpp:147-153`：`eqtooltip.draw(cursor)` + `eqtooltip_under.draw(cursor+(0, eqtooltip.get_height()+4))`（垂直堆叠，gap=4px）。
- 高度 getter `EquipTooltip.h:47/cpp:350` `get_height()`。
- set_equip 纯按传入 ivp 取（`EquipTooltip.cpp:355-400`），内部不做 cash 兜底——这是精确区分两件的前提。

### 当前端（7项偏差台账）
| # | 缺失 | 当前端现状 |
|---|---|---|
| 1 | 第二槽取数 | EquipTooltip.cpp:725-735 内部 cash 兜底只显示一件（普通被丢） |
| 2 | 双件set分支 | UIStateGame.cpp:1104 单 set_equip |
| 3 | 第二实例 | UIStateGame.h:96 仅一个 eqtooltip |
| 4 | 堆叠绘制 | EquipTooltip.cpp 单 draw，无垂直双件 |
| 5 | get_height() | 无（有 height 成员 h:134/cpp:1210） |
| 6 | show_equip_slot 入口三层 | 全库0匹配（UI.cpp:717/UIStateGame.cpp:1102 单slot） |
| 7 | 双件数据隔离 | preview 体系停用(no-op)，不可复用 |

## ★ 关键坑（必须处理）
当前端 `EquipTooltip::set_equip` 内部 `cpp:725-735` 有 **cash 镜像兜底**（invpos+100 优先，普通兜底）。若直接把普通装槽位传给第二实例，会被内部再次读 invpos+100 覆盖成 cash → 两件都显示 cash。**必须给 set_equip 加"强制精确槽位"开关（cash兜底只在主件启用），第二实例传精确普通槽。**

## 实现计划（有序）
1. `EquipTooltip.h/.cpp`：加 `get_height()`；set_equip 加参数 `bool allow_cash_fallback=true`（默认保持现有行为零回归），false 时跳过 cash 兜底精确按 ivp 取。
2. `UIStateGame.h`：加 `EquipTooltip eqtooltip_under;` + `bool dual_equip_tooltip=false;`。
3. `UI.h/.cpp`：加 `show_equip_slot(Parent, EquipSlot::Id)` 入口转发。
4. `UIStateGame.cpp`：实现 `show_equip_slot`：cash_pos=slot==POCKET?0:slot+100、normal_pos=slot；两槽都有→主件set cash(allow_cash_fallback=false，因为传入已是cash绝对槽)+下件set normal(allow_cash_fallback=false)+dual=true；只有cash→主件单件；只有普通→主件普通；都无→清空。**顺序：主件eqtooltip=cash(上)，eqtooltip_under=普通(下)**。
5. `UIEquipInventory.cpp:884-887` show_equip / :584 hover 改调 `show_equip_slot(EQUIPINVENTORY, slot)`。
6. `UIStateGame.cpp` tooltip 绘制分支：dual 时 `eqtooltip.draw(cursor)` + `eqtooltip_under.draw(cursor+(0, eqtooltip.get_height()+4))`；否则原单件。
7. `UIStateGame.cpp clear_tooltip`(:1093-1099)：同步清 eqtooltip_under + dual=false。

## 影响面/风险
- 只动客户端 tooltip 链，不碰服务端/协议/WZ。
- 早退哈希：set_equip 有 snapshot_hash 早退，第二实例要独立维护（各自实例天然隔离）。
- POCKET 例外：slot==POCKET 时无 cash 镜像（对齐 update_slot:493）。
- 特殊装 itemID∈{1902040,1902041,1902042} 原生 ClearToolTip——当前端是否已有？若无，双件分支前加排除（对齐原生）。

## 验证门禁
- 编译 EXITCODE=0。
- 部署五处 SHA 统一。
- 真机清单：同槽穿 cash+普通→同时显示两件（时装上/普通下），各自属性完整；只有一件→单件；都不穿→无tip；卸下/换装后早退哈希刷新；POCKET槽不误判。
- 真机未验，不宣称已修复。

## 实现结果（2026-12-02）
- ✅ 1. EquipTooltip.h：get_height() + set_exact_slot_mode()；cpp:725 cash兜底加 !exact_slot_mode 门控。
- ✅ 2. UIStateGame.h：eqtooltip_under + dual_equip_tooltip。
- ✅ 3. UIState.h/UIStateGame.h/UIStateCashShop.h/UIStateLogin.h/UI.cpp：show_equip_slot 虚方法+转发（4派生类都补齐，零回归）。
- ✅ 4. UIStateGame.cpp：show_equip_slot 实现（cash_pos=slot+100/normal_pos=slot，两槽判定，主件=cash上/下件=普通下，两件都 exact 模式）；clear_tooltip 同步；绘制分支 dual 时 eqtooltip_under.draw(cursor+(0,22+get_height()+4))。show_equip 单件入口复位 exact=false 防历史回归。
- ✅ 5. UIEquipInventory.cpp:884-887 show_equip 改调 show_equip_slot。
- ✅ 编译 EXITCODE=0，SHA `cd930540` 五处统一。
- **真机未验**：未 hover 双件装备点测，不宣称已修复。

## 状态
- [x] 1-7 实现
- [x] 编译/部署
- [ ] 真机 hover 双件点测（用户）

## 真机复验清单
1. 同槽穿 cash+普通装备 → 同时显示两件 tooltip：时装在上、普通在下，垂直堆叠 gap=4px。
2. 两件各自属性完整（图标/边框/属性行/需求/描述），与单件一致。
3. 只有 cash 或只有普通 → 单件 tooltip（无回归）。
4. 都不穿 → 无 tooltip。
5. 单件入口（其它 UI 调 show_equip）→ cash 兜底仍生效（划到戒指槽不显示别的装备）。
6. POCKET 槽 → 不误判 cash 镜像。

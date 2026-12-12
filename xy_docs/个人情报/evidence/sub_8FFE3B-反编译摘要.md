# sub_8FFE3B @0x8ffe3b · 反编译证据摘要

> 来源：IDA MCP（http://127.0.0.1:13337/mcp）`decompile 0x8ffe3b`，本轮 2026-12-09 实时取回。
> IDB：`Angel.i64`，module=`Angel.exe`，imagebase 0x400000，hexrays_ready=true。
> 全文见函数调用输出；本文件保存可复核的关键判据与行号级地址。

## 函数语义

`void __thiscall sub_8FFE3B(int *this)` —— CUIUserInfo 的**按钮构建 + 状态应用**核心函数，在 `OnCreate`（@0x8ff183）末尾调用。它按 `*(this+408)`（子窗 state：0主/1宠/2骑/3收藏）创建/摆放所有底部按钮，并按宠物数/人气等数据切换 enabled。

## 关键判据（地址 : 结论）

### 主窗顶部按钮（ID + 坐标）
| 按钮 ID | 坐标 (x,y) | 判据地址 | 对应 |
| --- | --- | --- | --- |
| 2000 | (208,22) | @0x8ffee5 | 道具 BtItem |
| 2001 | (208,41) | @0x8fff67 | 想买的 BtWish |
| 2016 | (105,23) | @0x8fffe6 | 家族 BtFamily |
| 2002 | (149,23) | @0x90006d | 组队 BtParty |
| 2003 | (149,42) | @0x9000ef | 交易 BtTrade |
| 2004 | (237,114) | @0x900175 | 人气↑ |
| 2005 | (252,114) | @0x9001fb | 人气↓ |

### 底部动态按钮 y 坐标（按 state，@0x900271）
- `v80 = 340`（默认）；`state==3` → 382；`state==0` → 177；`state==1` → `v80 += 38`（=215/378）。

### 子窗切换按钮（按 state 切 Show/Hide 贴图）
- @0x900370 `a3 = 2007 - (state!=1)`：state1→2007(BtPetShow)，其它→2006(BtPetHide)，位置 (93, v80)。
- @0x900447 `a3 = (state==2) + 2008`：state2→2009(BtTamingShow)，其它→2008(BtTamingHide)，位置 (5, v80)。
- @0x90051b `a3 = (state==3) + 2010`：state3→2011(BtCollectionShow)，其它→2010(BtCollectionHide)，位置 (145, v80)。
- @0x9005a4 `a3 = 2012`：排除道具按钮，位置 (199, v80)。

### 宠物 tab（仅 state1，@0x9006e8）
- @0x9006f4 `v58=2013`，x=168 起每次 +34（168/202/236），y=177，循环 3 次（2013/2014/2015）。
- @0x9007bb `v62 = this+446`：只有 `this+446` 数组非空槽才 `enable(tab)` → **按钮恒建 3 个，按实际宠物数启用**。

### 人气/排除按钮 enabled 判据
- @0x900640：`(state!=本地玩家 || v54==0 || this+415==0)` 控制人气按钮。
- @0x90068d：`v56 = 看自己 && v54!=0 && this+415!=0 && sub_508A95(v54+380, *(v54+388)) != 0` → 排除按钮。
- @0x90081b：`sub_47465D(v63+51, *(v63+53)) < 0xF` → 人气↑↓置 0（人气值上限判据）。

### 子窗内动态元素（2017 号，state1/2/3）
- @0x900855 `state==1 || state==2`：创建 ID=2017 元素 @(252, 177或215, 112)，读 `this+400/403` 数据 → `sub_4D7DAC(..., v69-2)`。
- @0x900923 `state==3 && this+444!=0`：同类元素 @(252,298,73)，读 `this+444+16` → `v73-3`。

## 与当前端差异

当前端 `UICharInfo.cpp` 的按钮坐标已部分对齐（cpp:102-115 骑宠/宠物/收藏/排除 y=177，tab x=183+34i），但：
- 当前端 `SubPanel` 7 态互斥 ≠ 原生 4 态 + 独立子窗并存。
- 原生 `backgrnd3/4/6` 是独立 CUIWnd，不在 `SetLayer` state 分支；当前端把它们塞进 `active_panel` 单态。

## 诚实边界

- 原生 `CUIUserInfoDetail` / `CUIUserInfoWishList` 的具名符号在 IDB 中未建 name（`entity_query`/`find_regex` 无命中），判据止于 `OnCreate` 调用地址 @0x8ff269 / @0x8ff1ff，未反编译子窗类内部逻辑。
- 本轮未做真机发包验收。

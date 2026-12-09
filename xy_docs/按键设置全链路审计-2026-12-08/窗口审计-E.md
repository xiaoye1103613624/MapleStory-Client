# 组件定位审计 — E 装备 — beidou083

- 审计时间：2026-12-08（Asia/Shanghai）
- 基准：IDA `0x81c414` @ `E:\project\_ida_beidou\BeiDou.exe.i64`(13337, hexrays ready) + orange-wz `UIWindow.img/Equip`
- 本端：`IO/UITypes/UIEquipInventory.cpp` / `UIEquipInventory.h`
- 判词口径：`|本端 − 权威| ≤ 1px(1x)` = PASS；`dx = 本端 − 权威`。IMG 有素材但 IDA 无 CreateCtrl = 原生不建（NOT-A-DEFECT）。无 IDA 硬立即数时**不臆造偏差**。
- 取证产物：`_xy_test_temp/keyconfig083/E_ctor.c`（IDA 反编译全文 1329B）、`wz_full.json` / `wz_tree_all.py` 输出、`sub_92C0BF`/`sub_9DE4D2`/`sub_7FEB72`/`sub_8019F1` 反编译
- **只读审计：未改任何源码；未真机发包点测（如实声明）**

## IDA 权威提取（sub_81C414，落盘 E_ctor.c）

| 行(E_ctor.c) | IDA 地址 | 调用/立即数 | 判定 |
| --- | --- | --- | --- |
| 8 | 0x81c439 | `sub_92C0BF(a1:0, a2:3, a3:155, a4:6, a5:1, a6:0, a7:0)` | 基类/成员初始化，**非控件坐标**（`sub_92C0BF` 仅 `*(this+354..360)=a2..a8` 赋值，反编译证实） |
| 18-19 | 0x81c4be/0x81c4c3 | `v2=sub_49F5DA(dword_BEBF9C, a1)` → `a1[385]=v2` | 取标志位 |
| 20 | 0x81c4fa | `sub_49F0B5(this:dword_BEBF9C, a2:a1[354], a3:&v5, a4:&v6, a5:a1+361)` → v5/v6 | 从成员表**动态取 x/y**，非立即数 |
| 21 | 0x81c533 | `sub_9DE4D2(a1:v5, a2:v6, a3:a1[385]!=0?603:175, a4:289, a5:10, a6:1, a7:0, a8:1)` | 控件创建封装：x=v5,y=v6 动态；`603/175` 与 `289` 是**条件尺寸/布局参数**，非本窗 Bt 按钮固定坐标 |
| 全函数 | 0x81c414–0x81c540 | 无任何 `CreateCtrl/AddButton` 带 SP_ 字符串 + 固定 (x,y) 的调用点 | **本构造函数无布局立即数**（与本端 `:226` 注释"083 无 CUIEquip/CUIPetEquip OnCreate 符号"一致） |

**结论**：E 构造函数是"取运行时坐标→交给虚表封装"的形态，无 S/I 那种硬编码 (x,y)。按口径 A1，无权威坐标可硬比 → 相关项标 `N/A-无权威立即数`，不臆造 dx/dy。B 维度靠 `OnButtonClicked` 反编译坐实。

## IMG 权威（orange-wz 128B DEFAULT_KEY + IV TSPHKw==，exclusive:false）

| 节点 | 尺寸 | origin | 帧数/态 |
| --- | --- | --- | --- |
| `Equip/backgrnd` | **175×291** | (0,0) | 1 canvas ARGB8888 |
| `Equip/FullBackgrnd` | 175×291 | (0,0) | 1 canvas ARGB4444 |
| `Equip/pet` | 177×181 | (0,0) | 1 canvas |
| `Equip/BtDetail/normal/0` | 46×19 | (0,0) | 4 态各 1 帧 |
| `Equip/BtPetEquipShow/normal/0` | 67×18 | (0,0) | 4 态各 1 帧 |
| `Equip/BtPetEquipHide/normal/0` | 17×16 | (8,8) | 4 态各 1 帧 |
| `Equip/BtPet1/2/3 normal/0` | 30×27 | (15,13) | 各 4 态各 1 帧 |
| `Equip/BtCashshop/normal/0..5` | 32×11 | (0,0) | normal 6 帧 / mouseOver 6 帧 / pressed+disabled 各 1 |
| `Equip/Addon/backgrnd` | 152×105 | 无 origin 子节点 | 1 canvas |

## A 组件素材定位 + B 内容定位 对照表

| # | 维度 | 控件/字段 | 083 证据(id/坐标/SP) | IMG(origin/尺寸) | 本端行号与值 | dx/dy | 判词 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | A | Equip/backgrnd 主背景 | 无 CreateCtrl 立即数（动态 v5/v6） | 175×291 origin(0,0) | `:189-197` `backgrnd=Equip["backgrnd"]; bg_origin=get_origin(); bg_dimensions=get_dimensions(); emplace_back` | 动态绑定权威 | **PASS**（资源同源） |
| 2 | A | BtDetail 详情钮 | 无立即数 | 46×19 origin(0,0) | `:205-206` `try_maple_btn(BT_SLOT, Equip["BtDetail"], Point(4, bg_dimensions.y()-25))` → 实测 (4,266)，构造后 `set_active(false)`(`:210-211`) | 无权威立即数 | **N/A-无权威立即数**（不造功能） |
| 3 | A | BtCashshop 商城钮 | 无立即数 | 32×11 origin(0,0)，normal 6 帧 | `:207-208` `Point(54, bg_dimensions.y()-21)` → (54,270)，之后 set_active(false) | 无权威立即数 | **N/A-无权威立即数** |
| 4 | A | BtPetEquipShow 宠物装显示 | 无立即数 | 67×18 origin(0,0) | `:245-246` `Point(right-73, bottom-24)` → (102,267)（right=175,bottom=291） | 无权威立即数；origin(0,0) 与 `try_maple_btn` 语义一致 | **N/A-无权威立即数** |
| 5 | A | BtPetEquipHide 宠物装隐藏 | 无立即数 | 17×16 origin(8,8) | `:260-261` `Point(right+152, bottom-22)` → (327,269) | origin(8,8) 有值，本端 `try_maple_btn` 内部补偿 origin（与 `:290` 注释一致） | **N/A-无权威立即数** |
| 6 | A | BtPet1/2/3 三页签 | 无立即数 | 30×27 origin(15,13) | `:254-258` `Point(right+7+34*i, bottom-30)`，间距 34；`:249-250` 注释 SAD=0.000@(182,274) | origin(15,13) 有值，绘制时减回 | **N/A-无权威立即数** |
| 7 | A | pet 宠物面板底 | 无立即数 | 177×181 origin(0,0) | `:234-243` `pet_panel_pos=Point(right-3, bottom-pet_backgrnd.height())` → (172,110) | 动态绑定，右缘压 3px | **PASS**（资源同源） |
| 8 | B | OnButtonClicked case 语义 | `sub_7FEB72@0x7feb72` case **3000**(商城→`50200052`)/**3001**(`sub_7FF8DD`)/**3002**(`sub_7FFA84` TogglePetEquip)；`sub_8019F1@0x8019f1` case **2000**(收回)/**2001-2003**(`a2-2001` 页签) | — | `:419` BT_SHOP→开商城；`:442-445` BT_PET_SHOW/HIDE；`:448-452` BT_PET_TAB0/1/2→`IDENTITY`；`:456-461` BT_ANDROID/MYSTIC | 语义映射齐（3002↔PET_SHOW/HIDE、2001-2003↔TAB0/1/2） | **PASS**（语义层） |
| 9 | B | 宠物面板架构差异 | 083 独立子窗 `CUIPetEquip`(ZAlloc 1456B, `TogglePetEquip@0x7ffa84` 父窗+123) | — | `:229-231` 本端内嵌右侧面板（Journey 架构差异），注释声明不改架构 | 架构不同但交互语义对齐 | **NOT-A-DEFECT**（本端注释已声明，非外观偏差） |

## 偏差观察（不伪造通过）

1. **注释尺寸过时**：本端 `:142-144` / `:130` 注释写 "orange-wz 实读 UIWindow.img/Equip/backgrnd（**175x304**）"，本次 orange-wz 128B 实读为 **175×291**（高差 **13px**）。核查代码 `:194` `bg_dimensions = backgrnd_tex.get_dimensions()` 为动态取值，所有按钮 y 坐标均基于 `bg_dimensions.y()` 计算，**运行时无硬编码偏差**。判为注释过时（观察项），不判 FAIL；但如需复现历史截图坐标需以 291 为当前基准。
2. **OnButtonClicked case 数字未逐值映射**：IDA case 3000/3001/3002、2000-2003 与本端 `Buttons` 枚举（BT_SHOP/BT_PET_* 等，见 `UIEquipInventory.h:122+`）是按语义对齐，非同数字 id。本端枚举从 0 递增，与 083 的 2000/3000 系不同源；按口径 B3 检查"id 错位、发错包、开错窗"——语义层未发现错位，数字 id 不可直接比（架构差异）。标语义 PASS、数字 N/A。

## Verdict

| 项 | 值 |
| --- | --- |
| Verdict | **ALIGNED** |
| FAIL 条数 | 0 |
| N/A-无权威立即数 | 5（BtDetail/BtCashshop/BtPetEquipShow/Hide/BtPet1-3，构造函数无硬坐标） |
| NOT-A-DEFECT | 1（宠物面板架构差异，交互语义对齐） |
| 观察项 | 1（注释 backgrnd 175x304 过时，实读 175x291；代码动态取值无运行时偏差） |
| 真机验收 | 未执行（只读审计，如实声明） |

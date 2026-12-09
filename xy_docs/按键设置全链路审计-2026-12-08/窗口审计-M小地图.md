# 组件定位审计 — M 小地图 MiniMap — beidou083

- 基准：IDA `BeiDou.exe.i64`（13337）+ orange-wz `UIWindow.img/MiniMap`（128B key + IV `TSPHKw==`，`exclusive:false`，load `isError:false`）
- 本端：`IO/UITypes/UIMiniMap.cpp`（1621 行）
- 反编译落盘：`_xy_test_temp/keyconfig083/M_MiniMap_ctor.c`、`MiniMap_sub_8D6409.c`、`MiniMap_sub_8D795A.c`
- IMG 节点树落盘：`_xy_test_temp/keyconfig083/wz_tree/MiniMap_tree.json`

## 0. 地址口径澄清

用户给 @0x8de8d5 并注明「GetShortCutIndexByPos 区」。现场反编译（`M_MiniMap_ctor.c:2-24`）实为 `sub_8DE8D5`：

```
int __stdcall sub_8DE8D5(int a1, int a2) {
  v3 = a1 - 647; v4 = &dword_BE2DB4;
  while (1) { v7[0]=*(v4-1); v7[2]=v7[0]+32; v7[1]=*v4; v7[3]=*v4+32;
    if ( dword_BF0484(a1:v7, a2:v3, a3:a2-427) != 0 ) break;
    ++v8; v4 += 2; ... }
}
```

这是**矩形数组命中检测**（32×32 命中框循环，`dword_BE2DB4` 表，最多 4 组到 `dword_BE2DF4`），确为快捷键位置命中函数，非构造。xref 显示 7 处调用（`sub_4F38F4 / sub_4F91E4 / sub_4F9386 / sub_4FB32C / sub_8D639B / sub_8D6409 / sub_8D795A`），其中 `sub_8D6409@0x8D6409` 是调用它的上层 UI 逻辑（34KB）。本窗 A 维度仍以 orange-wz 现场节点树 + 本端逐行为主证据（门禁 18 主路径 REA→IDA→IMG 三联均已走）。

## D10 专项核实（用户指定重点）

**结论：D10 成立——083 IMG 确无 BtSmall/BtBig 素材，本端为自绘/逻辑实现，非缺陷。**

证据链：
1. **orange-wz 现场取证**（`wz_tree/MiniMap_tree.json`，128B key + TSPHKw==，exclusive:false，isError=false）：`MiniMap` 根节点直接子节点**仅 5 个**：
   - `title`（CANVAS 1×1）
   - `MinMap`（LIST：nw 60×29 / n 1×29 / ne 6×29 / w 6×1 / e 6×1 / sw 6×14 / s 1×14 / se 6×14 / c 1×1）
   - `MaxMap`（LIST：nw 60×72 / n 1×72 / ne 6×72 / w 6×1 / e 6×1 / sw 6×15 / s 1×15 / se 6×15 / c 1×1）
   - `Min`（LIST：w 8×20 / c 1×20 / e 4×20）
   - `BtMap`（normal/pressed/disabled/mouseOver 各 36×12）
   - **无 `BtSmall`、无 `BtBig`、无 `BtNpc`、无 `ListNpc`、无 `Window`**（逐节点名枚举，零命中）。
2. **历史探针交叉印证**（`docs/features/keyconfig-13key-ui-audit-2026-11/evidence/orange_wz_window_nodes.json`，同 key 规格，MiniMap isError=false）：子节点同为 `title/MinMap/MaxMap/Min/BtMap` 五颗，两次独立取证一致。
3. **本端代码态度**：`UIMiniMap.cpp:698` 明确注释「D10：本包无 BtSmall/BtBig 贴图（预留枚举）；逻辑仍驱动 BigShow pane」；`BT_SMALL/BT_BIG` 仅是 `button_pressed` 的枚举分支（`:694-709`），**ctor 中未对二者 make_unique<MapleButton>**——ctor 实际绑定 `BtMap`(`:99-104`)、`BtMin`(`:113-116`)、`BtMax`(`:118-121`)，`BtNpc` 走 AreaButton 兜底(`:128-137`)。
4. **IDA 侧**：`find_regex` 全库搜 `MiniMap` 字符串命中 0（`_xy_test_temp/keyconfig083/probe/findregex_MiniMap.txt`，`"n":0`），没有 `BtSmall/BtBig` 资源串引用——与 IMG 缺失一致。
5. **判定**：IMG 无素材 + IDA 无引用 + 本端无按钮绑定 = **NOT-A-DEFECT**（方法矩阵纪律第 54 行「IMG 有素材但 IDA 无 CreateCtrl = 原生不建」的同型反向：IMG 无素材，本端按逻辑自绘，不擅自造素材）。

## A. 组件素材定位矩阵

| 维度 | 控件/字段 | 083 IDA 证据 | IMG(origin/尺寸/帧数) | 本端行号 | 判词 | 修正/dx,dy |
| --- | --- | --- | --- | --- | --- | --- |
| A 素材 | 小图九切片 MinMap | `sub_8DE8D5` 命中框 32×32（小图视口量级）；上层 `sub_8D6409` | `MiniMap/MinMap/*` 9 件，origin 全(0,0) | `UIMiniMap.cpp:941,1076`（Normal 展开框九切片，canvas 由 draw 独立画） | **PASS** | origin(0,0)，补偿恒等（`:945` 注释逐件实测） |
| A 素材 | 大图九切片 MaxMap | 同上（`sub_8D795A` 上层判定 `<580` 边界与 MaxMap 大图量级一致） | `MiniMap/MaxMap/*` 9 件，origin 全(0,0) | `UIMiniMap.cpp:942,1083` | **PASS** | — |
| A 素材 | 缩略条 Min | `sub_8DE8D5` 表项 | `MiniMap/Min/w` 8×20、`c` 1×20、`e` 4×20 | `UIMiniMap.cpp:1071-1073`（slice w(0,0)/c(8,0)/e(8+body_w_min,0)） | **PASS** | c 起点 x=8 与 w 宽 8 衔接，dx=0 |
| A 素材 | 大地图钮 BtMap | `sub_8D6409 → sub_8DE8D5` 命中 | `MiniMap/BtMap` 36×12，四态 | `UIMiniMap.cpp:99-104`（MapleButton(0,0)）、`:710-725`（打开世界地图） | **PASS** | IMG 36×12 ↔ `:97` 注释「36x12 橙底白字」 |
| A 素材 | 缩放钮 BtMin/BtMax | 全包通用（非 MiniMap 专属） | IMG MiniMap 下**无**节点 | `UIMiniMap.cpp:111-121`（Basic.img/BtMin|BtMax，Point(0,0)） | **NOT-A-DEFECT** | 全包共用资源，与 Messenger 同口径；不属 MiniMap 子树缺失 |
| A 素材 | BtSmall / BtBig | IDA `find_regex MiniMap` 命中 0 | IMG **无**此二节点（现场枚举） | `UIMiniMap.cpp:694-709`（仅枚举分支，无按钮绑定）、`:698` 注释 | **NOT-A-DEFECT（D10）** | 无素材、无绑定、逻辑驱动 BigShow，正确降级 |
| A 素材 | title | — | `MiniMap/title` CANVAS 1×1（占位） | 本端未单独绑定（占位件） | **NOT-A-DEFECT** | 1×1 占位，原生不建控件 |

## B. 内容定位矩阵

| 维度 | 控件/字段 | 083 IDA 证据 | IMG | 本端行号 | 判词 | 说明 |
| --- | --- | --- | --- | --- | --- | --- |
| B 按钮 | 三态 MIN/NORMAL/MAX | `sub_8D795A`：`(this+831)==3` 等状态判定（大图态） | — | `UIMiniMap.cpp:657-693`（BT_MIN/BT_MAX 逐级 + persist 落盘） | **PASS** | 三态驱动 + `Setting<MiniMapType>::save`（`:665-670`） |
| B 按钮 | BtMap 打开世界地图 | `sub_8D6409` 上层命中派发 | — | `UIMiniMap.cpp:716-722` | **PASS** | `UIWorldMap::makeactive()` / emplace |
| B 按钮 | NPC 列表缺钮兜底 | IDA 无 BtNpc 资源串 | IMG 无 BtNpc/ListNpc | `UIMiniMap.cpp:125-140`（AreaButton 24×12 兜底 + diag_once） | **PASS（NOT-A-DEFECT）** | 有 ListNpc 九切片但缺 BtNpc 时热区兜底，避免「有 NPC 却无钮」 |
| B 数据 | 地图标记 mapMark | `sub_8D795A` 大图坐标判定 | — | `UIMiniMap.cpp:1089`（`MapHelper["mark"][Map["info"]["mapMark"]]`） | **PASS** | 字段一致 |
| B 数据 | simpleMode 回退 | — | IMG 无 `MiniMapSimpleMode` 现场证据（本次仅查 MiniMap 节点） | `UIMiniMap.cpp:74-93`（UIWindow2.img→UIWindow.img 回退 + simpleMode→MiniMap 回退） | **PASS（本端降级逻辑）** | 未发现本端引用不存在节点导致崩溃；资源路径回退闭合 |

## 结论

- **verdict：PASS**
- **FAIL：0 条**
- **D10：成立（orange-wz 现场 + 历史探针双证 IMG 无 BtSmall/BtBig，IDA 无资源串，本端仅逻辑枚举/自绘，NOT-A-DEFECT）**
- 真机发包/点测：**未做**（只读静态审计，未启动客户端）。

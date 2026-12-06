# 瞬移垂直落点 + 系统设置UI + 勋章按钮定性（2026-12-01）

## 一、瞬移"没按冷却/上下不能用"

### 冷却：原生设计，非bug（四端坐实）
- 瞬移技能真实 id：2101002(F/P)/2201002(I/L)/2301001(Cleric)/22101001(Evan)/12101003(火毒)；用户说的 2001006 不是瞬移。
- WZ（192/S10/BeiDou/197 四端）2101002 节点**均无 cooltime 字段**，只有 range=130/mpCon。
- Angel `TryRegisterTeleport@0x957b74` 全函数只有 **120ms 节流**（@0x9580b7 +120），无技能级 CD；MinMS `TELEPORT_COOLDOWN_TICKS=15`帧≈120ms。
- 当前端 `Player.cpp:842-846`（throttle 门禁）+ `:1008`（成功置120ms）**已实现同样120ms防抖**——长按/快速连点已被挡住，不存在无限连发。
- 结论：用户期望的"按技能冷却"若强行实现=改WZ加cooltime+服务端下发+客户端遮罩，属**新增玩法**，偏离原生，未做（用户认可保持原生）。

### 上下不能用：本端落点算法缺口，已修（SHA c4399103 部署）
- 根因：旧垂直分支 `Player.cpp` 用 `get_y_above(x, from_y)`（在当前y上方找平台），平地无上层平台恒失败→"上下不能用"；且缺 CanGoThrough 射线、落点语义与原生不符。
- 修法（对齐 MinMS `find_teleport_target_vertical` / Angel）：
  - FootholdTree 加三原语：`foothold_underneath(x,y,y_min)` / `fhid_above_y(fx,fy,y_max)` / `ground_at(fhid,x)`（照抄 MinMS FootholdTree.cpp:1443-1490）。
  - 垂直分支重写：UP=apex(y-range)下方最近地板；DOWN=apex(y+range)上方地板(fhid_above_y)回退 underneath；落点须离原位≥5px。
  - CanGoThrough 射线本端无原语，未补（标注为残留差异，不影响"上下能否移动"主诉）。

## 二、系统设置UI下拉框溢出/重叠（已修，SHA c4399103）

### 下拉框文字溢出（根因：裁剪宽度没扣箭头+内边距，非字体）
- `UIOptionMenu.cpp` 手工拼 ComboBox（Basic.img 三段贴图 left5+mid60+arrow18，盒高17）。文字用 Text 直画，裁剪宽度给太大：
  - draw_combo :970 `COMBO_W-5`→`COMBO_W-24`（扣左内边距6+箭头18）
  - draw_meta_combo :1028 `w-4`→`w-23`
  - draw_combo_list :997 `COMBO_TOTAL_W-8`→`COMBO_TOTAL_W-24`
  - draw_meta_list :1056 `total_w-8`→`total_w-23`
  - resolution_combo :1123 `RES_COMBO_W-24`→`-23`
  - resolution_list :1149-1151 新增 fit_combo_text 裁剪 `-24`（长档位串如"1920x1080(16:9)-Beta"是溢出最直接来源）
- 垂直居中：收起态绘制点 +1→+2（A12M=12px/盒高17，(17-12)/2≈2），resolution +2→+3（盒高18）。

### 语言/主题重叠（已修）
- 根因：`LANG_X=88/W66`[88,172] 与 `THEME_X=50/W66`[50,134] 重叠46px；两标签 `LANG_LABEL_X/THEME_LABEL_X=6` 同点叠字。
- 修法（UIOptionMenu.h）：语言列 `LANG_X=170/W60`、`LANG_LABEL_X=124`；主题列不变 x50/W66。两列分离，命中区/展开列表随常量自动更新。

### 颜色：保持原生（未改）
- 紫粉/灰蓝/白/灰等配色走 Color.h 常量（PINK/GALLERY/GRAYOLIVE/KEYCAPBLUE），三段贴图原色，无需改。

## 三、勋章按钮缺失（定性：083原生就没有，非高版本UI替换）

- **083原生无勋章按钮**：IDA Angel `GetShortCutIndexByPos@0x833a65` 分号槽映射 action29=家族窗，无任何 case 返回勋章；`CUIKeyConfig::OnButtonClicked@0x8335d0` 只处理 1/2/2000/2001/2002，无勋章分支；全库字符串 `medal` 仅角色勋章显示/任务勋章两处，CUIKeyConfig 零命中。
- **非高版本UI替换**：live theme=classic → 走 UIWindow.img/KeyConfig（083同源）；UIWindow2/StatusBar 均无 KeyConfig，只有 UIWindow.img 与 StatusBar3.img 有。未用高版本布局。
- **当前端不显示的直接原因**：当前端自造 MEDAL=28 槽（KeyAction.h:57、UIKeyConfig.cpp:371/402），但 classic 资源 `UIWindow.img/KeyConfig/icon` 子节点为 0-27/50-54/100-106（**无28**）→ `UIKeyConfig.cpp:571 if(icon[i])` 不成立 → 图标对象不建 → 不画。
- **补法（未做，需用户定）**：高版本 `StatusBar3.img/KeyConfig/icon/28` 有「勋章」字样贴图（已导出 `tools/_icon28_evidence/icon_28.png` 32×32 ARGB4444）。可选：
  - A 资源侧植入 live `UIWindow.img/KeyConfig/icon/28`（orange-wz create_child+copy_paste+batch_convert_key+save_as staging→原子替换，关客户端），零代码，classic槽自动生效。
  - B 不改（083原生本就无此按钮，当前端属自造扩展）。
  - 注：补=功能扩展而非还原原生；分号键083已是家族窗，当前端默认 SEMICOLON→MEDAL 已是自造改动。

## 编译/部署/验证
- 客户端 build EXITCODE=0，SHA `c4399103` 部署 live + mesomarket源 + build-eight + build 四处统一。
- 服务端本轮无改动。
- **真机未验**：全部源码/IDA/WZ静态证据+编译，未点测。重验前核对 live SHA=c4399103。

## 真机复验清单
1. 瞬移：平地按上/下方向+瞬移键，应能瞬时吸附到上/下层平台；无层时保持原位（原生行为）；连点被120ms挡住。
2. 系统设置：截图保护/怪物情报/画面模式/窗口大小下拉文字在白框左侧垂直居中不溢出；语言/主题两列不再重叠。
3. 勋章按钮：按用户是否选择植入资源决定。

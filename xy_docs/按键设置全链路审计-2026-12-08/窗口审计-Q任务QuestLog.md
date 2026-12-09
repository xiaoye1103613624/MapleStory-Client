# 组件定位审计 — Q 任务 QuestLog — beidou083

- 基准：IDA `BeiDou.exe.i64`（13337）+ orange-wz `UIWindow.img/Quest`（128B key + IV `TSPHKw==`，`exclusive:false`，load `isError:false`）
- 本端：`IO/UITypes/UIQuestLog.cpp`（1319 行）
- 反编译落盘：`_xy_test_temp/keyconfig083/Q_QuestLog_ctor.c`、`Quest_sub_83EA05.c`、`Quest_sub_87CE25.c`、`Quest_OnTabChanged_87FD4F.c`
- IMG 节点树落盘：`_xy_test_temp/keyconfig083/wz_tree/Quest_tree.json`、`QuestLog_tree.json`

## 0. 地址口径 + 根路径澄清

用户给 @0x8aa5ad，现场反编译（`Q_QuestLog_ctor.c:2-142`，142 行全文）实为 `sub_8AA5AD`，内容是 `sub_92C0BF(a1:3,a2:3,a3:155,a4:6,...)` + 多组 `eh vector constructor iterator`（`:35,45,57,65`）+ COM `VariantInit/VariantClear` + `sub_79E805`，末尾 `sub_9DE4D2(a3:175,a4:289,a5:10,...)`（`:140`）——**基类/容器初始化，非控件构造**。xref 仅 2 处（`sub_A05AB8 / sub_A1FB52`）。真权威构造由资源串 xref 定位：`UI/UIWindow.img/Quest/Gauge/{spot,gauge,frame}`（IDA `find_regex` 命中 0xb399d0/f4/18）的 data xref 指向 `sub_83EA05@0x83EA05` 与 `sub_87CE25@0x87CE25`（各 21KB）——这两个才是 `CUIQuestInfo` 构造函数；另有 `OnTabChanged@0x87FD4F`（本端 `:853` 逐字引证）。

**根路径历史结论坐实**：orange-wz 现场 `get_node_tree_json(QuestLog)` 返回 `isError:true`，GBK 原文 `节点路径不存在: rootPath=E:/MXD/BeiDou-Client_S9/Data/UI/UIWindow.img, nodePath=QuestLog`（`wz_tree/QuestLog_tree.json`）；而 `Quest` 节点存在（`Quest_tree.json`，isError=false，65KB 子树）。**本审计统一用 `UIWindow.img/Quest` 作权威路径**，与用户历史一致。

## A. 组件素材定位矩阵

| 维度 | 控件/字段 | 083 IDA 证据 | IMG(origin/尺寸/帧数) | 本端行号 | 判词 | 修正/dx,dy |
| --- | --- | --- | --- | --- | --- | --- |
| A 素材 | 左底板 backgrnd | `sub_83EA05/87CE25` 构造（Gauge 串同族） | `Quest/backgrnd` 245×396，origin(0,0) | `UIQuestLog.cpp:79-80`（bg_left）、`:31` 注释「245x396 origin(0,0)」 | **PASS** | 尺寸逐字一致 |
| A 素材 | 右底板 backgrnd2 | 同上 | `Quest/backgrnd2` 305×396，origin(0,0)，z=0 | `UIQuestLog.cpp:82-89`（bg_right + `bg_right_pos=left_width-2`） | **PASS** | 305×396 一致；`:88` 接缝实测 left−2（左板右边框 x=241 / 右板左边框 x=243），dx=−2 为**有意接缝重叠**，非偏移缺陷 |
| A 素材 | 分类条 Tab/enabled | `OnTabChanged@0x87FD4F`（`:853` 引证） | `Quest/Tab/enabled/0,1,2` = 50×15 / 50×15 / 27×15，origin(0,0)；disabled 50×14/49×14/27×14 | `UIQuestLog.cpp:44`（注释逐字）、`:131-154`（tab 按钮绘制 + 居中） | **PASS** | 三组尺寸与 IMG 逐字一致；`:151` 注释「enabled=50/50/27x15、disabled=50/49/27x14」与现场一致 |
| A 素材 | 进度条 frame/gauge/spot | IDA 字符串 `UI/UIWindow.img/Quest/Gauge/{spot,gauge,frame}`（0xb399d0/f4/18 → `sub_83EA05/87CE25`） | `Quest/Gauge2/gauge|frame`（`find_regex` 命中 0xb3e02c/74）；`Quest_tree.json` 含 Gauge 子树 | `UIQuestLog.cpp:381,396,406,438,449,454`（frame/bar/spot 绘制）、`:1116-1117`（gauge_pos 居中） | **PASS** | 资源串与 IMG 节点同名；frame_origin 参与定位（`:381`） |
| A 素材 | 详情钮 BtDetail | `sub_83EA05/87CE25` 构造族 | `Quest/BtDetail` normal/pressed/disabled/mouseOver 57×17，keyFocused 60×20 origin(2,2) | `UIQuestLog.cpp:31`（注释 57x17）、`:189,200`（measure+try_maple_btn） | **PASS** | 57×17 一致；keyFocused origin(2,2) 由 MapleButton 内部处理 |
| A 素材 | 确定/取消钮 BtOK/BtNo | 同上 | `Quest/BtOK` 57×17 四态+keyFocused 60×20(2,2)；`Quest/BtNo` 57×17 四态 | `UIQuestLog.cpp:31`、`:191-192,203-204` | **PASS** | — |
| A 素材 | 放弃钮 BtGiveup | 同上 | `Quest_tree.json` 含 BtGiveup 节点（本端 `:31` 引证） | `UIQuestLog.cpp:201,1227-1231` | **PASS** | 发 `QuestActionPacket(3, id)`（action 3 = forfeit） |
| A 素材 | 讯息/警报钮 BtAlert | 同上 | `Quest_tree.json` 含 BtAlert | `UIQuestLog.cpp:205,1245-1248`（原生恒灰，不弹窗） | **PASS** | — |
| A 素材 | 寻找NPC钮 BtMarkNpc | 同上（本端 `:1088` 引证 81x17） | `Quest_tree.json`（本次 maxDepth=4 覆盖） | `UIQuestLog.cpp:199,1088,1232-1242` | **PASS** | 纯本地查 `Etc/NpcLocation.img`，零封包 |
| A 素材 | 关闭/收起钮 | `UIWindow.img/BtUIClose` / `Basic.img/BtHide`（本端 `:170,173` 引证） | Quest 子树无（全包通用件） | `UIQuestLog.cpp:170,173,197-198`、`:1073-1082`（CLOSE 右上角 / COLLAPSE 528,5） | **PASS（NOT-A-DEFECT）** | 全包通用资源，非 Quest 专属 |

## B. 内容定位矩阵

| 维度 | 控件/字段 | 083 IDA 证据 | IMG | 本端行号 | 判词 | 说明 |
| --- | --- | --- | --- | --- | --- | --- |
| B 按钮 | 三页签切换 | `OnTabChanged@0x87FD4F`：`*(this+369)=-1; *(this+368)=a2`（`Quest_OnTabChanged_87FD4F.c:0x87fd57-0x87fd5e`） | — | `UIQuestLog.cpp:853`（注释逐字引证）、`:1206-1210`（TAB0/1/2→change_tab） | **PASS** | 首行 −1 语义一致 |
| B 按钮 | case 语义 | `sub_83EA05/87CE25` 构造族；`sub_8AA5AD` 初始化 | — | `UIQuestLog.cpp:1202-1252` | **PASS** | CLOSE→deactivate、COLLAPSE→set_collapsed、GIVEUP→QuestActionPacket(3)、MARKNPC→show_npc_locations、OK/NO/ALERT→恒灰不弹窗 |
| B 数据 | 详情态底带重排 | `:1084-1094` 记录 2026-12-08 用户纠正「三页底带无详细钮」 | — | `UIQuestLog.cpp:1084-1113`（band_tab0={MARKNPC} / band_tab12={GIVEUP,ALERT}） | **PASS** | 用户一手截图为准的纠正已落地；tab0 仅寻找NPC，tab1/2 放弃+讯息 |
| B 数据 | 选中任务 id | `sub_8AA5AD:139-140` 传 `a1[354]` 等 | — | `UIQuestLog.cpp:1229`（selected_id>0 才发包） | **PASS** | 空态保护一致 |

## 结论

- **verdict：PASS**
- **FAIL：0 条**
- 根路径：`QuestLog` 不存在（orange-wz GBK 报错留证），`Quest` 存在并作权威路径——历史结论坐实。
- 真机发包/点测：**未做**（只读静态审计）。

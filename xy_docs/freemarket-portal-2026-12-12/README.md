# 自由市场传送门两问题调查（2026-12-12）

## 证据来源
- 用户两张真机截图（确认来自当前端/本端）：`_xy_test_temp/freemarket-portal/entry.png`（sha256 c3dfd380…）、`interior.png`（sha256 fdea91aa…）。
- orange-wz MCP 只读探针（128B GMS key + TSPHKw==、exclusive:false、unload_all 收口）：
  - `_xy_test_temp/fm_910_portal_tree.json`（910000000.img/portal 全表）
  - `_xy_test_temp/fm_910_objs.jsonl`（910000000.img 全图 obj）
  - `signboard.img/market/number/{0..17}/0` 帧尺寸实测
- 源码阅读 + git log + 历史 xy_docs。

## 问题1：入口"欢迎光临自由市场"木牌下的门失效
### 关键事实
- 该木牌在自由市场主图 **910000000**；木牌下门是 `portal/34 out00`，pt=7(SCRIPTED)，**tm=999999999（无目标）**，x=-538 y=30。
- 门名字 `out00` = 自由市场的**出口门**；原生靠脚本（server portal script `out00`）传送，tm 本就填 999999999。
- 104000000 是明珠港（String.wz mapName 证实），不是自由市场；此前把 104000000 in03 当"自由市场门"是错误的地图口径。

### 代码行号级根因
1. `Gameplay/MapleMap/Portal.h:73` `valid = mapid < 999999999` → tm=999999999 判为无效门。
2. `Gameplay/MapleMap/MapPortals.cpp:52-53` `if (target_id>=999999999 && is_explicit_visible(type)) continue;`（本例 pt=7 不在 is_explicit_visible 集合，故对象仍建，但见下条）。
3. `Portal.h:112-115` `is_explicit_visible` 2026-12-11(9acbeee2) 收窄为只 REGULAR(pt=2)；SCRIPTION(pt=7) 不再挂 `regular_anim`（`MapPortals.cpp:64-69`）。
4. `Portal.cpp:110-111` `if (!regular) return` → **光柱动画完全不画**；`:117-118` 名牌也不画（`:42` 条件不满足）。
5. 玩家看到"门内漩涡（地图 obj/背景烘焙底图）但无光效/点不动"= 上述渲染过滤 + `find_warp_at`(`MapPortals.cpp:162-168` 只认 valid) + `Stage.cpp:728` 不发换图包共同作用。
6. 动画资源缺失已排除：orange-wz 实测 `MapHelper.img/portal/game/pv/0..7` 八帧存在（有 PNG）。

### 结论
这是**本端 2026-12-10/11 两次 portal 口径收紧（171af404 + 9acbeee2）的副作用**：把"无 tm 目标"的门一律当无效装饰门过滤，但自由市场 out00 是**脚本门**，tm=999999999 是原生数据、靠脚本传输出口，不是装饰门。本端没有正确的脚本门处理（`Stage.cpp:728-733` 只对 valid 门发 CHANGE_MAP，SCRIPTED sc=true 走 CHANGE_MAP_SPECIAL 但要求 valid），导致脚本出口门既无光柱也不能用。
**待用户决策**：是否回滚 is_explicit_visible 收窄（让 pt=7 重画光柱）并修 Stage 对脚本门无效 tm 的放行（或由服务端脚本补）。真机 083 同坐标对照未做，声明未验收。

## 问题2：子市场门牌数字被遮挡
### 关键事实
- 地图 910000000，17 个子市场门 = portal 3..19 `in01..in17`，pt=1(INVISIBLE)，tm=910000001..017（数据中此字段是房间编号，非地图目标），三排布局。
- 门牌数字是地图 **Obj 资源**（非 Text:: 动态绘制、非背景烘焙）：`Data/Map/Obj/signboard.img/market/number/<idx>/0`，由 `910000000.img/<layer>/obj/<id>` 摆放（oS=signboard l0=market l1=number l2=帧号 x/y/z）。
- 数字与"灰色石片背板"是同一张 canvas（number/<n>/0 自带木牌+灰石背板），**不是独立石头对象盖住数字**；全图 175 个 obj 中 signboard/market/obj 只用了木拱门(l2=2)和藤蔓(l2=3)，无石块(l2=5/7/10)被摆进本图。
- 35 个 number obj 全部 z=3；`MapTilesObjs.cpp:47-54` 层内先 obj 后 tile，`:33-38` 按 z 插入 multimap；绘制顺序无近期改动（2016 上游代码）。

### 帧尺寸实测（orange-wz）
- `number/0`=39×37、`1`=23×50、`2`=40×50、`3`=39×50 … `9`=38×50（0..9 为 38~40×50 大金字）。
- `number/10`=13×19、`11`=15×19、`13`=17×19、`14`=16×19、`15`=16×19、`16`=17×20、`17`=22×32（10..17 为 13~22px 小素体字）。

### 门号→帧映射（为何恰好是 1/2/10/11/12/13/14 异常）
- 下排 1..6：number/1,2,3,4,5,6
- 中排 7..12：7,8,9,(1+0),(1+1),(1+2)
- 上排 13..17：(1+3),(1+4),(1+5),(1+6),(1+7)
- 两位数门用**两个 obj 拼**成：首位 `number/1`（23×50 大金字"1"）+ 次位 `number/{0..7}`（大金字）。两帧摆放 x 间距仅 ~20px（如 in13：number/1@x595、number/3@x615），而 `number/1` 只有 23px 宽、其余 38~40px 宽——两帧自带的背板互相重叠，窄帧挤进宽帧，造成"数字陷进灰石片"的观感。
- 被框的 {1,2,10,11,12,13,14} 全部含 `number/1`（窄 23px）或 `number/0`（矮 37px）帧；正常门 {3..9,15,16,17} 用 38~40×50 的完整大字帧。
- 所有 number obj 的 y 在同排内几乎相同（下排 -129~-132、中排 -391~-401、上排 -667~-671），z 全为 3 → **排除"位置偏移/z-order 错误/新增石头覆盖"**。根因是**帧宽度/尺寸不一致 + 双帧拼接间距**，属资源问题。

### 结论
根因在资源：`signboard.img/market/number` 帧的宽高/origin 不一致（尤其 number/1 窄 + 两位数首位复用它），导致部分门号视觉错位。修法只动 IMG 资源（或换同版本正确客户端对照帧），**不要动 Stage/MapTilesObjs 绘制顺序**。
历史：全仓文档/git 无本次门牌遮挡记录，属新问题；真机未做资源替换验收。

## 状态
纯只读调查，未改任何源码/live/资源。所有aily临时产物在 `_xy_test_temp/freemarket-portal/`。

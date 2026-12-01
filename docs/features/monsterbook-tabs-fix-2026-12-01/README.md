# 怪物手册：右侧书签点不了 + 首页回归修正（2026-12-01）

承接 `monsterbook-fullfix`。用户真机截图（live SHA b69e5f86）暴露3问题，IDA 全量反汇编（Angel.i64@13337，16函数）逐条定性。

## 问题1：右侧4彩色书签点不了 —— ✅ 已修（源码级根因）

**IDA 实证**：原生无4独立按钮，是单个复合控件2007宿主区(439,25)-(506,220)，点击走 `sub_8601C9@0x8601C9` → `sub_8603DF@0x8603DF` 切tab。

**当前端根因（双因叠加）**：
1. **PRESSED 吞点击（主因）**：`UIElement.cpp:420/441` 只对 NORMAL/MOUSEOVER 派发 button_pressed；当前端 `button_pressed():749` 返回 PRESSED + `sync_infotab_indicators():314-315` 把当前签设 PRESSED → **被点签卡在 PRESSED 永久失效**，tab0 从初始就 PRESSED 更点不了。
2. 坐标：当前端4独立按钮 `Point(450,30+39i)` 与原生复合控件区不等价，但无 live IMG 无法核验 origin，未盲改。

**修法**：`sync_infotab_indicators` / `sync_note_indicators` 选中态由 PRESSED 改 **MOUSEOVER**（UIElement 对 MOUSEOVER 也派发点击，既有视觉区分又保持可点）；`button_pressed` 的 BtInfoTab/BtNote 分支返回 **NORMAL**。

## 问题2：首页"猪猪"怪物名 —— ✅ 已修（上轮引入的回归）

上轮 `monsterbook-fullfix` 我加了"初始选中首张已收集卡"，导致一打开就显示某只怪名。IDA 实证 `LoadMobInfo@0x866c69`：`a3==0 || category==9` → MOBINFO::Clear+return，**原生首页=汇总页，无选中卡**。本轮撤销自动选中（`UIMonsterBook.cpp:210`），构造末尾直接 `refresh_info()` 走汇总。

## 问题3：中间淡轮廓 / 右页图案 —— 非缺口（IDA 定论）

用户问"是不是默认怪物图案"——**不是**。IDA `LoadMobInfo@0x866c69` 无选中卡时 Clear+return 根本不加载立绘；只有选中卡才走 `SP_954_MOB_07DIMG@0x866cd1` 加载 `Mob/07D.img` 立绘。当前端汇总页右页空白（`:621-634`）**与原生一致**。淡轮廓是 backgrnd 底图自带的纹理，不是"缺失默认怪物图案"，无需补。

## 全按钮业务对照（IDA 全量）

| 按钮 | 原生 | 当前端 | 状态 |
|---|---|---|---|
| BtClose 1000(429,8) | 构造0x862702 | :174-177 deactivate | ✅ |
| BtSearch 2000(175,29) | sub_862009→GetText→GetCard精确匹配 | :704-708 do_search | ✅ |
| 控件2005 搜索框(49,30,120x15) | CCtrlEdit + 回车0x862120 | :120-122 + :809-813 | ✅ |
| arrow 2001-2004 | 构造0x8627f6-0x86296d（原生语义未逐字确证） | :709-720 上/下一卡、上/下一页 | ⚠️语义待真机 |
| LeftTab 0..8 (2006复合控件) | UpdateCheckList@0x867be6 勾选态 | :725-734 set_note 分类筛选 | ✅ (选中态本轮修) |
| RightTab 0..3 (2007复合控件) | sub_8601C9切tab+消息500 | :736-750 | ✅ (本轮修卡死) |
| ContextMenu 封面 | BtRegister/BtRelease→SetBookCover | :780-801 右键切封面 | ⚠️等效但UI形态不同 |

## 编译/部署/验证
- 客户端 build EXITCODE=0，SHA `a500a500`，live+回滚源+build 三处统一。
- 服务端本轮无改动。
- **真机未验**：全部 IDA 静态反汇编 + 源码证据，未点测。重验前核对 live SHA=a500a500。

## 真机复验
1. 打开手册首页=汇总页（等级/登记数/特殊/一般/书签），不再显示猪猪名
2. 右侧4书签可点击切换（基本情报/怪物情报/战利品/出没地区）
3. 左侧分类签可反复点击切换
4. 点卡片后右页显示怪名+立绘、HP/MP???
5. 中间淡轮廓是底图纹理（正常），非缺图

## 诚实边界
- 坐标 origin 因无 live IMG 未核验；若书签仍点不了，需真机 probe 命中区（下一步）。
- 4箭头精确语义、ContextMenu UI 形态未逐字闭环，标注待验。
- 淡轮廓来源（backgrnd纹理 vs 残影）未做像素解析，IDA 证实原生总览页不主动画立绘。

# 扩展背包5项真机问题 + 技能窗P0 + 路灯层级（2026-12-01 17:49）

> 用户当前端截图列5项问题。源码/反汇编/编译/部署证据，**真机未验**。

## 已部署
- 客户端全量Rebuild EXITCODE=0（清obj集成四路），产物 `7e1a8b3c7f183530b2a87e0f0d78d9e1026fa07476af0edb58a3e46399377aa2`，live SHA T+8s一致，备份 `_backup_5fix_20261201_174814\`。
- 服务端 package+重启完成（端口8484 OPEN，无异常）。

## 五项逐条
### 1. P0 技能窗打开闪退（0xc0000005）
- 反汇编硬证据：dumpbin live exe 偏移 0xf8250 = `UIElement` 构造内 operator new(0x30) 后 `mov [rax+10h],rax` = **堆损坏延迟检测点**（坏块写链表崩溃），模块自身、非ucrtbase、仅开技能窗懒构造触发，三重自洽。
- 根因：`UISkillBook.cpp:108-114` 技能名截断循环 `namestr.replace(namestr.end()-overhang,...)`，overhang每轮+1、字符串只缩(overhang-2)，长名越过begin()→前向堆越界写。V/VI tab常亮(1017行)+新增长占位名"6转技能"(94-95行)让此路径**首次可达**。
- 修复：UISkillBook.cpp:108-127 双守卫(size>=2且overhang<=size)+LOG_WARN。同模式全技能族扫描无第二处。

### 2. AUTO误收装备 + 未落槽位
- 根因：`StorageBag.accepts`按InventoryType比对(BagWindowHandler.java:64/135-169)，"装备"tab收全部EQUIP；服务端原文档4分类判定全缺。
- 修复：`ItemConstants.java:399-441` 5个用途判定(isScrollBagAllowed 203/204段+白卷2340000 / isOreBagAllowed Maker段 / isChairBagAllowed 301整类 / isMountBagAllowed=CashShopTaxonomy.isMountCatalogItem 190/191/226本端权威 / isCashBagAllowed)；`StorageBag.java:288-319` accepts按tag用途(tab0装备不收/tab1卷轴/tab2椅子+坐骑/tab3矿石/tab4现金)；`BagWindowHandler.java:59-63/104-115/258-283` AUTO全背包正槽按用途扫描收集到对应标签。

### 3. 角色背包功能全废（无法点击/拖拽/查看）
- 根因：`UIBagWindow.h:52 FOCUSED=true` 独占焦点，`UIStateGame.cpp:892-903 focused->send_cursor` 只发给焦点窗，UIItemInventory收不到。
- 修复：UIBagWindow.cpp:481-508 send_cursor开头 is_in_range 外时代理 `inv->send_cursor`；保留FOCUSED=true（改false断搜索框打字，UI.cpp:468-569证据）；ESC走原pending_close零回归。

### 4. 两背包互拖指定数量失效
- 根因：UIBagWindow send_cursor无draggable icon/落点；rebuild_icons用nullptr type（拖不出）。
- 修复：拖入=UIBagWindow.h:82 send_icon override+cpp:424-460识别角色背包图标→DEPOSIT；拖出=h:89-113 BagItemIcon(Icon子类携带kind/slot/itemId，get_inventory_tab=NONE来源标记)+cpp:253-260替换nullptr；UIItemInventory send_icon识别→WITHDRAW。数量=BagPackets.h:37-52 withdraw/deposit加可选short qty(0=整栈零回归)；服务端WITHDRAW splitFromBag按量拆栈(wholeOut防复制)/DEPOSIT copyWithQuantity，available()<4兼容旧包。异步回调按值捕获规避UAF。

### 5. 路灯层级在角色后（应角色后）
- 根因两层：Stage.cpp:297-298角色在Layer循环内、原322路灯draw在其后；GraphicsGL.cpp:2281-2282光晕走独立加色批次glow_quads_soft仅末段flush，永远晚于sprite。
- 修复：Stage.cpp:290-308把Lamps::draw移到Layer循环前(背景侧)+LOG_INFO每图一次；GraphicsGL.h:386-391新增glow_quads_soft_bg批次，cpp:2126flush前移/2178主quads前提交，月光批次soft=false保持末段零回归；WeatherLamps.cpp:350-356删[LAMP]调试块。

## 诚实边界
- 真机未验：P0崩溃消除、AUTO落槽、互拖手感、指定数量拆栈、路灯夜图观感——全需当前端截图验收。
- P0根因是"机制自洽+确定UB消除"最可能结论，diag_trace无技能窗轨迹，非运行时栈100%铁证。
- 分类按用户拍板：5标签文字保留(装备/消耗/设置/其他/特殊)，收集按用途(装备tab不收)；坐骑按CashShopTaxonomy权威判据。
- 并发会话覆盖live exe，验收实时核SHA（本次7e1a8b3c）。未git commit。

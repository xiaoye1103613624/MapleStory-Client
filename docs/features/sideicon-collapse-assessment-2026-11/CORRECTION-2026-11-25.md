# 更正：192 左侧图标评估遗漏「有更新角标 / 成员独立图标 / 箭头」（2026-11-25）

## 触发
用户拿 192 参考端截图（XiaoYe_2026-11-23… / 11-14-32）指出：192 左侧图标会提示"有更新"、有成员时的箭头指示，质疑之前是否完整评估。**截图来源端=192 参考端，只作原生设计证据，不作本端验收证据。**

## 承认遗漏
原 `README.md:29-40` 只评估了折叠钮 `btMain` 与横向弹层形态，**漏评**了：
1. `newIcon`（"有更新"动画角标）
2. 每个成员的独立图标资源（contentsIcon/各成员）
3. 成员有更新/子项时的箭头指示

## 192 一手证据（本机 dump：怀旧岛192整合版/MapleServer192/wz）
`UI.wz/UIWindow4.img.xml` `ShortCutUI` 子树：
- `:11159/:11190/:11195` top(353x33)/middle(353x92)/bottom(353x33) 三段弹层底图
- `:11200` textBox(53x14)
- **`:11205-11226` newIcon/{0,1,2,3} 4 帧 17x17 动画角标 = "有更新"提示**
- `:11227` default(37x37) 占位
- `:11232-11267` btMain 四态 + ani（折叠钮）
- `:11268+` contentsIcon/{default,hekaton,bossArena,crossHunter,...} 成员各自独立图标
`Etc.wz/ContentsShortcut.img.xml:3-27`：BossArena/CrossHunter/ItemPot/Bits/maplechat 各带 toolTip + resourcePath/openUI_idx。
素材源：`E:\MXD\扩展改动\左侧小图标\ICON\{1..21}`（21 组，每组 Appear/Default/Notify 三态）、`icon2/MainNotice.*`（Appear/Default 序列帧）——**Notify/Appear 状态即"更新"动画的素材载体**。

## 本端差距（行号级）
- `IO/UITypes/UIContentsShortcut.cpp`：`newIcon|arrow|更新|角标|indicator` 0 命中；`:69-71` 成员图标用 hekaton/bossArena 互相顶替（无独立资源）。
- `IO/UITypes/UISideIconBar.cpp`：树形侧栏 + 本地 PNG，无 newIcon/箭头状态；与 192 ShortCutUI 弹层是两套体系。

## 结论
192 原生 = 折叠弹层 + 成员独立图标 + "有更新"动画角标（+可能的展开箭头）；本端三者均不完整。原评估判定「高版本有折叠、弹层形态不同」只对了一部分，状态指示层完全漏评。此为评估疏漏，记录纠正。

## 待用户拍板（范围决策，非技术不确定）
A. 按 192 ShortCutUI 完整还原：newIcon 状态 + 成员独立图标 + 折叠弹层，替换/并存于当前树形侧栏。
B. 只在当前侧栏上补状态层：给 folder/leaf 加"有更新"角标（用 192 newIcon 序列帧）+ 展开箭头，保留现有树形 flyout。
C. 保持现状，仅记录差异不实现。

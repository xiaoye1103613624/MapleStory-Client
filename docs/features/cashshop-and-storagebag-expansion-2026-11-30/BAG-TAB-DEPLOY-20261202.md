# 扩展背包分类tab不可见——真根因修复部署（2026-12-02 22:08）

> 用户："扩展背包前面的问题全存在，根本不具备完整背包功能，分类标签什么没有"。7轮返工后找到真根因。真机未验。

## 真根因（7轮没揪到的那一行）
- `UIBagWindow.cpp:107`(原) `nl::node Item = nl::nx::UI["Item"]` —— 无 .img 后缀的顶层节点，**IMG后端恒空**。
- 背景fallback用对了 `:95 nl::nx::UI["UIWindow.img"]["Item"]["backgrnd"]` → 背景显示；tab用错根节点 → 退化成无贴图AreaButton + 文字invalid → **看不见**。完全对上截图。
- 原生范本 `UIItemInventory.cpp:187` 用 `UiAssetResolve::window("Item")`(:74 include UiAssetResolve.h) → UIWindow2.img优先/UIWindow.img兜底(UiAssetResolve.cpp:45-58)。

## 修复（file:line）
- UIBagWindow.cpp:5 新增 include UiAssetResolve.h
- :95 背景fallback `UI["Item"]`→`UiAssetResolve::window("Item")`（:97正确fallback保留）
- :112 tab根同上（原:107）；下游New/Tab分支不变
- 只改1文件3处；KINDS=5本端分类语义(用户明确要的角色背包同款分支)、交互、协议全不动。

## 4症状同根(无独立根因)
tab不可见→点不到→kind卡0(h:231默认)→卷轴(kind=1)看不到(:299)、拿不出放不进(:287/724/747)、槽位数量看不出(:410)。卷轴数量0显示逻辑:319-336已独立实现，随kind解除即生效。

## 部署链澄清（差点甩锅"代码没部署"）
- 核查时live=3868038e=build-nxcache-perf-20261129产物，但obj mtime 21:03/exe 21:06/部署21:07——**今天用当前源码重编、只是沿用旧目录名**，含当前bag代码独有字面量("整理"/"扩充"/"是否扩展背包")。故"代码没部署"不成立。

## 验证
- tab节点真像素：_wz.py解析live UIWindow.img/UIWindow2.img，Item/New/Tab0(0..4)34x18/Tab1(0..4)34x19/Item/Tab disabled/enabled各0..4，全bitmap；Tab0/0导出PNG验证。orange-wz MCP本会话工具未注册(端点10012在)，按AGENTS §2回退_wz.py留证。
- 编译：build-lead-final-20261201.bat EXITCODE=0，error=0。
- 部署：SHA 31e1ab774050b75b49afae93268c3077999fc23c1c56d0a65936dd799c83e13f，T+8s一致，备份_backup_bagtab_20261202_220817。

## 真机未验/边界
未真机点测tab可见/切换/拖拽/卷轴数量。验收时实时核SHA(本次31e1ab77)。参考端4分类(Ore/Scroll/Chair/Cash)与本端5分类语义不同——本端是用户明确要求的"角色背包同款tab分支"，未改回4分类。

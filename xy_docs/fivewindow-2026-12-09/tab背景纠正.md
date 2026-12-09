# 5窗tab页签"蓝灰条"纠正（2026-12-09）· SHA 392e84da

## 用户质疑（当前端截图）
"tab分页背景是自绘的？原生不应该是白灰色或者粉色吗？应该和背包tab背景一样吧？"——用户判断对。

## 根因（orange-wz 实测证据，100%坐实）
用 orange-wz MCP（端点10012，GMS IV TSPHKw==，128B key）导出并统计贴图主色：
- `UserList/Tab/enabled/0`（5窗页签贴图，27×15）：主色 **#FFFFFF纯白(74像素) + 透明背景 + 红棕描边**；放大10x看图确认是"好友"两个白字——**贴图本身是纯文字，无底板**。
- `Basic.img/Tab/left0/middle0`（我上轮画的底板）：主色 **#CCDDEE浅蓝灰 + #335577深蓝**——**这就是用户截图里蓝灰条的来源**。
- 背包tab机制（UIEquipInventory.cpp:68-90 `try_tab_canvas_btn`）：直接吃 `Tab/enabled|disabled/<n>` 裸canvas当TwoSpriteButton两态贴图，**不画任何底板**，背景色/文字色在贴图里。

## 结论
083 5窗页签 = 纯文字帧（选中白字enabled、未选中粉/灰字disabled），**没有独立底板**。子代理cs-r303-tab-audit"截图有灰/粉背景框=立体底板在Basic.img/Tab"的判断是**误判**——把文字描边/选中高亮看成了底板。当初12-04注释"无底板、带背景改动叠字已撤销"其实是对的。我上轮(阶段A之前)错信子代理画了Basic.img/Tab蓝灰九宫格，导致蓝灰条。

## 修复
`IO/UITypes/UIUserList.cpp`：
- 删 draw() 里的 draw_tab_baselines() 调用。
- 函数体改no-op（保留.h声明避免连带改动），注释说明纠正原因。
- 页签恢复用 UserList/Tab/enabled|disabled 纯文字帧，与背包tab同款机制 → 选中白字、未选中粉/灰字。

## 构建/部署/自测
- 全量编译EXIT=0；exe 392e84da / locale 双SHA一致。
- 启动轮询到loop:enter，进程到达进游戏——无崩溃。

## 真机未验
页签颜色观感（白字/粉字，无蓝灰条）需真机打开好友列表窗截图确认——我无GUI点击能力。但页签贴图颜色已由orange-wz导出+像素统计100%确认（证据比真机截图更底层）。

## 回滚
恢复 draw_tab_baselines 调用与函数体（git diff 可见上一版）。

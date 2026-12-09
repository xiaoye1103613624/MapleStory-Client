# Layout QA — QuestAlarm（任务引导/提醒浮窗）/ v1

- 日期：2026-12-08
- 基准：原生 Angel `CUIQuestAlarm::Create@0x8881cb` + `Draw@0x885eb8`（IDA） + orange-wz `UIWindow.img/QuestAlarm` 四段实测
- 结果：**源码级 PASS**（逐项按契约核算；真机视觉待用户验收）

## Layout Contract

```yaml
layout:
  scale: 1x
  bg:
    id: QuestAlarm
    segments:
      max:    { node: backgrndmax,    size: [223, 25] }  # 顶段
      center: { node: backgrndcenter, size: [223, 18] }  # 行段/竖铺
      bottom: { node: backgrndbottom, size: [223, 5]  }  # 底段
      min:    { node: backgrndmin,    size: [223, 20] }  # 0 行最小化
  content_regions:
    - { name: panel, rect: [0, 0, 223, "rows*18+30"], fill_hint: segmented_bg, padding: [0, 2, 0, 2] }
  overlays:
    - { id: tip,   region: max,    ink_top: [25, 2],  font: A11M }   # 抬头画在顶段
    - { id: slotN, region: center, ink_top: [10, "25+i*18+3"], font: A11M, pitch: 18 }
  sibling_rules:
    - { group: [slot0..slot4], align: left-ink-top, pitch: 18, tol_px: 1 }
  grid: 1
  tol_px: 1
```

## 校验表

| ID | 控件/规则 | 期望（原生证据） | 实测（本轮源码） | 判定 | 建议 |
| --- | --- | --- | --- | --- | --- |
| L1 色区归属 | 背景段 | max 顶 25 + center 竖铺 18 + bottom 底 5（orange-wz） | `draw()` 按 `rows*18+30 = 25+rows*18+5` 拼 max(0)→center(y=25 起每 18)→bottom(panel_h-5)；0 行用 min | PASS | — |
| L1 兜底 | 无段时空洞 | 段缺失仍可读 | `ColorBox(223,panel_h,TUNA,0.80)` 打底 | PASS | — |
| L2 安全区 | 文字在板内 | tip 墨迹顶 y=2（max 段）、末行 ≤ panel_h-5 | rows=N：末槽 ink_top=25+(N-1)*18+3 ≤ N*18+30-5；有余量 | PASS | — |
| L3 边距 | 左缘内缩 | 原生 x=25(tip)/10(槽) | tip x=25、槽 x=10 直取；`y_for_ink_top` 反解墨迹顶，不抄绘制点 | PASS | — |
| L4 兄弟对齐 | 行距 | 18px（`arg0+=18` / `sub_88811A/18`） | 任务行统一 `25+i*18+3`，i++；旧 16px 行距已废；tip 在 max 段不参与行距 | PASS | — |
| L4 面板高 | 高度公式 | `nHeight = sub_88811A()+30` | `panel_h = rows*18+30`（rows=任务行数）；`dimension` 同步 | PASS | — |
| L5 原生习惯 | 窗宽/位置 | 宽 223（Create nWidth:223） | `LAYER_WIDTH=223`，`position.x=new_width-223-20` 保留旧右缘留白 | PASS | — |
| 空态 | 0 行 | 最小化用 backgrndmin | `rows<=0` 时画 `bg_min` + 抬头 tip 返回 | PASS | — |

## 尺寸核算（rows = 5 slots，tip 为抬头不占行的例子）

- panel_h = 5×18+30 = 120 = 25(max) + 5×18(center) + 5(bottom)
- 段：max y=0..25；center y=25/43/61/79/97（5 段，至 bottom_y=115）；bottom y=115..120
- 文字墨迹顶：tip y=2（max 段）；slot0 y=28、slot1 y=46 … slot4 y=100 —— 全部落在 center 段带内，末行余 15px

## 真机验收清单（用户执行）

1. 触发任务进度（MessagingHandlers→QuestAlarm）：浮窗有完整四段背景，不再只有顶部一条。
2. 5 条进度同时显示：行距均匀 18px，文字不被裁切、不压出底板。
3. 进度过期逐条消失：面板高度随之收缩，背景段数同步减少，无残留空板。
4. F4/F11 SoftKey 开 QuestAlarm：位置在右侧、右缘留白 20px，与其它 HUD 不重叠。

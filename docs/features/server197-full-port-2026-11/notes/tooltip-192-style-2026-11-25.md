# 装备 tooltip 扩展属性区 192 原生样式还原（2026-11-25）

## 证据来源

- **orange-wz MCP**（127.0.0.1:10012，v192 零 IV `AAAAAA==` + 128B key）只读解析
  `E:\MXD\【2023.8.8江浩生日福利】怀旧岛192整合版\怀旧岛192客户端\冒险岛online192\Data\UI\UI_003.wz`
  → `UIToolTip.img`。导出脚本 `tools/_owz_192_tip_export.py`，节点 PNG + 清单在
  `evidence/uitooltip_192/`（PNG 被 gitignore，仅留清单与导出脚本可复现）。
- **原生节点事实**：
  - `Item/Equip/Star/{Star,Star0,Star1}` 均 11×10 canvas：
    `Star`=黄星(激活)、`Star0`=灰星(未激活)、`Star1`=青星(备用态)。
  - `Item/Equip/AddOption/0..5` 尺寸 20/1/25/31/37/43 × 11，像素为**粉色"+"数值底板**
    （非"品级图标"）。原生 tooltip 潜能区是纯文本「属性名：+数值」，不画该底板。
  - `Item/Equip/Summary/{incline,decline,icon}`、`YellowNumber`。
  - `Item/GrowthInfoGauge/box` = 239×13 灰槽 canvas；`gauge/{0,1,2}` 每帧 1×9 绿色填充竖条。
    该节点挂在 `Item/` 下，非 `Item/Equip/`。
- **视觉参照**：用户给的本端实现图（图1）与原生正确版（图2）；仅作残余视觉校准，主结论来自 IMG。

## 逐条差距与修复（行号为修复后 EquipTooltip.cpp）

| # | 现象（图1本端） | 根因 | 修复 |
|---|---|---|---|
| 1 | 潜能每行尾斜向紫色方块 | `draw_pot_grade_icon` 把 `AddOption/idx` 当品级图标画在 `Text::width()`(逻辑宽) 之后 | 主窗/对比窗共 4 处绘制全删；品级角标仍由图标框右上 `draw_grade_badge` 显示 |
| 2 | 星之力激活星是灰星、且从无黄星 | 构造时 `starTex[0]=Star0(灰)/[1]=Star1(青)`，`i<sf` 画 [0] | 改 `starTex[0]=Star(黄)/[1]=Star0(灰)`，青星仅取证保留 |
| 3 | 顶部固定 10 格 + 灰星尾 | `STAR_SLOTS=10` 满格画法 | 改为只画实际 `sf` 颗黄星、整体居中，无灰尾（192 canvas 与 095 回退两条路径都改） |
| 4 | 底部「星之力 12 **********」文字行 | 主窗/对比窗各构造一条 `star_line` | 删除两处构造与绘制；`starforce` 保留供顶部星排使用 |
| 5 | 附加潜能标题紫色 | `bonus_title` 用 `Color::Name::VIOLET` | 图2像素采样为琥珀色(R>G>B, 如174/158/70)，改 `ORANGE` |
| 6 | 道具经验下方 ITEM LEV/EXP 两条空白/错位条 | 读 `Item/Equip/Growth/backgrnd`(237×26)+`Guage/0/0`(1×3)，节点/尺寸都错 | 改读 `Item/GrowthInfoGauge/box`(239×13)+`gauge/0`(1×9)，旧节点作兜底；常量 W=239/FILL_H=9/X=12，填充 y 偏移 11→2 |

## 未在此次范围

- 潜能/火花/宝珠**数值本身**（如攻击+94 vs 原生+158）来自测试数据，非渲染逻辑。
- 「突破上限武器 / 可突破次数」等原生行依赖突破字段数据；本轮数据为 0 故不显示，非样式缺失。
- 潜能文案格式（自带 `+`）属 locale 文案层，本次保持。

## 验证与声明

- 客户端隔离 obj 全量构建 EXITCODE=0；产物部署 live 并核对 SHA `d4904da3...`（本轮最终值以提交时为准）。
- 临时诊断垫片 `equip_trace` 已按 skill 门禁15 清除，无 DBG 残留。
- **未真机点测**：以上为 IMG 节点取证 + 源码 + 构建证据；请上游戏悬停装备截图（本端）复核。

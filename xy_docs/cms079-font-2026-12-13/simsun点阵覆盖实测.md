# simsun.ttc 点阵strike覆盖实测（2026-12-13）· PIL getmask

## 决定性数据
PIL ImageFont.truetype(simsun.ttc, ppem).getmask('力量') 量mask高度：

| ppem | mask高 | 判定 |
|---|---|---|
| 10 | 10 | 点阵strike命中(满格) |
| 11 | 11 | 点阵strike命中 |
| 12 | 12 | 点阵strike命中 |
| **13** | **12** | 回退矢量(不满格) |
| 14 | 14 | 点阵strike命中 |
| **15** | **14** | 回退矢量 |
| **18** | **17** | 回退矢量 |
| **22** | **21** | 回退矢量 |
| **24** | **22** | 回退矢量 |

**结论：simsun.ttc 内置点阵strike只在 ppem 10/11/12/14；13/15/18/22/24 回退矢量抗锯齿(糊)。**

## 与本端字号档对应
- 本端字号档：A11(11)/A12(12)/A13(13)/A14(14)/A15(15)/A18(18)/A22(22)/A44(44)。
- simsun点阵命中：A11✓ A12✓ A14✓；**A13✗ A15✗ A18✗ A22✗ A44✗**。
- 全端字号分布：A11系613处、A12系195处——**大部分UI用A11/A12，本应命中strike**。
- 用户反馈"装备属性清晰(A13)、其它糊"——与"A13回退矢量"矛盾，需真机确认装备正文实际用的档(bodyfont A13B/A13M，bold路径A13B用FontPathBold)。

## 修复方向（待实施）
1. 默认face改用simsun.ttc(点阵覆盖A11/A12/A14)。
2. 把无strike的字号档映射到最近有strike档：A13→A12或A14、A15→A14。但改字号会影响布局宽度——风险。
3. 或：给这些档加载时用FT_Select_Size强制选最近strike(改addfont，FT_Set_Pixel_Sizes(ppem)改成FT_Select_Size(index))——字模清晰度提升但字号视觉变了。

## 真机未验
PIL getmask为静态量取；未真机截图。装备A13清晰的真机现象与静态数据的矛盾未解释。

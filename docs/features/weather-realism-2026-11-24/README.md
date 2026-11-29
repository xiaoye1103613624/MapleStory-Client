# 天气真实感合并轮（2026-11-24）

> 分支：当前开发分支  
> 范围：路灯光源锚点、天体光晕遮挡、多平台堆积、粒子主导风、草木摇摆 MVP。

## 1. 改动摘要

| # | 项 | 实现 |
|---|---|---|
| 1 | 路灯光源对齐灯罩/灯泡 | `WeatherLamps`：sprite 画在放置点；glow=`dx/dy`；灯丝=`cdx/cdy`；删除 `kLampLiftY` |
| 2 | 月亮等天体光在建筑后 | `Fx::draw_moon_glow` 在 `draw_sky` 后、tilesobjs 前；路灯光晕仍在场景后 |
| 3 | 堆积覆盖更多平台 | `WeatherGround`：视口内枚举 foothold，`ground_below(wx)` 落点；`ACCUM_MAX=120`；拒收重试 |
| 4 | 雨雪斜落 + 阵风 | `WeatherWind`（sky+token 主导阵风）接入 `Fx::draw_particles` |
| 5 | 草木摇摆 MVP | `WeatherSway`：acc1 nature 白名单、CPU 剪变帧、`Obj::draw` 替画；单文件 Obj 加载 |

## 2. 堆积「不是每块板都有」说明

仍属设计边界：陡坡拒收、边缘探针、每图上限、只在户外 `allow_falling` 天空增长。本轮已去掉「每列只打最上板」的系统性漏积。

## 3. 摇摆边界

- 仅白名单 `acc1/grassySoil/nature|nature1`，最多 32 棵 + 3M 像素预算。
- 无 COM shear：行剪切 MemoryTexture；失败则保留原 Obj。
- 绳索/全表 weathersway / clump 拆分未做。

## 4. 验收清单

- [ ] 夜景路灯光心贴灯泡/灯罩，不上下偏
- [ ] 月光晕被屋檐/墙挡住；路灯仍照亮前景
- [ ] 雪天视口多层平台有积雪斑块
- [ ] 风雨雨雪明显斜向；同 sky 风向稳定
- [ ] 射手村白名单草木随风摇、基座不滑；换图无残留

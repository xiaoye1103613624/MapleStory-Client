# 方案B：1bit单色光栅化字模（079位图字观感）开发文档（2026-12-13）

## 用户选择
方案B（GDI SingleBitPerPixelGridFit 1bit字模）——目标：文字硬边、无抗锯齿灰边，观感≈079位图字模。

## 实现策略（技术等价，优于硬上GDI）
- 先例 daily-checkin 的 `SingleBitPerPixelGridFit` 是**离线PS合成PNG**，非运行时管线，不能直接套。
- FreeType 原生 `FT_LOAD_TARGET_MONO` = 单色光栅化 + 针对1bit的auto-hinting（笔画规整），**等价于 GDI SingleBitPerPixelGridFit**，且无Windows GDI依赖。这是方案B的正确运行时实现。
- 与方案A（8bit灰阶上传后二值化）的本质区别：B用单色光栅化器直接产出1bit字模（hinting不同、笔画更规整、更接近079预设点阵），A是在灰阶上后处理。

## 技术关键：mono位图解包
`FT_LOAD_TARGET_MONO` 产出 `g->bitmap.pixel_mode=FT_PIXEL_MODE_MONO`：每行按**bit**打包（1字节=8像素），`pitch`按字节计。当前上传代码按 `GL_RED`（1字节=1像素）处理——直接用会字宽错乱。必须逐bit解包成0/255字节数组：
```
for row in 0..h:
  for col in 0..w:
    bit = (mono[row*pitch + col/8] >> (7 - col%8)) & 1
    tight[row*w+col] = bit ? 255 : 0
```
解包后按原 `GL_RED` 上传，上层完全不用改。

## 改动点（行号级，GraphicsGL.cpp）
1. 新增 helper `unpack_mono_to_tight(FT_Bitmap&, w, h) -> vector<unsigned char>`（文件内namespace或静态函数）：按上述解包；若 `pixel_mode != FT_PIXEL_MODE_MONO`（兜底）则走原8bit pitch→tight逻辑并二值化(>=128?255:0)。
2. `addfont` 第一处（:354 FT_Load_Char 用 `FT_LOAD_RENDER | FT_LOAD_TARGET_MONO`）后的上传循环（:397-418）：tight 生成改用 helper。
3. `addfont` 第二处（:388 的 FT_Load_Char + 上传）同样改。
4. `get_wide_glyph`（:521 FT_Load_Char + :550-570 上传）同样改。
5. 保留 g->bitmap 度量(ax/ay/l/t/w/h)读取不变——MONO模式这些仍有效。
6. 不动shader（之前step失败已revert）、不动face、不动字号档。

## 风险
- MONO hinting 在小字号(11px)可能笔画断裂/粘连——真机需对比。
- 备用开关：加 `bool mono_glyph` 成员（Configuration或硬编码默认true），出问题可切回8bit。
- 全端文字受影响（helper全局）——这是"全位图字模架构"的预期效果。

## 工程纪律
实现→编译→部署(git show HEAD:locale)→实时核对双SHA→启动自测。

## 真机未验
观感需真机截图对比079基准；本次只实现+启动验证。

## 回滚
git revert 本轮改动。

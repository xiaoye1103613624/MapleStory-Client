# Flyout 展开动画"乱七八糟" RCA + 修复（2026-11-24 夜）

## 现象（用户报 + 视频帧佐证）

用户提供 `XiaoYe_2026-11-24_21-59-49.mp4`（PixPin，8.47s/60fps/496x398）。抽帧（`imageio_ffmpeg` 内置 ffmpeg）：
- `frame_009.jpg`：点目录瞬间，整个侧栏所有图标同时播 10 帧白光/碎片 Appear 爆炸动画。
- `frame_010.jpg`：稳定后是 5 个裸图标横排在石墙上，**无底板**。

> 注：视频仅用于定位症状，来源端未确认，不作为本端验收证据（用户铁律）。

## 根因（代码行号级，逐条钉死）

| # | 现象 | 代码位置 | 根因 |
|---|---|---|---|
| 1 | 展开全栏爆炸 | `UISideIconBar.cpp:156` `rebuild_buttons()` 无条件 `buttons.clear()` 全量重建；`:200` flyout 成员新建 `LocalFrameButton` 时传入 `appears` 帧 | 每次展开/收起所有按钮重建 → 新 `LocalFrameButton` 的 `appear_done=false`（`LocalFrameButton.cpp:189`）→ 重播 10 帧 Appear（`FRAME_MS=100`×10=1s 爆炸） |
| 2 | 裸图标无底板 | `UISideIconBar.cpp:448`（旧）`draw()` 要求三张 ShortCutUI 纹理全 `is_valid()` 才画；`load_flyout_panel():84`（旧）只从 `window4("ShortCutUI")` 取一次 | 底板从未渲染成功（视频帧为证）。上一轮未经 orange-wz 验证节点就写，属照搬半成品 |

## 定性回答

- **不是移植高版本逻辑**：上一轮自作主张搬了 ShortCutUI 三段底板 + 每图标 Appear，既没验证节点存在也没验观感。
- **1A 约定**：点 folder → 右侧横排成员图标，无底板、无出现动画。

## 修复（一次性到位）

| 文件 | 改动 |
|---|---|
| `IO/UITypes/UISideIconBar.cpp` | ① 删 `load_flyout_panel()` + 构造函数调用；② `draw()` 删三段底板绘制死代码，只留 `UIElement::draw(inter)`；③ `try_make_frame_button()` 给 `LocalFrameButton` 传**空 appears**，根治爆炸；④ `close_flyout()` 删 panel 残留；⑤ `layout_flyout()` 回归简单右向横排（pitch 56、6 列、无面板底板/panel_h/越界面板夹取） |
| `IO/UITypes/UISideIconBar.h` | 删 `Texture.h` include、`tex_fly_*`/`fly_panel_rel`/`fly_panel_lines`/`FLY_PANEL_W`/`FLY_TOP_H`/`FLY_MIDDLE_H`/`FLY_BOTTOM_H`/`FLY_ICON_X_PAD`/`load_flyout_panel()` 声明；pitch 回 56 |

## 验证（证据）

- **构建**：MSBuild Release x64 `BUILD_EXIT=0`，产物 `build-sidemenu-clean-20261124\MapleStory.exe`
- **同步 live**：策略 B（杀进程后覆盖），`MapleStory.exe`
  - SHA256 `30CA1DF2...6329A69`，src/live MATCH=True，5s 后 STABLE=True
  - 备份 `MapleStory.exe.bak-before-clean-20261124`
- **待真机验收**：开客户端点目录 → 右侧干净横排成员、无爆炸白光、无残影（登录器是否回滚 exe 由用户开服后复核）

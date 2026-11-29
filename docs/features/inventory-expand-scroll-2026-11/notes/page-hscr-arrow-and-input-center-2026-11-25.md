# 翻页箭头改 HScr5 + 页码居中修复（2026-11-25）

> 用户指出两点：① 翻页 UI 应使用 `Basic.img/HScr5/enabled` 的左右小箭头；
> ② 页码未落在背景输入框中心轴，严重偏左。本文为代码级结案与布局 QA。

## 1. 证据（orange-wz MCP，128B key / TSPHKw==）

资源根：`E:/MXD/BeiDou-Client-xy/Data/UI/Basic.img`

| 节点 | 尺寸 | 内容 |
| --- | --- | --- |
| `HScr5/enabled/prev0` / `prev1` / `prev2` | 13x15 | 蓝底白左箭头（按帧渐变） |
| `HScr5/enabled/next0` / `next1` / `next2` | 13x15 | 蓝底白右箭头 |
| `HScr5/disabled/prev` / `next` | 13x15 | 灰色左右箭头 |
| `BtHide2/normal` / `BtHide3/normal` | 12x12 | 旧用箭头（非原生翻页箭头） |

导出样图：`tools/_owz_arrows/HScr5_enabled_prev0.png`、`..._next0.png`、`..._disabled_prev.png`。

## 2. 代码级根因

### 2.1 箭头素材错位
`IO/UITypes/UIItemInventory.cpp:326-347`（旧）用 `Basic.img/BtHide3`、`BtHide2`
作上一页/下一页，是「隐藏/收起」语义的按钮，不是滚动条翻页箭头。

### 2.2 页码严重偏左
`IO/UITypes/UIItemInventory.cpp:351`（旧）构造 `Textfield` 用
`Text::Alignment::CENTER`，但：
- `Graphics/GraphicsGL.cpp:1540-1548`：`CENTER` 的含义是「以 draw 原点为中心」，
  `line_x -= ax/2`；
- `IO/Components/Textfield.cpp:55-70`：draw 原点 = `bounds.get_left_top()`，
  即输入框**左缘**。

于是数字中心落在框左缘，24px 宽框里偏左约 12px —— 即用户看到的"严重偏左"。
仓库内其它 12 处 `Textfield` 全部用 `LEFT`，此处是唯一 CENTER 用法，属语义误用。

## 3. 修复（一次性改完）

| 位置 | 改动 |
| --- | --- |
| `UIItemInventory.cpp:50-52` | 显式 include `Graphics/Texture.h` |
| `UIItemInventory.cpp:80-127` | 新增 `HScrArrowButton`（轻量 Button 子类，直接画 Texture，支持 normal/pressed/disabled 三态） |
| `UIItemInventory.cpp:326-368` | 翻页三件套箭头改 `HScr5/enabled/prev0|next0`，pressed=`prev1|next1`，disabled=`HScr5/disabled/prev|next`；箭框尺寸 12x12→13x15，重算 y=268（中线 275） |
| `UIItemInventory.cpp:355-358` | 页码 `text_shift.x = page_input_dim.x()/2`（=12），补偿 CENTER 语义与 Textfield 原点的错位；垂直仍用 `center_text_vertically` 按字模现取墨迹 |

翻页链路（按钮 id→`button_pressed`→`change_page`→`apply_page`→`sync_page_chrome`→输入框回写）
完全未动；`BtCashshop` 定位与显隐解耦契约未动。

## 4. Layout QA — 展开态翻页三件套 / v3

- 结果：**PASS**（几何按 1x；资源 origin 均 (0,0)，由 orange-wz 实测）
- Layout Contract：`bg=Item/FullBackgrnd (603x289)`；`anchor=BtCashshop 左缘 (W-113, 266..284)`；
  `content_regions=page_trio`；`overlays=[prev, input, next]`；`grid=4`，`tol_px=1`。

| ID | 控件/规则 | 期望 | 实测 | 判定 | 建议 |
| --- | --- | --- | --- | --- | --- |
| L1 | 三件套垂直中线 | 与 BtCashshop 中线 275 对齐 | 箭头 268+7=275；输入框 267+8=275 | PASS | — |
| L2 | 三件套横向区间 | prev 左缘 = W-177，next 右缘 = W-134 | `prev_x=W-177`、`input_x=W-161`、`next_x=W-134` | PASS | — |
| L3 | 兄弟间距 | gap_inner=3、gap_edge=8（4/8 网格允许 3 为像素级贴合） | 同上 | PASS | — |
| L4 | 页码水平居中 | 数字中心 = 框中心 = `input_x+12` | `text_shift.x=12` + CENTER 的 `-ax/2` | PASS | — |
| L5 | 页码垂直居中 | 墨迹中心 = 框中心 `input_y+8` | `center_text_vertically(16)` 按字模墨迹 | PASS | — |
| L6 | 原生素材归属 | 箭头来自 HScr5 prev/next | 实测节点 + 导出 PNG | PASS | — |
| L7 | 禁用态可见 | 首页 prev 灰、末页 next 灰 | `sync_page_chrome` 设 DISABLED → `disabled_` 纹理 | PASS | — |

## 5. 构建与验收边界

- 配置：`Release|x64|v142`，`OutDir=build-page-hscr\`，`IntDir=build-page-hscr-int\`。
- 日志：`build-page-hscr.log`，exit 0，无 `error C` / `error LNK`。
- 产物：`build-page-hscr/MapleStory.exe`，5,818,368 B，mtime 2026-11-25 14:33:07 +08，
  SHA256 前 16 `0D12056473C5F087`。
- **未部署 live**（`E:\MXD\BeiDou-Client-xy\MapleStory.exe` 未覆盖）；真机验收待用户确认后执行。
- 真机验收清单：展开背包 → 箭头为蓝底白左右箭头且与「扩充道具栏」同中线；页码「1」在灰框正中；
  点箭头/滚轮/输入跳页三视图联动；首页 prev 灰、末页 next 灰；折叠态三件套隐藏。

# Layout QA — 系统设置四下拉文字垂直定位 / v1

- 日期：2026-12-14
- 证据截图（用户确认=当前端 live）：
  - `XiaoYe_2026-12-14_20-07-08.png`（307×409，系统设置全景）
  - `XiaoYe_2026-12-14_20-08-17.png`（183×214，窗口大小分辨率列表放大）
- 源码：`IO/UITypes/UIOptionMenu.cpp` / `.h`
- 结果：**PASS（源码层）**；真机复验待用户截图确认

## Layout Contract

```yaml
layout:
  scale: 1x
  bg: { id: SysOpt_backgrnd, size: [299, 396] }
  content_regions:
    - { name: combo_path,   rect: [68, 127, 172, 17], fill_hint: white_combo, default_align: left }
    - { name: combo_mob,    rect: [68, 278, 172, 17], fill_hint: white_combo, default_align: left }
    - { name: combo_res,    rect: [76, 343, 184, 18], fill_hint: white_combo, default_align: left }
    - { name: combo_lang,   rect: [76, 366,  78, 17], fill_hint: white_combo, default_align: left }
  overlays:
    - { id: current_text_PATH/MOB/RES/LANG, region: <对应combo>, align: left+center-y, clip: true }
    - { id: list_row_text, region: <列表行带>, align: left+center-y, clip: true }
    - { id: lang_label, region: 左列标签位, align: left+center-y }
  sibling_rules:
    - { group: [combo_path, combo_mob, combo_res, combo_lang], align: left-x≈68..76 }
    - { group: [lang_label, combo_lang], align: center-y, gap: 8 }
  grid: 4
  tol_px: 1
```

## 根因（file:line 级）

| # | 结论 | 证据 |
| - | - | - |
| R1 | `Text::draw` 的 y 是**基线**，不是墨迹顶：`char_y = y + ay - bitmap_top`（GraphicsGL.cpp:1982），墨迹顶 = `y + ink_offset()`（Text.h:152-170）。现有 5 处下拉文字直接写 `y+2`/`y+3`，把字压到行底 | UIOptionMenu.cpp 旧 `:954/:981/:1012/:1107/:1134` |
| R2 | 截图实测（20:08 放大图逐行像素扫描）：分辨率列表行高 18px，每行文字墨迹只占底部 9px（y18-26 落在行顶5..26、y36-44 落在行顶23..44…），高亮带（olive y168）与 "1920×1080" 文字（y180-188）**错开一行视觉** | 测量脚本 `_xy_test_temp/measure_sysopt_combo_20261214.py` |
| R3 | 收起态 "-1920 x 1080" 的横杠是 `Text` 被裁到行底后与盒体下边框叠加的视觉，不是数据错误（locale `sysopt.combo.resolution.5=1280 x 720`） | `locale/zh-CN.ini:232` |
| R4 | 语言行 `LANG_X=170/W60` 使 CN 盒体 x=170..248 压在「确定」（OK_X=194）按钮上；标签 `LANG_LABEL_X=124` 贴在按钮条中部，与上方 x≈8 的行名不成列。截图 20:07 放大图实锤 | UIOptionMenu.h 旧 `:333/:335` |
| R5 | 四个下拉（截图位置/怪物情报/分辨率/语言）共用 `y+2|+3` 错误范式——用户所说"四个下拉一个通病"成立 | 源码 5 处（含展开/收起） |

## 修改点

1. 新增统一定位函数 `combo_text_y(text, row_top, row_h)`（`UIOptionMenu.cpp:930`）：
   `ink_h = height() - ink_offset()` → 墨迹带垂直居中于 `row_top..row_top+row_h` → `y_for_ink_top()` 反解绘制点。字体/字号变化自动跟随，不再手抄像素常数。
2. 5 处绘制全部改走 `combo_text_y`：`draw_combo`（收起·截图/怪情）、`draw_combo_list`（展开·截图/怪情）、`draw_meta_combo`（收起·语言）、`draw_meta_list`（展开·语言）、`draw_resolution_combo` + `draw_resolution_list`（收起/展开·分辨率）。
3. 语言行左移：`LANG_X 170→76`（与 `RES_COMBO_X` 同列）、`LANG_LABEL_X 124→8`（贴左列行名）；语言标签垂直也改走 `combo_text_y`。
4. 展开方向、命中区、高亮行逻辑未改（12-10 已修为向上展开，与绘制同源）——本轮只修"文字偏下"。

## 验收表

| ID | 控件/规则 | 期望 | 实测（修改后） | 判定 | 建议 |
| - | - | - | - | - | - |
| L1 | 收起态文字色区归属 | 墨迹带完整落在 17/18px 白盒内，不压上下边框 | `combo_text_y` 按 ink_h 居中；A12M ink≈13px→上下各 2px 余量 | PASS | — |
| L2 | 展开列表行文字 | 每行墨迹带居中于 18px 行带，高亮行文字与高亮块对齐 | 行带顶 `lt.y+i*COMBO_H`，文字与 `current` 高亮块同基准 | PASS | — |
| L3 | 兄弟对齐·四下拉左沿 | x≈68/76 同列 | PATH/MOB=68、RES/LANG=76 | PASS | — |
| L4 | 语言标签与 CN 盒体 | `LANG_LABEL_X=8` 贴行名列，`LANG_X=76` 不压 OK(194) | CN 盒体 x=76..154 < OK_X=194，右缘留 40px | PASS | — |
| L5 | 数值稳定性 | 选中态/显示值同源 | 未改 `sysopt_res_tier`/`mob_info` 等读写链 | PASS | — |
| L6 | 真机复验 | 截图确认文字居中 | 用户点测待执行 | 未验 | 请开系统设置逐一点开四个下拉截图 |

## 部署 / SHA 核对

- 源码修复时间：2026-12-14 20:35:15（`UIOptionMenu.cpp` / `.h`），此后未再改动。
- 最终全量 Release|x64 构建（含本修复 + 其他会话同轮已修的 `UIShop.cpp`）：
  - 产物：`_xy_test_temp/build-sysopt-final-20261214/out/MapleStory.exe`
  - SHA256：`60DA113F0FA151B6F037AB18BF7C6348B9E66ADA563D73CB7A391186A2314933`
  - 大小：6554112 字节；构建日志无 error（仅 LNK4098/4099 警告）。
- live 状态（21:36 核对）：`E:\MXD\BeiDou-Client-xy\MapleStory.exe` SHA `B9667E7C…`（21:23 由另一会话部署，构建时间晚于本修复 20:35 → **已含本修复的 UIOptionMenu 逻辑**）；客户端 PID 52864 运行中，启动时加载含修复的 live。
- **部署已完成（21:40）**：客户端退出、无并行构建后，先备份旧 live（`MapleStory.pre-sysopt-text-20261214.bak.exe`，SHA `B9667E7C…`），再把 `60DA113F…` 产物原子替换进 live。替换后实时核对 SHA = `60DA113F0FA151B6F037AB18BF7C6348B9E66ADA563D73CB7A391186A2314933`（一致），等待 8 秒复核仍一致（无登录器回滚）。
- 回滚：关客户端后把 `MapleStory.pre-sysopt-text-20261214.bak.exe` 覆盖回 `MapleStory.exe` 即可。
- 真机效果以用户新截图为准（本会话不做真机声明）。点测清单：①四个下拉收起态文字居中于白盒；②点开后每行文字居中于行带、高亮行文字对齐；③语言行左移、CN 盒体不再压「确定」。

## v2 微调（2026-12-14 22:50）：语言行下移 8px

- 用户真机截图 `XiaoYe_2026-12-14_22-47-31.png`（301×405）确认：v1 四个下拉文字居中全部生效；唯一遗留 = 语言行偏高，要求下移 8px。
- 修改：`UIOptionMenu.h:336` `LANG_Y 366→374`（单一常量驱动语言标签/盒体/命中区/展开列表全部联动）。盒体底 374+17=391 < 命中区 398；水平 x=76..154 不压 OK_X=189。
- 构建：Release|x64，SHA256 `864598429159DEE9BCEDB090B71B267ACA1FF3A6C031DE4EE575CE53A1DCB977`（无 error，仅 LNK4098/4099 警告）。
- 部署：旧 live 备份 `MapleStory.pre-langy374-20261214.bak.exe`（SHA `024CE4DD…`），经用户授权结束客户端 PID 50600 后原子替换；替换后及 8 秒复核 SHA 均为 `86459842…`，一致、无回滚。
- 真机复验仍待用户新截图确认语言行位置。

## v3（2026-12-15）：下拉展开点击穿透修复

- 用户反馈：下拉框展开后点击会落到「下拉框后面的控件」，导致选项选不了。
- 根因（`UIOptionMenu.cpp`）：
  1. `UIDragElement::send_cursor` 内部调用 `UIElement::send_cursor`，后者按 `std::map` 的 button id 顺序遍历并用 `click_consumed` 只消费一个按钮；底层控件 id 更小：`SKILL_EFFECTS=2` 勾@(64,251) 压在怪情列表矩形内、`MOB_INFO=5` 盒@(68,278) 压在分辨率列表内 → 它们先吃点击，列表项（id≥11）永远轮不到。
  2. 滑条 `SettingsSlider::apply_cursor` 在按钮派发之后无条件执行，会再抢一次同一次点击。
  3. 四个列表矩形与底层控件重叠（脚本实测）：PATH 压鼠标速度滑条、MOB 压技能效果勾选+MP 滑条、RES 压 MP 滑条+怪情盒体、LANG 压分辨率盒体。
- 修法：`UISysOpt::send_cursor` 列表展开期间进入「模态」——在调用基类派发**之前**按当前展开列表矩形判定；命中列表内临时停用所有非本列表按钮、只让本列表条目参与派发；命中列表外则屏蔽被遮住的底层控件，保留 4 个下拉盒体可点（支持点另一个下拉直接切换/点本盒体收起），点击空白则收起列表；滑条在列表展开期间一概屏蔽。列表矩形与 `draw_*_list` 的 lt 几何同源。
- 构建：Release|x64，SHA256 `0AC8CBAB9279A4EC9E7D4ABFF3719A0C48144D5E735366B59136359AB221B264`（无 error，仅 LNK4098/4099 警告）。
- 部署：旧 live 备份 `MapleStory.pre-hittest-20261215.bak.exe`（SHA `A7983E08…`），经用户授权结束客户端 PID 58736 后原子替换；替换后及 8 秒复核 SHA 均为 `0AC8CBAB…`，一致、无回滚。
- 真机复验待用户确认：四个下拉逐一点开后点选项，应能选中且不再触发背后的勾选/滑条；点列表外应收起。

# 10 图反馈 UI 一次性整改交付（2026-11-26）

> 用户 10 张真机截图反馈的 UI 缺陷，一次性全链路整改 + 跨端业务闭环。
> 用户拍板：D1 同意全量 Rebuild+真机点测；D2 提示适配当前端；D3 允许改服务端；D4 不保留聊天表情侧栏入口。

## 0. 证据分级声明

- **源码/config 证据**：本文所有行号结论均来自 `ops_inspect_local_file`/`ops_grep` 逐行核对 + orange-wz MCP 实测。
- **编译证据**：客户端全量 Rebuild `EXITCODE=0`；服务端 `mvn compile` BUILD SUCCESS。
- **真机未验**：未完成真机逐项点测。live exe 已部署且 SHA 8 秒稳定，但"点击观感/居中像素/提示样式"须用户实机确认。
- 截图默认当前端（按用户画像硬规则），图11 提示样式存疑项按 D2「适配当前端」处理，未照搬参考端两行黑底白字。

## 1. orange-wz 实测资源（关键翻案）

| 资源 | 真实尺寸 | 结论 |
|---|---|---|
| `UIWindow.img/ColoringPrism/backgrnd` | **300×398** | 与源码 `WIN_W=300/WIN_H=398` 一致；子代理基于 preview 缩放图的"325×409 尺寸脱节"**不成立**，未改尺寸常量 |
| `CashShop.img/CSTab/Tab/1..9` | **508×78** | 与源码 `SUB_STRIP_W=508` 一致；"tab 尺寸脱节"**不成立**，未改 |
| `UIWindowCN.img/CN_50100/backgrnd` | **803×713** | 「192 魔女森林抽奖窗」底图；三窗错用它当背景 → 串窗烧字根因 |
| `UIWindow.img` search Beauty/Anvil/Fusion/DamageSkin | **0 命中** | 三窗无专属底图资源 → 改自绘深色底 |

导出 PNG 存 `evidence/wz-bg/`。

## 2. 逐项整改清单（行号级）

### A. 串窗三窗（图1/图2/图7）
- **根因**：`UIBeautySalon.cpp:27`、`UIAnvilDialog.cpp:26`、`UIDamageSkinPicker.cpp:31` 共用 `CN_50100` 魔女森林底图（803×713 拉伸进小窗）。
- **修复**（impl-client-a）：三窗移除 WZ 底图加载与拉伸绘制，改 `ColorBox(window_bg=MINESHAFT 0.95 + title_bar=DARKGREY)` 自绘底；构造末尾加 `center_if_position_unset(dimension)` 实现首次打开居中。
- **图2/图7 "串成聊天链接条/签到月历"**：dispatch 注册与 live side_menu.json arg 经核对全部正确，判定为 live exe 增量构建 Type 枚举偏移（UIElement.h 多处警告"新增 Type 必须整工程 Rebuild"）。**D1 已通过独立 obj 目录全量 Rebuild 消解**。

### B. 七彩棱镜（图3）
- **修复**：蓝带像素实测 y=372~398，旧 `BTN_T=360` 使按钮跨在滑条下缘/蓝带上缘；`UIColorPrism.h:113` `BTN_T` 360→**374**（按钮 374~394 完整落蓝带）。`cpp:126` 注释同步。

### C. CRS SHOP 商店（图4）
- **根因**：`UICashShop.cpp:319-322` 图标 anchor 手动加 `origin*fit_scale`，而 `Texture::draw` 内部 `get_rectangle(origin,dim)` 已按 origin 定位 → 二次补偿，图标偏出白框。
- **修复**：改为 `icon.draw(DrawArgument(slot_pos + inset, fit_scale, fit_scale))`，去掉手动 origin 补偿。

### D. 聊天表情（图5）
- **根因**：`draw()` 只画不可见 AreaButton，表情图标从未绘制（全透明）；`SavedPosClamped`+固定坐标与聊天输入框无关。
- **修复**（impl-client-b）：补 draw（深色底+标题+tab+图标网格+页码）；`LayoutPolicy::Center` 居中打开（贴输入框属后续增强，已注明）。

### E. 神秘徽章（图6）
- **根因**：装备栏附属侧栏（跟随 `UIEquipInventory`）被注册进左侧"活动"菜单。
- **修复**（impl-client-a）：删 `side_menu.json` leaf_mystic、`SideMenuConfig.cpp` builtin_seed 行、`FeatureRegistry.cpp` 注册块；入口收敛到装备窗底部按钮。

### F. 签到（图8）
- icon 整格居中（旧内容区居中偏下 10px）+ 未解锁格 0.35 钝化（`UIDailyCheckin.cpp:151-163`）。
- **协议补数量**（D3）：服务端 0x3718 包尾追加 28×int count；客户端 `apply_snapshot` 加 counts 参数、每格右下画数量（`count<=1` 不画）。
- **"2 个已领取"**：服务端 `DailyCheckinStore.claimableNow()` 是 28 天滚动周期语义（24h 内已领就是已领，>48h/满28天才重置），连续签到显示已领**正确**，不改。

### G. 每日礼物（图9/图10/图11）
- hover/pressed 框原生模式门控修复：把点击描边移进 `has_native_bg` 分支，按 icon 尺寸+4px padding 画黄(pressed)/白(hover) 半透明描边，真正"圈住物品"（`UIDailyGift.cpp:478-496`）。
- premium 金角标 `{9,12,17,24,26}` 编号经核对正确（画在 `day_index+1` 该格），未改；截图 8/12/17/24/26 差异待真机核对。
- 右上角数字 = 服务端 `reward_counts` 道具数量，正常功能，非 bug。
- **日期**（D3）：服务端 0x3722 包尾追加 4×byte 起止日期；客户端 `apply_snapshot` 回填，灰盒 `draw_date_range` 用真值；原生窗靠贴图烧录。
- **图11 提示**（D2 适配当前端）：当前端是窗内黄字 `result_text`（"领取失败：杀怪不足"），非弹窗；未照搬参考端两行黑底白字。

### H. 全局居中
- 补 `center_if_position_unset`：BeautySalon / AnvilDialog / DamageSkinPicker（ChatEmoticon 改 Center）。
- 弹窗 `UINotice.cpp:108-109` 本就统一 `center_on_screen()`，源码已居中。

## 3. 协议字段变更（D3，客户端 handler 已对接）

| 包 | 追加字段（包尾） | 客户端读取 |
|---|---|---|
| 0x3718 签到快照 | 28×int rewardCounts（d=1..28，取 grants[0].qty()） | `WaveAShellHandlers.cpp` 读完 tooltips 后连读 28 int；旧包 available()=0 兼容 |
| 0x3722 礼物快照 | byte startMonth, startDay, endMonth, endDay | handler 读完 counts[28] 后读 4 byte；旧包兼容 |

服务端文档：`BeiDou-Server_s9/docs/features/daily-rewards-d3-protocol/README.md`。

## 4. 构建与部署证据

- 客户端：**全量 Rebuild**（`/t:Rebuild` + 独立 obj `build-ui10fig-full-20261126-obj`）`EXITCODE=0`，产物 `build-ui10fig-full-20261126/MapleStory.exe`。
  - 首次编译因两处 `Text::change_text` const 调用报错（子代理在 const draw() 内改文本），改用 `mutable Text` 后重建通过。
- 服务端：`mvn -pl gms-server compile` BUILD SUCCESS（2026-11-26T22:39:20+08:00）。
- live 部署：`E:\MXD\BeiDou-Client-xy\MapleStory.exe`
  - 部署前备份 `MapleStory.exe.bak-before-ui10fig-20261126`（SHA be357636…7e0）
  - 新 SHA **`ab878670651a831e87a30563a21c686ff5998a53aa87ba5b412ac1720d218881`**，部署后 8 秒稳定，MATCH。
  - 6 个受保护 MapleStory.exe 进程无法结束（Access denied），但 ExecutablePath 为空、未锁 exe，覆盖成功。

## 5. 真机点测交接（未做，须用户实机确认）

1. 四窗打开是否居中、是否不再串魔女森林底图。
2. 伤害皮肤→双栏 MY/SHOP；融合外观→独立灰盒窗（不再聊天链接条）。
3. 七彩棱镜三按钮是否落在底部蓝区。
4. 商店商品图标是否进白框、分类标签是否落色带。
5. 聊天表情窗是否可见（背景+图标网格+页码）；侧栏"活动"是否无表情入口。
6. 神秘徽章左侧入口是否消失；装备窗底部按钮能否开合。
7. 签到图标是否整格居中、右下角数量是否显示；"2 个已领取"按滚动周期语义解释。
8. 每日礼物点击格子是否出现圈住物品的描边；日期/数量显示是否正确。
9. 领取失败提示为窗内黄字（当前端口径），非参考端两行黑底白字。
10. 服务端需**重启**后新协议字段（count/日期）才生效；真机验证前请确认服务端已重启。

## 6. 产物

- 本文 + `evidence/wz-bg/`（orange-wz 导出的 4 张实测 PNG）。
- 探测脚本：`tools/_probe_ui_dims_20261126.py`、`_export_ui_bg_20261126.py`、`_probe_cstab2_20261126.py`、`_export_cstab_20261126.py` 等。
- 构建脚本/日志：`build_ui10fig_full_20261126.bat` / `.log`。

# 创角页"看不到配置/还是旧页"根因与修复（2026-11-26）

> 证据口径：orange-wz 只读解析 + live 文件落盘 + 客户端启动存活检查；**未做真机 GUI 点测**（本会话无桌面控制工具）。

## 1. 用户现象
1. "没看到配置" —— 游戏界面里找不到新旧创角页开关。
2. "进去还是旧创建角色页" —— 配置写着但页面没变。

## 2. 根因（逐条）
1. **配置只在文件、没进游戏 UI**：W0 只在 `Configuration` 注册 `ui.create_char` + 配置文件注释（`Settings:175-176`），**没有在游戏内系统设置界面（UISysOpt）做可见控件**。UISysOpt 底栏 y=366 已有 语言(LANG_X=88) + 主题(THEME_X=50) + 分辨率三个下拉（`UIOptionMenu.h:328-358`），再加一个会重叠，故本轮未加控件。
2. **modern 资源原本不存在**：orange-wz 实测部署前 live `Login.img` 无 `RaceSelect_new` / `CustomizeChar` 节点（报"节点路径不存在"）。`auto`（`Util/LoginUiAssets.cpp:78-84`）探测到无现代资源 → 回 classic → 旧页。这是 auto 的正确行为，不是 bug，但等于"假开关"。
3. **`Settings` 里 `create_char: auto`**（Settings:176）保持旧行为。

## 3. 修复（本轮已做）
1. **真正导入 192 现代页资源**并合入 live `Login.img`（原子替换，备份 `Login.img.bak-before-modern-20261126_223134`）：
   - 从 192 `UI_001.wz` 导出 `RaceSelect_new`（31 子节点，71MB）与 `CustomizeChar`（32 子节点，5MB），均 `batch_convert_key(192零IV→GMS, verify:true)` 通过。
   - 节点手术（照当前代码实测）：
     - `CustomizeChar/0004`（双刀）由 `000_1` 复制新建（192 无 0004，而本端 `UICommonCreation.h:143` 用 `0004`）。
     - 5 职业 `/info` 补 `nameEditFontColor/vCanvasCount/genderMarginX/genderMarginY`（192 原缺）。
     - `order/35` 前 6 项改为 `[1,2,3,4,8,0]`（本端支持的五职业；原 192 首 6 `[1,8,13,27,25,24]` 不匹配），≥9 项（保证 DUALBLADE=8 索引有效，见 `UIRaceSelect.cpp:393-402`）。
     - 落盘重读验证：`order/35 = [1,2,3,4,8,0,6,14]`、button 34 项、CustomizeChar 含 000/0004、Back0 32 项。
   - live `Login.img` 现同时含 `RaceSelect`(8) + `RaceSelect_new`(31) + `CustomizeChar`(33)，SHA `9807ef50…`，UI.nx 缓存已清。
2. **部署级配置覆盖**：`xy-config.yaml:74` 追加 `ui: create_char: modern`（`parse_config_file` 层级键 `ui.create_char`，优先级 > Settings，`Configuration.cpp:398-403`），使下次启动进 modern。
3. **启动验证**：启动客户端 PID 308248 存活 >35s、常驻 ~470MB、无崩溃/无 .dmp → 83MB 新 Login.img 解析正常。

## 4. 诚实边界 / 待用户
- **本会话无法做真机 GUI 点测**：无桌面控制工具（computer use OFF），不能替用户点进创角页看画面。`_create_char.log` 中 `mode=classic` 是用户历史会话记录，非本轮。
- **游戏内没有可见开关**：如需在游戏界面直接切换，须在 UISysOpt 底栏加第四个下拉（会与现有三项重叠，需重新排版/改底板）——本轮未做，改用配置文件方式。请用户确认是否要我重排设置界面加可见控件。
- **切回 classic**：把 `xy-config.yaml:74` 的 `modern` 改回 `classic`（或删掉该 `ui:` 段），重启即可。
- 真机需确认：进游戏→创角页应为书架（modern）；若无崩溃且显示新版页即闭环；若空白/异常，回滚 `Login.img.bak-before-modern-*`。

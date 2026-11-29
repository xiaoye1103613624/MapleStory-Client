# 天气过曝 / 路灯悬空修复（2026-11-24）

> 用户反馈四症状：①路灯悬空 ②该时间点背景过亮/整片泛白 ③时段亮度 ④云全白、月亮过曝。
> 结论：①②④为本端真缺陷，已修；③经三仓库核对为**设计内行为**，非缺陷，不改。

## 1. 逐条根因与修复（行号级）

### ① 路灯悬空 —— 原生 foothold 落地未移植
- 根因：`kManualLamps` 40 条手工坐标（`WeatherLamps.cpp:58-89`）照抄 bundle，绘制 `sy = y + viewy`（`:273`）无落地吸附。文档 `IMPLEMENTATION-STATUS.md:73` 明写"灯的 foothold 自动落地未移植"；`weather-logic-sweep:33` 记原生经 `MakeObj_hook` 按 foothold z 插入。
- 修复：`Lamps::draw` 增 `const FootholdTree*` 参数（`WeatherLamps.h:31`），绘制期把 y 吸附到 x 正下方平台表面 `get_y_below`（`:270-296`）；无 foothold（返回 borders）保留手工值防硬拽到地图底；`Stage.cpp` 调用处传 `&physics.get_fht()`。

### ② 过亮/整片泛白 —— 注入天空层漏压暗
- 根因：`draw_sky` 整体在 `push_tint` 外（`Stage.cpp:256` 旧注释"不压"），照搬历史决策（决策堂-4#4）却没移植原生对该层的 `SceneryColor` 染色 → 夜里注入层保持白天亮度。
- 修复：`Stage::draw` 把 `draw_sky` 纳入 `push/pop_tint(fg_tint)`（`:257-262`）。白天 `fg_tint`=白零影响；夜色压暗注入渐变/云/星/月盘。

### ③ 时段亮度 —— 设计内，非缺陷（纠正一次误判）
- 曾误判"服务端 s9 时段 5-7/17-19 与客户端 4-6/15-17 错位"。三仓库核对后**证伪**：
  - 在用 `BeiDou-Server_s9/.../WeatherService.java:333-336` = 4-6/15-17，`:306-320` 同为 smoothstep，与客户端 `WeatherFx.cpp:47-50/74-87` 逐字一致，`.class` 2026-11-24 22:55 已编译。
  - 5-7/17-19 属 `BeiDou-Server` / `BeiDou-Server_S10`（:171-174），**非当前服务端**。
- 15:57/16:10 的亮 = 黄昏 golden hour 设计（DUSK 暖色 `0xFF,0xA2,0x48` × `GOLDEN_STRENGTH=0.85`，`WeatherFx.cpp:54-55/158-173`）+ 阴天 profile 低 boost（`WeatherConfig.cpp:17`）。属预期渐暗过程，不改。

### ④ 云白 / 月亮过曝 —— 光晕加色叠加
- 根因：月光晕走独立加色批次（`GraphicsGL.cpp:2181` `glBlendFunc(SRC_ALPHA, GL_ONE)`，不受 tint），半径 `300*night` + `intensity 0.42*night`（`WeatherFx.cpp` 旧值）与月盘同中心叠加 → 月心过曝、天空抬亮。
- 修复：光晕半径 300→180、强度 0.42→0.16、冷白转淡蓝（`WeatherFx.cpp` `draw_moon_glow`）；月盘随 ② 的 tint 压暗，二者不再双份加亮。云随 ② 的 tint 压暗，不再全白。

## 2. 改动文件
- `Weather/WeatherLamps.h/.cpp`：foothold 吸附 + 新参数
- `Gameplay/Stage.cpp`：注入天空层 tint；路灯传 fht
- `Weather/WeatherFx.cpp`：月光晕收敛

## 3. 验证
- `tools/build_smoke.bat` → `EXITCODE=0`（清掉占用 live exe 的 MapleStory 进程后重链通过；仅 warning LNK4098/PDB）
- **真机观感未由 AI 验收**，需用户实机确认：路灯贴地、夜图天空不再泛白、云/月不过曝。截图按当前端现象采纳，未做像素级复现（modlens attachment-id 本会话不可读）。

## 4. 边界 / 未做
- 路灯吸附阈值 400px：防探针落到无关下层平台；极端地形仍保留手工坐标。
- 服务端未改（③ 非缺陷）；未同步其它仓库时段表。

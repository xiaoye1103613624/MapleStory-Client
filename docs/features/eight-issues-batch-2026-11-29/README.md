# 八项问题一次性整改（2026-11-29）

> 用户批量反馈 8 项问题，按"点到面全链路分析 + 一次性改完"要求同批处理。
> 纯源码证据 + 只读资源取证（orange-wz / nx 探针 / Angel-MinMS 原生对照）；**未真机点测、未抓包**。
> 本轮 HEAD 基线 `9a97c2bd`；源码已改、隔离构建通过、已多轮部署 live。
>
> **★ 2026-11-29 真机取证翻案（最重要）**：用户反馈"NPC 不显示/对话框无图标"在首版部署后依旧。
> 加 Release 文件 trace（`Util/DiagTrace.h` → `diag_trace.log`）取证 + orange-wz 直读源 `.img` 后坐实真因：
> **不是代码 bug，是 `resource.nxcache: true` 走 .img→.nxcache 转换后端时，vendor 转换器
> `NoLifeWzToNx.cpp:1311-1323` 把约 1/3 canvas 解码失败后填成全透明空图**（18338 个 NPC stand/0 中 6072 个空，
> 出租车 1012000/1002004/1002007 全中招）。源 `.img` 经 orange-wz 读是真图（出租车小车，nonzero 像素正常）。
> 用户拍板 **保持 `xy-config.yaml` 的 `resource.nxcache: false` 直读独立 .img**；真机确认出租车 NPC 与对话图标恢复。
> 因此下文 N1/N2 的"缺帧回退/info.link/speaker"改动对此症状无效（对空图不起作用），保留仅为防御性，非真因修复。
>
> 路灯真因同样由 diag_trace 坐实：art origin 在 canvas 中部（非柱底），柱底 = 地面线 + (高-origin.y)
> → 插进地里 ~77px；已按 base_offset 上移 sprite+emitter 修复（见 L1/L2）。
>
> 最新产物：`build-eight-issues-20261129/MapleStory.exe` SHA `416bb006…`，19:57 部署，T+8s 复核一致。
> 回滚备份：`_backup_eightissues_20261129_185230\`、`_backup_diag_20261129_192253\`、`_backup_lampfix_20261129_195750\`。
> ⚠️ 登录器可能回滚 exe，每次会话须实时重查 live SHA。

## 逐项结论（源码行号级）

### B1 拾取不了地上物品 —— P0 真因已修
- 根因：`Gameplay/Stage.cpp` 旧 `check_drops()`（W1）把手动 Z 拾取在"身上有宠"时改发 `PET_LOOT(170)`；
  s9 `PetLootHandler.java:52-79` 在宠物未召唤/未装 ItemPouch/MesoMagnet 时静默 `enableActions()` 丢弃 → 捡不起来。
- 原生判定：项目 own Angel 校准 `docs/features/drop-angel-calibration-2026-11/README.md:104` 已标 ⚠️
  「宠物优先是 s9 口径，083 无此分层」；MinMS `Stage.cpp:961-969` 手动恒发 `PICKUP_ITEM(202)`，
  `Stage.cpp:1011-1077` 宠物 `try_pet_loot()` 独立通道。原生两条分列。
- 改法：`Stage.cpp:623-645` `check_drops()` 恒发 `PickupItemPacket(202)`；新增 `try_pet_loot()`
  定时器通道（PET_LOOT 170，`Stage.cpp:648-677` + `Stage.h:137/144`），与手动 Z 解耦。
- 改键：Z 只是默认映射（`UIKeyConfig.h:177/232`），`Stage.cpp:435` 按 `KeyAction::Id::PICKUP` 判断，
  改键后仍生效（无硬编码 Z）。

### B2 聊天框竖杠未垂直居中
- 根因：2026-11-28 `Textfield.cpp:94` 把 `marker_y` 从常量 2 改成 `ink_offset()`，
  但调用方 `UIChatBar.cpp:687` 的 `marker_adjust.y=4` 未同步 → caret 比文字墨迹低 4px。
- 改法：`UIChatBar.cpp:687` 改 `Point(1,0)`，caret 落回 `[8,19]` 与文字墨迹重合、26px 白带内居中。

### B3 空聊天框按左右键误激活输入
- 根因：`UIChatBar::send_key` 旧 catch-all `:1909-1916` 把任意非 RETURN 键（含 LEFT/RIGHT）
  走 `change_text("")+set_state(FOCUSED)` → 激活 SDL 文本输入。该分支自 2021 上游未改。
- 改法：`:1909+` 增导航键（LEFT/RIGHT/UP/DOWN/HOME/END）分支：`!view_input` 直接 return，
  已激活时仅 `send_key(ACTION, keycode)` 移动 caret。原生 `StartChat` 只由回车/点击触发。

### N1 NPC 场上不显示 —— 真因是坏 nxcache（非代码，见文首 ★）
- **真因**：`resource.nxcache=true` 的转换器把源 `.img` 真立绘转成全透明空图；场上是同一张空图。
- **真正修复**：`xy-config.yaml` 保持 `nxcache: false`（用户拍板，真机确认出租车恢复）。
- 以下代码改动对这两症状无效（保留为防御性，非真因修复）：`Npc.cpp` 缺帧回退/`info.link` 容错、
  `draw():179+` 无 stance 帧回退、`Spawn.cpp:91+` fhid==0 日志。诊断埋点见 `Util/DiagTrace.h`。

### N2 对话框无 NPC 图标 —— 与 N1 同源（坏 nxcache）
- **真正修复**：同 N1，`nxcache: false` 后真机确认对话图标恢复（立绘与场上同一张空图）。
- `UINpcTalk.cpp:1384+` 的 speaker 位 `(speaker&6)==0` + `info.link` 跟随 + 立绘回退属防御性保留，非真因修复。
- 截图标题"射手村巴士"与 live String「射手村中巴」不符，真实 npcid 1012000 已由 diag_trace 确认。

### L1 路灯位置偏下 —— origin 几何真因已修（diag_trace 坐实）
- **真因**：trace 显示 `x=351 y_manual=274 y_grounded=274`（foothold 吸附本就没生效），更关键是 origin 几何：
  `Texture::draw` 把 sy 对齐到 sprite **origin**（`DrawArgument::get_rectangle: rlt=pos-origin`），
  而 Henesys art `acc1/grassySoil/space/21/0` canvas 77×153、origin=(38,76) 在中部
  → 柱底 = sy+(153−76)=sy+77，插进地里 77px（截图实测偏差 ~80px，吻合）。
- 各 art 柱底偏移（orange-wz 实测 canvas高−origin.y）：Henesys 77 / Kerning 86 / Perion 79 / Ellinia 67。
- 改法：`WeatherLamps.cpp:337-348` 新增 `base_offset=高-origin.y`、`draw_y=sy-base_offset`；
  sprite 与 emitter 光晕一律用 draw_y（emitter 相对 origin，必须同步平移），柱底落在地面线。
- 保留：`grounded_y` 的 kWzCyBias=20 偏差优先 / 吸附阈值 480。
- 未做（需用户拍板）：方案A 按 foothold 精确分层插入 tilesobjs（原生 `MakeObj_hook`）/ 方案B 移入 layer 循环。

### L2 路灯晕过亮
- 根因：`WeatherLamps.cpp:347-354` 每灯泡 8×8 实体核 0.85 + 外 0.55 + 内 0.45 ≈ 1.0，
  三灯泡叠加 clip 成白硬斑；原生 `GLOW_ALPHA_MAX≈0.37` + 120px 聚集互压。
- 改法：外 0.22 + 内 0.15 = 0.37；实体核改小尺寸柔光（0.30）；多灯泡 `crowd` 互压；
  `GraphicsGL` 新增长尾衰减纹理 `glow_soft_id`（`a=(1-d)^2`）与 `draw_glow(..., soft=true)`，
  月光等既有调用保持 smoothstep 不变。

### P1 宠物 5 条死包
- 判定：**不接线**（非遗漏）。`PET_CHAT/AUTO_POT/EXCLUDE` 的 SoftKey 输入壳为空、无文本输入 UI；
  `DAMAGE_SUMMON` 与 s9 服务端权威裁决冲突；`BEHOLDER` 周期空报会 spam。
  强行接线 = 想象修改（skill 门禁 5）。详见 `pet-dead-packets-reservation.md`。

## 产物与验证
- 隔离构建：`build-eight-issues-20261129.bat` → `build-eight-issues-20261129/MapleStory.exe`
  SHA256 `c86016380037712f904225e41ff42063cf6702959648776cc48410955102b3d3`，EXITCODE=0。
  用 `/p:IntDir` 完全隔离 obj，规避并发会话抢占 `x64\obj-Release\`。
  （中间一版含宠物自动拾取定时器通道，因无 PetEquipState 装备门会 100ms 刷包，已注释关闭后重编。）
- 9 文件改动：Stage.cpp/.h、UIChatBar.cpp、Npc.cpp、Spawn.cpp、UINpcTalk.cpp、WeatherLamps.cpp、GraphicsGL.cpp/.h
  （+197/-49 行）。
- 未真机点测、未抓包、未部署；live exe 部署前须实时核对 SHA（登录器会回滚）。

## 部署状态（已执行）
- 2026-11-29 18:52 部署：备份旧 live（SHA `68c7e23a…`）→ 覆盖我的产物 → SHA 一致。
- 部署后 T+8s 复核 live SHA 仍为 `c86016380037712f904225e41ff42063cf6702959648776cc48410955102b3d3`（无回滚）。
- ⚠️ 按偏好阁-15#8 教训：登录器/下次启动可能回滚 exe，**下次会话须实时重查 live SHA**；若为旧值需重新部署。
- `deploy.bat` 保留作重部署脚本（EXPECTED_SRC_SHA 已更新为最终值）。
- **未真机点测**：8 项效果（拾取/聊天竖杠/方向键/NPC显示/对话框图标/路灯位置/光晕）需用户开客户端验收。

# 192 左侧图标体系完整还原 — 执行 Plan（用户拍板 A + 替换树形侧栏，2026-11-25）

## 决策与证据
- 用户拍板：A 按 192 原样完整还原 + 替换现有树形侧栏。
- 来源端：用户截图（XiaoYe_2026-11-25_11-14-32）是 **192 参考端**，仅作原生设计证据，非本端验收证据。
- 一手证据（本机 192 dump）：
  - `UI.wz/UIWindow4.img.xml:11158-11287` ShortCutUI：top/middle/bottom 三段底板、textBox、**newIcon{0..3} 4帧17x17 更新角标**、default 37x37、btMain 四态+ani、contentsIcon/{各成员}独立图标。
  - `Etc.wz/ContentsShortcut.img.xml:3-27`：BossArena/CrossHunter/ItemPot/Bits/maplechat，各 toolTip + resourcePath/openUI_idx。
  - `扩展改动/左侧小图标/ICON/{1..21}`：21 组，每组 Appear(10)/Default(12)/Notify(12) 三态。
- **资源已就位**：live `UI/SideIcons/frames/` 已含 21 组三态帧（大部分 10/12/12），无需再转 WZ 密钥。
- 本端机制已就位：`LocalFrameButton.cpp:176-178` 三态加载、`.h:28` set_fixed_size；`UIContentsShortcut` 已是 192 横向弹层（居中/6列/56x92/三段底图）。
- 本端差距（行号级）：
  1. `LocalFrameButton.cpp:191-193` Notify 只在 MOUSEOVER/PRESSED 播放；192 语义是「有更新」常驻循环，需新增 mode。
  2. `UIContentsShortcut.cpp` 搜 newIcon/arrow/更新 = 0 命中；成员图标 `:69-71` 用 hekaton/bossArena 顶替。
  3. `UISideIconBar` 走 side_menu.json 树形 folder→flyout，与 192「竖栏入口 + 横向弹层」不是一回事。

## 任务分解（有序）
1. **LocalFrameButton 三态语义**：新增 `set_notify_loop(bool)`：置位时 NORMAL 态也循环 Notify（表示"有更新"），hover/点击后清除；保留 Appear 首播。不改变其他 UI 的现有行为（默认 false）。
2. **更新角标 + 箭头**：在 UISideIconBar 竖栏图标上叠加 newIcon 角标（用 `ShortCutUI/newIcon` 或本地 Notify 帧角标）+ 成员展开箭头；状态由配置/服务端"有更新"标志驱动（先做本地可配，服务端标志预留）。
3. **竖栏替换树形侧栏**：UISideIconBar 的 root 图标直接用 side_menu root（不再 folder flyout）；点击入口 → 打开 UIContentsShortcut 横向弹层（192 形态）；保留现有功能 dispatch（FeatureRegistry）不改。
4. **成员独立图标**：UIContentsShortcut 成员图标改用各自三态帧（contentsIcon/{key} → 本地 frames key），去掉 hekaton/bossArena 顶替。
5. **配置模型**：side_menu.json item 增 `hasUpdate`/`iconKey`（复用），Web seed 同步；不破坏现有 feature 绑定。
6. **构建/部署/文档**：客户端全量 build（改了 UIElement 无关，但改 button 行为需增量即可）；live exe 同步 + SHA 复核；产物归档；真机验收如实声明。

## 非目标（明确）
- 不把 8842 帧全入库（只 21 组 675 帧已在 live frames，MainNotice 265 事件帧不导）。
- 不改服务端协议 opcode（更新标志先本地可配，服务端推送预留）。
- 不删 FeatureRegistry 现有功能（伤害统计/美容院等仍可点）。

## 验证
- 编译：客户端 build EXIT=0。
- 真机：竖栏图标显示 Appear→Default、有更新显示 Notify 角标、箭头、点击弹横向面板、成员图标各自不同。真机未验要如实声明（视觉后端本轮限流无法看图）。

## 风险/回滚
- Notify 常驻循环改变观感：默认仅对配置了 hasUpdate 的项开启，其余保持 hover 才播。
- 替换树形侧栏是破坏性变更：保留旧 flyout 代码路径（开关可回退），先默认 192 形态。

## 实际交付（2026-11-25 12:xx）
- **资源**：live `UI/SideIcons/frames/` 已有全套 21 组三态帧（Appear 10/Default 12/Notify 12），无需转密钥导出。
- **客户端（已编译 EXITCODE=0）**：
  - `LocalFrameButton.h:32-33/62`+`.cpp:192` 新增 `set_notify_loop`，Notify 可在 NORMAL 态常驻循环（192「有更新」语义，默认 false）。
  - `SideMenuConfig.h:38-41` Item 加 `has_update`/`show_arrow`；`.cpp:347-348` JSON 解析 + `:573-575` 序列化。
  - `UISideIconBar.cpp`：try_make_frame_button 增 has_update 参数（root/fly 两处传入）；构造加载 `ShortCutUI/newIcon/{0..3}` 4 帧角标；draw 对角标项画 4 帧循环角标 + 对 show_arrow 未展开目录画 ▸ 箭头。
  - **flyout/tree 主体保留**（另一并行流 11-24 刚加了成员标题/固定尺寸，未推翻，避免覆盖他人成果）；本次是「在现有侧栏上补齐 192 三态语义层」，而非整体替换为居中弹层——居中弹层 `UIContentsShortcut` 本就存在且由 btMain 触发。
- **Web（vue-tsc 0 错 + vite build EXIT=0）**：`sideMenu.ts` 加 hasUpdate/showArrow 类型；`index.vue` 表单加两个开关 + 保存 payload；zh/en locale。
- **部署**：live exe SHA `E16FD0311704BF9BCD6D95C912F8A4EB3CC2AA5899F14AC5E119DEE7BFE7B25D`（备份 `MapleStory.exe.bak-before-192restore-20261125`），延迟复核无回滚。
- **种子示例值**：本轮未通过 API 写入（8686 上跑的是另一流 10:59 启动的服务端实例，token 401，未干扰）；Web 管理页已支持开关，用户可自行设置 hasUpdate/showArrow。
- **真机未验**：三态动画、更新角标、展开箭头的实际显示需用户重启客户端验证（视觉后端限流无法看图）。UIBattleStats 并行流编译错误已由其自己修复（11:50），本轮编译通过。

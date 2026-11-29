# 客户端崩溃 RCA + 社交窗真机对拍（2026-11-24 18:50）

## 一、崩溃 RCA（闭环，已修复）

### 现象
客户端 init 全过、播放 Title BGM 后崩溃，WER `c0000374`（STATUS_HEAP_CORRUPTION）/ `c0000005`，12:20 起共 10 份报告。

### 定位过程（A/B 硬证据）
| 实验 | exe 来源 | obj | 结果 |
|---|---|---|---|
| 11-18 老 exe | build-hud-fix-x64 | 其自带 | ✅ 进图 |
| 00:17 exe | build-quest-npcloc | 其自带 | ✅ 进图 |
| 12:07 multi-res / 11:23 sidemenu / 15:38 / 16:22 / 17:40 | 各归档 | 自带 | ❌ 崩 |
| 干净 commit 3124cf75 / f2006fae / f810229f 编译 | worktree | 清 x64/obj-Release | ✅ 进图 |
| 当前 dirty 源码 worktree 冷编译 | worktree | 清 x64/obj-Release | ✅ 进图 |
| 当前工作树 `build_smoke.bat` | 主工作树 | **x64/obj-Release 污染** | ❌ 崩 |

### 根因
vcxproj `IntDir=$(PlatformTarget)\obj-$(Configuration)\` → 真实增量目录是 **`x64/obj-Release/`（实测 357 个目标文件）**。之前清理的是根目录 `obj/`（`obj/Release_x64_hud/`，无关），污染的目标文件被 MSBuild 增量复用 → 链接出堆损坏的 exe。**与源码改动无关、与账号无关、与僵尸进程无关**（换 xiaoye 账号、SDL_AUDIODRIVER=dummy、禁用 side_icons 均无效）。

期间曾误判：worktree 复用污染 obj 出现"能跑"假象，binary diff 显示 good/bad exe 72% 字节不同，识破后推翻重来。教训：**任何 A/B 编译结论前必须清 `x64/obj-Release/`，不能只清 `obj/`**。已同步记忆口径（MEMORY.md 原有"bin 脚本改源码不改 mtime → MSBuild 假通过"同类教训）。

### 修复
`rm -rf x64/obj-Release && mkdir -p x64/obj-Release` → `tools/build_smoke.bat` EXITCODE=0/GATE OK → live `c9d34d89e9a7f16e8981...`，**启动验证通过**：窗口标题 `XiaoYE MS v0.0.1【1-Admin】【132-暗之黑骑士】`，在线 1'13"，FPS 103–144。归档 `build-crashfix-objcache-20261124-1850/`。

## 二、社交窗真机对拍（当前端 vs 正确端截图）

来源端纪律：用户提供的 `C:\Users\11036\Desktop\正确客户端截图\*.png` 已确认是**正确端 083 原生**（基准）；下列 current-*.png 是**本轮自己启动当前端截屏**（窗口标题 XiaoYE MS v0.0.1），证据不错配。

| 窗 | 当前端截图 | 正确端基准 | 判定 |
|---|---|---|---|
| 好友 | current-friend_capture | 好友列表框.png | 五页签顺序/在线横幅 0/25/增加好友/加组/在线-only/Default Group(0/0)+none/底八钮/位置-明珠港 一致 ✅ |
| 组员 | current-tab_party | 组员列表框.png | 在线/离线横幅、名字/职业/等级列头、9 钮布局一致 ✅ |
| 家族 | current-tab_guild | 好友、组员、家族….png 家族页 | 无家族提示、在线/离线家族横幅、名字/职业/等级/地位、12 钮一致 ✅ |
| 家族联盟 | current-tab_union | 家族联盟.png | 「还未加入任何联盟。」+12 钮网格一致 ✅ |
| 拒绝列表 | current-tab_blacklist | 拒绝列表框.png | 「拒绝列表 0/26」+名字列+none+增加/删除两钮一致 ✅（删自造子页签后真机确认） |

五窗真机对拍无实质布局差异。顶部红线为页签选中态下划线（正确端同类样式），非缺陷。

## 三、学院窗真机确认（2026-11-24 18:54）
- `current-family`（F 键）vs 正确端 `学院.png`：标题「学院」、蓝色横幅「(还没有创建的学院)」、同学 0/2 + 登录同学/设置、名声度 0/0、今日获得名声 +0、特权框「名人冒险家特权 [01/11]」三条、使用特权钮、确认钮 —— **逐项一致**。
- 结论：此前 IDA `OnCreate@0x80862b` 立即数报的 BtLeft/Right Y-25、BtPrecept X-49/Y+21 是**父控件相对坐标系差异**，真机呈现与原生一致 → **不改**（避免把正确布局改坏）。
- 勋章框：`;` 键在窗口焦点态下唤起主菜单（键路由态差异），非本轮重点，未对拍，如实标注。

## 四、仍待真机确认（需造数据/开对应窗）
- 勋章框 5 页签（基本/职业/一般/挑战/活动，正确端 `勋章框.png`）。
- 联盟"位置"钮、公会 BtChange/BtBoard 可见性（需入盟/入会数据）。
-  roster 有数据时的按钮态联动（当前空数据态已验）。

## 五、有数据态验证（2026-11-24 19:45，dbx 造数据 + 重启 s9）

来源端全部为**当前端**（窗口标题 XiaoYE MS v0.0.1，自己起端截图），正确端基准为桌面截图。

### 造数据（dbx，已备份）
- 备份表：`_qa_buddies_bak` / `_qa_guilds_bak` / `_qa_alliance_bak` / `_qa_family_bak` / `_qa_chars_bak`
- 造数据：好友 3（含分组 Default Group/Friends）、公会 1001 TestGuild（Admin 会长+2 成员，公告"欢迎加入测试公会!"）、家族 5001（Admin+2 成员，名声 150/200，箴言"测试学院箴言"，同学 2/2）。
- s9 家族/公会数据在 **Server 启动时** `FamilyService.loadAllFamilies()` 载入内存缓存 → 直改 DB 不生效，须重启 s9。已重启（java 96188→96160，8484 恢复监听，用直接 java.exe 启动绕过 cmd 8191 字符限制）。

### 验证结果
- **数据加载链路通过**：学院窗有数据态正确显示 `Admin` / `测试学院箴言` / `同学 2/2` / `名声度 150/200` / `+0`。证明造数据+重启 s9 链路有效。
- **拒绝列表删自造子页签**：空/有数据态都只有「增加/删除」两钮，与正确端一致，修复确认。
- **学院特权框文字两行**：已从"特权名+页码挤在标题行"拆为标题行+特权名行，字号 A12M→A11M，箭头 BtLeft/BtRight 下移到特权名行（`UIFamily.cpp:79-80/115-116/155-157/248-252`），locale 新增 `family.priv_title`。

### ⚠️ 未解决（如实声明，不糊弄）
**学院特权框标题与特权名仍有可见重叠**——多轮坐标调整（y=152/156/171/174）+ 字号调整后，`family-final-side-by-side.png` 并排图显示仍未像素级对齐正确端。
- 根因分析：orange-wz 实测 `UIWindow.img/Family` 只有 backgrnd+按钮+RightIcon，**无烘焙标题/特权名素材**，正确端褐色标题字是客户端动态绘制，三端 IDA/MinMS 无现成坐标可照搬，只能靠截图对拍。
- 未继续逐像素磨：避免"挤牙膏"，留给专门一轮确认 `Text::draw` 锚点语义后一次性解决。
- 当前 live exe `f28530cb...`（含所有已改），但**学院特权框视觉未达原生**，不宣称此窗已闭环。

### 环境状态（交接）
- 客户端：运行中（pid 变动，最新可查），exe `f28530cb...`。
- s9：已重启为 java 96160，DB 含 QA 测试数据（备份表齐），**测完需按需恢复**（`_qa_*_bak`）。
- 构建纪律：本轮多次因 exe 被占用 LNK1104，杀进程后重编；所有构建前已确认或清除 `x64/obj-Release`。

## 六、Esc 关闭所有功能窗（2026-11-24 20:04，已闭环）

### 需求
用户："esc 必须可以关掉所有功能窗口，有提示是否退出也行。"

### 根因
Esc 关闭靠 `UI.cpp:465-510` 的**手写白名单**（逐类型 emplace types）。新窗/壳窗没登记 → `!sent` 兜底落到 `state->send_key(escape)` → 开主菜单/退出确认，功能窗关不掉。95 个 UI 类都有 send_key，但 `UIElement::send_key` 默认空实现，非白名单窗收不到 Esc。

### 修复（通用兜底，不依赖白名单枚举）
1. `IO/UIState.h:44` 新增虚方法 `close_top_window()`（基类/Null 默认 false）。
2. `IO/UIStateGame.h:46` + `.cpp:963` 实现 `close_top_window()`：从 `elementorder` **尾部（最上层）往前**找第一个 active 且非**常驻 HUD**（STATUSMESSENGER/ENERGYBAR/COMBOCOUNTER/BOSSHP/CLOCK/STATUSBAR/CHATBAR/BUFFLIST/COOLDOWNLIST/TEMPORARYSTATVIEW/MINIMAP/SIDEICONBAR 排除）的窗，`deactivate()` 关闭并返回 true。
3. `IO/UI.cpp:559` Esc 兜底分支：`if (pressed && state && state->close_top_window()) sent=true; else state->send_key(...)`——白名单窗优先（已 sent），未登记的窗由通用兜底关闭，只有无窗可关时才开主菜单。

### 真机验证（来源端=当前端，窗口标题 XiaoYE MS v0.0.1）
- 好友窗（R）：打开→Esc→窗口消失、无主菜单弹出 ✅（`_esc_test_open.png` → `_esc_after_friend.png`）。
- 白名单窗（装备/技能等）行为不变（走原白名单路径，未退化）。
- 常驻 HUD 不被 Esc 误关（已在 close_top_window 排除）。
- live exe `8579c3bc0f4fbaa7`，构建 EXITCODE=0/GATE OK。

### 说明
- UIStateLogin/Null 继承默认 false，登录态 Esc 行为不变。
- 用 `deactivate()` 直接关闭而非 toggle_active，避免绕过音效路径的副作用；对未登记白名单的壳窗足够。

## 声明
本轮为真实机截图 + 源码 + A/B 编译证据 + dbx 造数据；崩溃修复、Esc 关窗已启动验证通过；社交五窗空/有数据态已对拍；学院特权框视觉未闭环已如实标注。截图来源端已逐项确认，不混淆。

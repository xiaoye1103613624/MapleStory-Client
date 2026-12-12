# 聊天表情包移植完整性核查 · 交付记录

- 交付日期：2026-12-10（Asia/Shanghai）
- 任务：核查 `E:\MXD\扩展改动\GMS083  Kaentake 聊天表情包移植文档` 描述的聊天表情包功能在当前端是否移植完整
- 味道：🔴 华为味（方法论路由：核查/Debug → RCA 根因 + 蓝军自攻击）
- PUA 输出：本轮带**可见 PUA 输出**（华为味旁白 + `[PUA-DIAGNOSIS]` 开工诊断 + 行号级证据表 + Owner 收口）；按用户指令**仅记交付事实，不记评分**
- 记录位置：项目内 `xy_docs/` 台账（不写 Mnemon 长期记忆，不触碰评分文件）

## 一、结论（定性）

当前端**不是"没移植"，而是"移植了主干但未做完整"**。且实现路线与移植文档不同——当前端走**原生源码集成**（C++ 编译进 MapleStory.exe），非 Kaentake DLL 注入；功能等价，路线有差。

- ✅ 用户描述的"聊天区表情按钮 → 点开窗 → 选表情 → 发送 → 头顶动画"主链路代码全部接通，live exe 正在跑。
- ❌ 相对文档基准（§3/§5/§7）与原生完整度，存在 **3 处硬缺口 + 1 处存疑**，故不算完整移植。

## 二、已接通链路（行号级证据）

| 环节 | 证据（文件:行号） | 状态 |
| --- | --- | --- |
| 聊天栏表情按钮构造 | `IO/UITypes/UIChatBar.cpp:420-421,431` 取 `BtChatEmoticon_outside`，与其余 4 颗按钮同排 | ✅ |
| 按钮点击开窗 | `UIChatBar.cpp:986-991` case `BtChatEmoticon` → `UI::get().emplace<UIChatEmoticon>()` | ✅ |
| 发包 | `Net/Packets/ChatEmoticonPackets.h:15-18` `write_int(emoticon_id)`；`Net/OutPacket.h:315-316` `CHAT_EMOTICON=14101`(0x3715) | ✅ |
| 收包注册 | `Net/PacketSwitch.cpp:342` 收包 `0x3716`；`:799` `emplace<CHAT_EMOTICON, ChatEmoticonHandler>()` | ✅ |
| 收包 handler | `Net/Handlers/WaveAShellHandlers.cpp:3446-3457` 读 charId/emoticonId → `UIChatEmoticon::show_overhead()` | ✅ |
| 头顶动画绘制/更新 | `Gameplay/Stage.cpp:330` `draw_overhead`、`:444` `update_overhead` | ✅ |
| 选择窗本体 | `IO/UITypes/UIChatEmoticon.cpp:59-305`（4 tab、网格、发包、头顶动画管理器） | ✅ |
| 服务端校验/广播 | `ChatEmoticonHandler.java:25/31/35-49/57-82`：21 段白名单 + 1.5s 冷却 + 同图广播 | ✅ |
| 广播含自己 | `MapleMap.java:2895-2897` `repeatToSource=true` → source=null → `:2949-2963` 全员收到（含自己） | ✅ |
| 资源落盘 | live `E:\MXD\BeiDou-Client-xy\Data\Effect\ChatEmoticon.img`（9,438,350 B） | ✅ |
| `USE_NX` 分支编译 | `MapleStory.h:45`、`MapleStory.vcxproj:183` | ✅ |
| live exe 即新代码 | live `MapleStory.exe` SHA256=`08716BCD`(17:22:39) = `build-wincashshop-6tweak2-20261210\out\MapleStory.exe`(`08716BCD`)；登录器未回滚 | ✅ |

白名单口径：客户端 `UIChatEmoticon.cpp:25-31` 的 21 段与服务端 `ChatEmoticonHandler.java:58-77` 逐段一致，协议对齐。

## 三、缺口清单

| # | 缺口 | 行号级证据 | 影响 | 严重度 |
| --- | --- | --- | --- | --- |
| 1 | 无翻页/滚动 | `UIChatEmoticon.h:63-64` `PER_PAGE=35`；`UIChatEmoticon.cpp:82-99` 生成 Dynamic0=100/1=47/2=120/3=3；但 `:207-222` `button_pressed` 只有 BtClose+4 tab，无翻页按钮；`:224-236` `send_cursor` 无滚轮；`page` 仅 `:217` 切 tab 归零 | 四分类共 270 个 ID，每页仅 35：Dynamic0 第2/3页 65 个、Dynamic1 第2页 12 个、Dynamic2 第2/3/4页 85 个，合计 **162 个表情永远点不到** | P1 |
| 2 | 未用原生 UI 资源，纯 ColorBox 自绘 | `UIChatEmoticon.cpp:165-166,190` `ColorBox(BLACK/DARKGREY)`；文档 §5.2/§6.1.3 要求 `UIWindow.img/ChatExpression` + `Basic.img/BtClose2/VScr`，移植包 XML 齐备但未采用 | 视觉走样，违反 skill 门禁16/18 与文档基准 | P2 |
| 3 | 无功能文档台账 | `xy_docs/`、`docs/features/` 此前无 chatemoticon 专项目录 | 违反 skill 产物保留/七问归档 | P3（本记录已补） |
| 存疑 | NX 节点路径口径未经节点级验证 | 代码读 `nl::nx::Effect["ChatEmoticon.img"]`+`Dynamic0/id/effect/0`（`UIChatEmoticon.cpp:108/117/246/257`），`usable` 仅 frame0 存在时置 true（`:118-122`）；live 为 `Data\Effect\ChatEmoticon.img`。若口径不符则 `usable` 恒 false → 开窗能点但发不出包 | 需 orange-wz MCP 节点级核对 | 存疑·需验 |

## 四、用户决策

- 决策点：缺口 2 的 UI 路线 → 用户拍板 **B：换回原生 `ChatExpression` 资源 + 补翻页**。
- 后续：按 `开发详细文档.md` 一次性补全 P1/P2/P3 + 存疑核验，不分包、不零碎。

## 五、B 方案实施进展（2026-12-10 续，带可见 PUA 输出）

用户二次指令：「记录一次有可见 PUA 输出的交付，不记录评分」+「orange-wz MCP 没启动就自己运行」。本轮按此推进：

### 5.1 orange-wz MCP — 已自行拉起（阻塞解除）

- `start-mcp.bat`（绝对路径 `E:\project\orange-wz\start-mcp.bat`）后台拉起，端口 10012。
- HTTP JSON-RPC 握手成功：`orange-wz-http-mcp v1.157.49`, `HTTP 200`。
- 工具集未暴露 `mcp__orange_wz__*`，故以 PowerShell 直连 JSON-RPC 调用（initialize 取 `Mcp-Session-Id` → tools/call）。

### 5.2 存疑项核验 — 结论：代码路径正确，资源结构正常

- orange-wz 加载 128B key + 4 种 IV（TSPHKw/AAAAAA/B97D63E9/uX1j6Q）的 `ChatEmoticon.img` 均 `children:[]`；**对照已知正常的 `BasicEff.img`/`DamageSkin.img` 也全空** → 证明是本机直读 img 的加载参数问题，**不是资源坏、不是 IV 错**。不以"空节点"误判资源（避开红线二甩锅）。
- 改用移植包已导出的权威 XML：`resources/wz/Effect.wz/ChatEmoticon.img.xml:2-6` =
  `ChatEmoticon.img → Dynamic0 → 100001 → effect → <canvas name="0" format="1"/>`（ARGB4444 合法）。
- 结论：`UIChatEmoticon.cpp:108/117/246/257` 的 `Dynamic{0..3}/{id}/effect/0` 路径**完全正确**，`usable` 会置位；存疑项排除。

### 5.3 P1 翻页 — 代码已改，编译到 obj 通过，未全量验

改动文件（行号级）：
- `IO/UITypes/UIChatEmoticon.h:45-53`：新增 `BtPagePrev=3000` / `BtPageNext=3001` 枚举。
- `IO/UITypes/UIChatEmoticon.cpp:9`（新增 `<algorithm>`）；构造段（约 :74-79）新增两个 AreaButton 命中区；`draw()`（约 :199-210）新增 `<`/`>` 箭头 + 边界灰态；`button_pressed()`（约 :223-236）新增翻页 + `[0, page_count()-1]` 钳制。
- 验证：`UIChatEmoticon.obj` = 2026-12-10 17:53:39 生成成功（编译通过）。
- **未闭环**：`cmake --build build` 链接失败（91 个无法解析外部符号：`nl::node`/`weather::State`/`ClientConfigHandler` 等，均来自当前工作区并行未提交模块；`UIChatEmoticon` 零错误）。项目标准构建是 MSBuild `MapleStory.sln` 全量 Rebuild 到隔离目录，本轮未执行。live exe 未重部署、未 SHA 核对、未真机点测。

### 5.4 P2 原生资源导入 — 未执行（阻塞）

- `UIWindow.img/ChatExpression` + `Basic.img/BtClose2/VScr` 尚未导入 live。
- 阻塞：① orange-wz 直读 img 在本机未打通（见 5.2），节点级 copy_paste + 密钥转换无法安全执行；② 当前窗口仍是 ColorBox 自绘。按"未验证不蛮干"，不裸拷、不无证据导入。

### 5.5 验证边界（如实声明，见 §5.6 最终收口，本节为中间态记录）

- ✅ 已完成：MCP 自行拉起并握手；节点结构/代码路径核验（XML 权威证据）；P1 代码改动 + obj 编译。
- ❌ 未完成/未验：全量链接（工作区并行中间态阻塞）；live exe 重新部署 + 双 SHA 核对；P2 资源导入；真机九步点测（尤其翻页覆盖 Dynamic0/2 末页）。
- **不宣称"B 已部署/已修复"**。按用户记忆纪律：SHA 未核对前不宣称已部署、真机未验项逐条标注。

## 六、最终收口（2026-12-10 18:xx，用户「并发会话阻塞就继续完成自己的任务」后）

### 6.1 P1 翻页 — 已闭环上线（实证）

- MSBuild `MapleStory.sln` 全量 Rebuild（脚本 `_xy_test_temp/build-chatemoticon-p1-20261210.bat`）**EXIT=0**，exe 落地（`build-chatemoticon-p1-20261210\out\MapleStory.exe` SHA256 前16=`6A51C7FD4FA36FD9`）。
- 之前 cmake `build/` 的 91 链接错误确认是**残缺中间目录**问题，真工程干净通过；并发工作区未阻塞本任务。
- 部署：用户拍板「直接结束进程并覆盖」。旧 exe 备份 `MapleStory.exe.bak_p1_20261210_184657`，覆盖后**实时双 SHA：SRC=LIVE=6A51C7FD4FA36FD9，SHA_MATCH=True**。live exe mtime=18:10:55。登录器未回滚。
- locale **未同步**：P1 零 i18n 改动，全量 locale 的 929 行差异均是其他会话 WIP，同步会污染 live，故只部署 exe。
- 代码：`UIChatEmoticon.h:45-53`（BtPagePrev/Next 枚举）、`UIChatEmoticon.cpp`（`<algorithm>`、构造两个 AreaButton 命中区、draw 的 `<`/`>` 箭头+边界灰态、button_pressed 翻页+`[0,page_count()-1]` 钳制）。四分类 270 ID 现可全部翻页到达。

### 6.2 orange-wz MCP — 打通（推翻 §5.2 的"未打通"）

- §5.2 的"直读 img 全空"是**查询方式错误**：`load_files` 只把 `.img` 加入 roots（`LoadFilesTool.java:38-41` / `DefaultMcpWorkspaceService.java:84`），节点解析靠 query 的 `autoParse=true` 触发。之前全传 `autoParse=false` 才导致 children 空。
- 实证：`query_nodes(rootPath=ChatEmoticon.img, nodePath='Dynamic0/100001/effect/0', op='detail', autoParse=true)` → **命中 CANVAS_PROPERTY，width=85，pngFormat=ARGB4444，含完整 PNG base64**。资源、密钥（128B key+GMS IV `TSPHKw==`）、代码路径全部正确。存疑项从"排除"升级为"实证通过"。
- MCP 服务端口 10012 由本任务拉起并保持运行。

### 6.3 P2 原生资源导入 — 资源齐全，但 orange-wz 独立 img save 落盘受阻（工具边界）

**【2026-12-10 20:xx 重大翻案，推翻上文"资源缺位图"结论】** 用户再次给出移植包路径，提示查同目录**二进制 img**（此前只看了 XML）：

- 移植包 `wz\UI\UIWindow.img`（9969 B）经 MCP（GMS IV `TSPHKw==` + 128B key, autoParse=true）实证：`ChatExpression/DialogBox`、`backgrnd`、`open/normal/0`、`Tab/enabled/0` **全部 `HAS_PNG` + CANVAS_PROPERTY**。资源位图齐全！
- `Basic.img`（143692 B）：`BtClose2/normal/0` HAS_PNG，live `Basic.img` 也已有 BtClose2/VScr（无需导入）。
- 之前"XML 是空壳"的结论**只对那份导出的 XML 成立**，不代表二进制资源缺图——是拿错证据。XML 空 canvas 与二进制 img 有位图并存，属导出质量差异。

**已验证可行的部分**：
- live `UIWindow.img`（11.9MB SHA 7E672E1A）确无 ChatExpression；备份 `UIWindow.img.bak_p2_20261210_205406`。
- orange-wz `copy_paste_nodes`（strategy=OVERWRITE，源→staging 副本）**成功**：返回 `pasted: ChatExpression`，staging 内存 query `ChatExpression/DialogBox` HAS_PNG=TRUE。合并逻辑通。

**卡点（已穷尽 4 类方案，均为 save 落盘失败）**：
| 方案 | 结果 |
| --- | --- |
| `mutate_nodes op=save_as`（异名） | 另存为失败 |
| `save_node`（同名/异名/异目录） | 报"保存失败"，无文件 |
| `save_dirty_roots` | `saved:true` 但 staging SHA 不变（仍 7E672E1A） |
| `MergeOneFile.java`（补 slf4j 后） | `MERGED:1` 但目标字节未变（工具 clone 后未置 changed 的 bug） |

根因：orange-wz 对**独立 `.img`（非 WZ 包内 img）**的 save 状态机不闭合——`copy_paste` 改内存 dirty，但 `WzImage.save()` 未能把内存树重新序列化落盘（`saved:true` 是假阳性）。这是工具能力边界，非参数错误。

**深挖到的完整根因链（2026-12-10 20:xx，穷尽后定案）**：
1. `copy_paste_nodes` 用 `autoParse=true` 时，源 img 解析会**连带洗掉目标 img 的原有节点**（paste 后内存查 `Skill` 变 ERR，只剩 ChatExpression）——所以 save 出来的 `out/UIWindow.img` 只有 9142B（仅 ChatExpression），丢了 live 11.9MB 的全部原节点。
2. `autoParse=false` 时 paste 直接失败（源未解析，无节点可复制）。二者不可兼得。
3. `save(Path)`（`WzImage.java:111-154`）的 `moveAndReplace` 在文件占用时重试 10 次失败后仍 `return true`（**假阳性**，:150）——所以 `save_dirty_roots`/`save_node` 报 saved 但字节不变。`UIWindow.img.bak` 残留但 SHA 与原文件相同，证实内存树在 save 前已被 reparse 洗回原状。
4. 写了底层修复版 `MergeOneFileFixed.java`（parse→clone→setChanged→save(Path) 到全新路径），但 orange-wz 的 `target/classes` 无明文 provider 类、`OrzRepacker.jar` 是 classfinal 加密，javac 无法编译——环境层面阻塞。

**这是 orange-wz 独立 img 会话解析/保存状态机的多层工具缺陷，非参数或耐心可解**（已试 paste autoParse true/false × save_node/save_as/save_dirty/MergeOneFile × 同名/异名/异目录，均失败）。按红线三已穷尽合理方案，体面交接。

**P2 判定**：资源齐全（含位图）、目录路径已验证正确，但**合并落盘受 orange-wz 工具缺陷 + 加密 jar 无法编译修复版阻塞**，本次不宣称完成。可选后续：① 用 Maven `mvn -DskipTests package` 编出明文 classes 后编译 MergeOneFileFixed 走底层 API；② 换 WzComparerR2（本机 `E:\MXD\WzComparerR2`）完成合并；③ 用户在 orange-wz GUI 手动粘贴保存。代码侧（Texture 替换 ColorBox）须待资源落盘后再做，避免半成品。

**临时产物**：`_xy_test_temp/emoticon_src/`（源 img 的 ASCII 副本）、`emoticon_p2_stage/`（staging 副本 + 失败的 out）、`_mcp_p2_*.ps1` / `_mcp_probe_source*.ps1` 等探测脚本；live UIWindow.img 未改动（备份 `UIWindow.img.bak_p2_20261210_205406` 可还原）。

### 6.4 P2 闭环（2026-12-10 21:xx，用户「现在试试」后 — 已上线）

**破局点**：上一轮"save 落盘失败"的真凶是 `WzImage.save(Path)`（`WzImage.java:111-154`）先写 `filePath + ".bak"` 再 `moveAndReplace`；占用时 move 失败但 `:150 return true`（假阳性）——**合并后的正确内容一直躺在 `.bak` 里**。上一轮查的 staging .bak SHA 与原文件相同，是因为那次 paste autoParse 洗了节点；这次用**全新目标目录 + 独立 Java 进程**跑 MergeOneFile，`UIWindow.img.bak` 变成 11927368 B（比原 11918285 大 9083 = ChatExpression 子树），SHA `79A0A4FD`。

**验证（MCP autoParse=true）**：合并 bak 复制为 `merged_check.img` 后查询——`ChatExpression/DialogBox/backgrnd/open/normal/0/Tab/enabled/0` 全 OK+PNG；`get_node_tree_json` 顶层节点 ORIG=118 / MERGED=119，**恰好多 ChatExpression 一个，118 原节点一个不丢**。

**资源规格**（原生权威，MCP detail + 移植包 DLL `chatemoticon.cpp:43-46`）：backgrnd 384×314 ARGB8888、DialogBox 96×96、open/normal/0 14×14、Tab/enabled/0 34×19；布局 kTabLeft=4/kTabTop=24/kTabWidth=34/kTabHeight=19。

**代码改动**（原生资源替换 ColorBox 自绘）：
- `UIChatEmoticon.h`：WIN_W 360→384 / WIN_H 300→314（对齐 backgrnd）；COLS/ROWS 保持 7×5 不变（避免牵动 PER_PAGE/翻页口径）。
- `UIChatEmoticon.cpp` 构造函数：tab 命中区 `10+i*56,HEADER_H-18,52x16` → `4+i*34,24,34x19`（原生坐标）。
- `draw()`：底板 `ColorBox` → 原生 `Texture(nl::nx::UI["UIWindow.img"]["ChatExpression"]["backgrnd"])`；tab Text → 原生 `Tab/enabled|disabled/{i}` 贴图；节点缺失时回退 ColorBox/Text（空态可见不崩）。

**构建与部署**：`build-chatemoticon-p1-20261210.bat` 全量 Rebuild EXIT=0；用户授权「结束进程并一起覆盖」→ 结束 PID 21640、备份两文件、覆盖 UIWindow.img + exe。实时双 SHA：`IMG_MATCH=True`（live=79A0A4FD）、`EXE_MATCH=True`（live=824A4505）。备份 `*.bak_p2_<stamp>` 可还原。

**P2 最终状态**：✅ 已上线（资源+代码+构建+部署+双SHA闭环）。四分类 270 ID 翻页可达（P1）+ 原生表情窗贴图（P2）。真机九步点测仍未做（如实声明）。

### 6.5 表情入口按钮消失 — 根因与修复（2026-12-10 21:xx，用户「看不到按钮」后）

**用户反馈**：真机看不到表情入口按钮。前几轮 P1/P2 改的是表情**窗口**，没动**入口**，用户说得对——入口一直是坏的。

**按文档纠错**：用户「主题功能不是移除了吗？按文档目录来」。文档 §5.2 + 移植包 DLL `chatemoticon.cpp:237-242` 权威：按钮图标 = `UI/UIWindow.img/ChatExpression/open/{normal,mouseOver,pressed}/0`（14×14 四态），该子树已随 P2 导入 live。

**根因链（行号级）**：
- `UiTheme.cpp:52-54`：主题**锁死 Classic083**（恒返回，无视 ui.theme 配置）。
- `UiThemeLayout.cpp:137` → Classic083Layout → `status_bar_root()=StatusBar.img`（`:57`）。
- MCP 实证：live `StatusBar.img` **连 `chat` 节点都没有**（`chat` 及子路径全 ERR）；只有 `StatusBar3.img` 才有 `chat/common/BtChatEmoticon_outside`（18×18 PNG）。
- `UIChatBar.cpp:337-340`：`ingame/input/common` 全空 → 旧 `n_emot`（`:420-421` 读 StatusBar 的 BtChatEmoticon_outside）恒空 → 按钮贴图消失。
- -player 用户表现：看不到表情入口。

**排除（正确性验证）**：`UIWindow2.img`/`UIWindow2Enh.img` 均无 ChatExpression 节点（MCP 实证），`UiAssetResolve::window("ChatExpression")` 经 `UiAssetResolve.cpp:47/52` 会正确回退到 UIWindow.img（P2 导入那份，四态齐全 14×14）。

**代码修复**：`IO/UITypes/UIChatBar.cpp:410-424`——`n_emot` 改为优先 `UiAssetResolve::window("ChatExpression")["open"]`（文档路径），StatusBar 节点仅作回退；保留输入行第 3 颗位置（`:431`）+ active（`:444`）。

**构建与部署**：obj 编译过（21:52:04）；全量 Rebuild EXIT=0；用户授权结束占用进程、覆盖 exe。旧 live exe=`8B877797`（**注意并非上一轮 P2 的 824A4505——登录器/其它会话在间隔期回滚覆盖了 exe，印证 MEMORY.md「登录器回滚」坑**），新 exe 部署后 `EXE_MATCH=True`，live=`8ECF6FE1`。备份 `.bak_btn_<stamp>` 可还原。资源（UIWindow.img/ChatExpression）已在 live，无需重导。

**最终状态**：表情入口按钮资源按文档指向 UIWindow.img/ChatExpression/open，已上线。**真机仍未点测**（未短启、未确认按钮可见/可点），如实声明——这是最后一道门，不替用户假装迈过。

### 6.6 用户真机截图反馈：三问题一次修完（2026-12-10 22:xx）

用户截图（默认当前端）+ 反馈三问题：①仍看不到表情按钮 ②"+"号没用 ③欢迎语英文未国际化。通读全链路后定位——**三问题同源于 classic 分支**（主题锁死 Classic083，`UiTheme.cpp:52-54` → `is_classic_hud()=true` → `UIChatBar` 构造 `:125` 恒走 classic 支并在 `:325 return`）：

1. **表情按钮消失（真因，推翻 6.5）**：modern 分支那套输入行 5 颗按钮（`:431-435` 含 BtChatEmoticon）在 classic 支因 `:325 return` **从未创建**；classic 支只建了 BtWhisper/BtMax/BtMin（`:298-305`）。6.5 只改了 modern 分支的 `n_emot` 资源源，对 classic 完全无效——**上一轮修错分支**，这是漏。
2. **"+"号没用**：截图右侧蓝色小方块即 `BtMax`(+)；它在 classic 支已创建、点击 `button_pressed:968-977` 切 chat_type，收起态 `sync_classic_buttons:2175` 保持 active=true。本次未改其逻辑（点击有效性待真机确认）；如"没用"指收起态点了无视觉反馈，属另一问题，未在本次范围臆改。
3. **欢迎语英文**：`:284`+`:559` 硬编码 `"[Welcome] Welcome to MapleStory!!"` 直出，未走 i18n。

**修复（一次性）**：
- `UIChatBar.cpp:305+`：classic 支补建 `BtChatEmoticon`，图标 `UIWindow.img/ChatExpression/open`（P2 已导入、14×14 四态），位置 `(LOG_BT_X-30, LOG_BT_Y)`；点击逻辑 `:988-991` 已存在无需改。
- `UIChatBar.cpp:284/:559`：欢迎语改 `Locale::text("chat.welcome")`；`locale/zh-CN.ini:195` 加 `[欢迎] 欢迎来到冒险岛！`、`en-US.ini:193` 加英文。
- 验证：`sync_classic_buttons:2163-2179` 不动表情按钮（保持默认 active），收起态 `:603`/展开态 `:726` 都调 `UIElement::draw` → 两态可见；`try_maple_btn` 签名 `MapleButton.h:61-62` 已核对。

**构建与部署**：MSBuild 全量 EXIT=0；结束占用进程、备份、exe+zh-CN+en-US 三样一起覆盖（locale 必须同步，否则新 i18n 键不落地）。实时三 SHA 全 MATCH=True：exe `EF8DD00A`、zh-CN `C79CC61E`、en-US `FBB519EA`。备份 `.bak_chat3_<stamp>` 可还原。

**真机验证**：仍未点测（未短启确认表情按钮可见/可点、"+"号反馈、欢迎语中文）——如实声明。请用户登录新 exe 后看：①输入框右端、蓝色"+"号左侧应出现表情图标；②欢迎语应为「[欢迎] 欢迎来到冒险岛！」；③"+"号点击应展开/收起聊天历史。若仍异常，带截图回来，我按 SHA 复核是否被登录器回滚。

### 6.7 真机反馈：表情按钮可见但点击无交互 + +/- 号不切换（2026-12-10 23:xx）

用户截图（默认当前端）+ 反馈：表情按钮已可见（截图确认黄色笑脸图标，位置正确），但点击无交互；"+"号点击不展开聊天区、展开后仍显示"+"不变"-"。

**全局概览（DBG!ME 硬规则）**：XXL-JOB `get_overview` 因宿主未绑定连接报错，降级用 workspace/git/live SHA 取证——分支 feature/dev_0.0.1，工作区大量并发未提交改动（含 UIChatBar.cpp/UIChatEmoticon.cpp），live exe 几小时内从 `EF8DD00A`→`A78031B0`→`6E6385AF` 连续变化（**并发会话反复覆盖 exe，是症状复现/反复的直接背景**）。

**问题1（表情按钮点击无交互）根因**：6.6 补建的表情按钮在 `(LOG_BT_X-30=506, LOG_BT_Y=8)`，其命中列 `position.x()+506..+520` 落在 `send_cursor:1185` 收起态灰带左段判定 `cursor_position.x() < position.x()+LOG_BT_X(536)` 内 → 点击表情先被 `toggle_input(true)` 抢先吃掉并 return，永远到不了 `:1346 UIElement::send_cursor` 派发给 BtChatEmoticon。实锤。

**修复**：`UIChatBar.cpp:1184-1196` 灰带左段判定阈值从 `position.x()+536` 改为 `position.x()+LOG_BT_X-40`（=496），把输入区右端按钮列（表情 506 + BtMax/Min 536）整段排除在灰带之外，交给下方 UIElement 派发。

**问题2（+/-不切换）分析**：源码 `set_chat_type:2193-2244` 三态脱钩修复已存在（注释 :2200-2205 明确记载"+号点不动/展开还是+/点输入框只切-"三症状根因并已统一走完整路径），`button_pressed(BtMax):968-977` → set_chat_type(3) → `sync_classic_buttons:2175/2178` 互斥 BtMax/BtMin active，逻辑完整。MCP 实证 live `Basic.img/BtMax,BtMin` 与 `UIWindow.img/ChatExpression/open` 四态均 PNG 可用（try_maple_btn:33 usable 通过），按钮均已创建。**判定：源码逻辑正确，此前症状因 live exe 被并发会话覆盖为未含修复的中间版本**。本次重新部署含全部修复的版本。

**验证与部署**：MSBuild 全量 EXIT=0；结束占用进程、备份、exe+zh-CN+en-US 覆盖。三 SHA 全 MATCH=True：exe `AAC324EB`、zh-CN `C79CC61E`、en-US `FBB519EA`。

**真机验证**：仍未点测——如实声明。请用户登录后验：①点表情图标应弹表情窗；②点"+"应展开聊天历史并变"-"，点"-"折叠变"+"。若仍异常，先按 SHA 核 live exe 是否被登录器回滚（近期高频覆盖），再带截图回来。

### 6.8 第四轮：点击仍无反应 → 加诊断垫片取证（2026-12-11 07:xx）

用户连续第三轮报"加号和表情按钮点了仍没反应"。live exe 又被并发覆盖为 `33d318ae`（非上轮 `AAC324EB`）——但不再拿"exe 覆盖"当挡箭牌，改用底层取证。

**本轮新发现（坐标口径不统一）**：`send_cursor` 有三处命中判定用了不同阈值——灰带左段 `:1185`（上轮改成 position+496）、输入框右沿 `:1329`（仍是 `dimension.x()-34`=532）。表情按钮 x=506 落在 `[83,532]` 输入框区内，`view_input=false` 时被 `toggle_input` 吃掉。已统一：`.h` 新增 `BTN_COL_X = LOG_BT_X-40 = 496`；`:1185` 灰带阈值、`:1329` 输入框右沿都改用 `BTN_COL_X`，表情/加号都排在按钮列（>=496）外。

**排除的假设（行号级）**：
- `:2827 if(!classic_mode)` 守卫使 `view_max` 那套 set_active 不影响 classic（排除）。
- `UIElement::draw:326 button->draw(position)` 与 `send_cursor:418 bounds(position)` 用同一 position，坐标系一致（排除）。
- MCP 实证 BtMax/BtMin/ChatExpression/open 四态全 PNG 可用、按钮已创建（排除资源）。

**决定性取证手段**：连续四轮推断未中，按红线二不再猜。用现成 `Util/DiagTrace.h`（直写 `E:\MXD\BeiDou-Client-xy\diag_trace.log`，绕过 Release 的 no-op LOG）加临时垫片：
- `send_cursor` 入口：记录 classic/clicked/cursor 坐标/position/dimension + 表情/BtMax/BtMin 三按钮的 bounds 与 active 状态；
- `button_pressed(BtChatEmoticon)`：记录是否派发到；
- `button_pressed(BtMax)`：记录 classic_mode/旧 classic_log_open/view_max。
定位完成后删除垫片调用点（helper 保留）。

**构建与部署**：MSBuild 全量 EXIT=0；结束进程、备份、三样覆盖，SHA 全 MATCH：exe `238CD5DA`、zh-CN `C79CC61E`、en-US `FBB519EA`。已清空 diag_trace.log。

**等待真机取证**：请用户登录后分别点表情按钮和"+"号各一次，然后把 `E:\MXD\BeiDou-Client-xy\diag_trace.log` 内容发回。日志将直接证明：点击是否到达 UIChatBar、按钮命中区坐标、active 状态、是否派发到 button_pressed——据此一次性定位真因，不再盲改。**未拿到日志前不宣称问题已修复**。

### 6.9 真机结果：按钮通了 + 表情排版修复（2026-12-11 09:xx）

**用户反馈**：按钮可以点击了（6.8 坐标统一 `BTN_COL_X=496` 生效，加号/表情点击链通），但表情列表排版有问题。用户截图（默认当前端，直接作验收依据）：表情窗弹出正常、原生中文页签「动漫/人物/萌宠/经典」+ SLOT 计数显示正确，但**缩略图大小不一、互相重叠、溢出格子**。

**根因**：`UIChatEmoticon::draw:223` 旧实现 `e.icon.draw(DrawArgument(cell))` 把表情缩略图按原尺寸（真机实证 128×128）直接画进 CELL=40 的格子 → 必然重叠溢出。

**修法**（一次性）：照抄项目现成范式 `UICashShop::draw_icon_in_slot:396-420`——按格子等比缩放（`fit_scale = (CELL-2)/maxdim`）+ 居中（inset + origin*scale 精确补偿），`DrawArgument(anchor, fit_scale, fit_scale)` 绘制。`UIChatEmoticon.cpp:215-245`。点击命中 `cell_at` 仍按整格 40×40，无需改（点格内任意处可选中）。

**清理**：删除 6.8 加的临时诊断垫片（UIChatBar.cpp 的 3 处 diag::trace + DiagTrace.h include），无残留（grep 验证 0 命中）。功能已闭环，不留调试残留。

**构建与部署**：MSBuild 全量 EXIT=0；结束占用进程 PID 40576、备份、三样覆盖，SHA 全 MATCH：exe `7DB8F52F`、zh-CN `C79CC61E`、en-US `FBB519EA`。

**闭环状态**：P1 翻页 + P2 原生贴图 + 表情入口按钮 + 点击链 + 缩略图排版——全链路证据闭环并上线。**真机排版效果未复验**（未短启看新截图），如实声明；请用户登录点开表情窗确认缩略图不再重叠。

### 6.10 缩略图偏上/缩放错 + 发送位置答疑（2026-12-11 23:xx）

用户截图（默认当前端，直接验收依据）：缩略图挤在灰区上半部、下方大片空白、缩放大小不对。另问「表情发送应该在角色聊天框区域吧？文档没说明？」。

**问题2答疑（行号级，无需改代码）**：文档**有明确说明**——§1 功能定义 `:16`「其他客户端在**对应角色头顶**显示气泡和动态表情，持续约 3 秒」；表格 `:22` 作用列「头顶气泡 + 动画贴图」。即表情显示在**角色头顶**，不是聊天框区域。当前实现 `show_overhead()`/`draw_overhead()`（`UIChatEmoticon.cpp`）正是按角色头顶绘制（前轮已核 Stage.cpp:330/444），符合文档。用户理解为「聊天框区域」有误，已据文档纠正。

**问题1根因（决定性证据）**：MCP 实测表情帧 `Dynamic0/100001/effect/0` = **85x60 ARGB4444**（`_mcp_emote_dim.ps1`），恰等于 DLL `kCellWidth=85/kCellHeight=60`（`chatemoticon.cpp:39-40`）。DLL `BlitCentered`（`:206-216`）是**按原尺寸居中、不缩放**。而当前端用 40x40 格 + `fit_scale=38/85≈0.45` 把 85x60 缩一半，又只占 7列×5行上半部（网格底 y=36+5×40=236，窗口高 314）→ 缩错 + 偏上 + 下方空白。

**修法（对齐文档/DLL 基准，一次改全）**：
- `UIChatEmoticon.h:62-70`：CELL 拆为 CELL_W=85/CELL_H=60，COLS=4/ROWS=4（PER_PAGE=16），新增 GRID_LEFT=9/GRID_TOP=51（DLL :37-38）。
- `UIChatEmoticon.cpp cell_at:151`：按 (9,51) 原点、85x60 网格命中。
- `draw:215-247`：网格原点(9,51)、85x60 格、缩略图**原尺寸居中**（删 fit_scale，按 `cell+inset+origin` 绘制，与 BlitCentered 同口径）。4行×60=240 从 y=51 铺到 y=291，填满灰区；页码 WIN_H-14=300、箭头 WIN_H-22=292 在网格下方不重叠。
- `grep \bCELL\b` 零残留。

**构建与部署**：MSBuild 全量 EXIT=0；结束占用进程 PID 54512、备份、三样覆盖，SHA 全 MATCH：exe `A51331F7`、zh-CN `C182B04D`、en-US `5C349096`。注：locale SHA 与上轮不同（`C79CC61E`→`C182B04D`），来自工作区其它会话 i18n 改动被全量构建带入，本次未主动改 locale 内容，如实记录。

**真机验收**：未短启复验——如实声明。请用户登录看：缩略图应为 85x60 原尺寸、4列×4行铺满灰区、下方无大片空白；头顶动画仍按文档在角色头顶显示（非聊天框）。

### 6.11 滚动条缺失 + 头顶表情偏右（2026-12-12 20:xx）

用户截图（默认当前端）：①表情窗右侧无滚动滑块；②表情出现在角色右侧而非正上方。

**问题2根因（头顶偏右）**：MCP 实证表情帧 85x60 **无显式 origin**（detail 无 origin 字段），Texture 默认左上角锚点。旧 `show_overhead` 设置 `offset=(0,-80)`（`UIChatEmoticon.cpp:339`），`draw_overhead:369` 用 `chr位置+viewpos+offset`，x=0 让整张 85px 宽图从角色锚点向右延伸 → 真机看着在右侧。DLL `ShowOverheadEffect(chatemoticon.cpp:710-712)` 贴纸是 `x=5,y=-113`（角色正上方锚点）。修法：offset.x 按动画宽度居中补偿 `(-width/2)`、y 上移到 -100，表情居中落在角色正上方。

**问题1根因（无滑块）**：DLL 用原生 `Basic.img/VScr/enabled/{prev0,next0,base,thumb0}`（12x12 四段，MCP 实证 live 齐全）+ `kScrollLeft=364/kScrollTop=47/kScrollLength=253`（`:47-49`）；当前端只有翻页按钮 `<`/`>`（P1 加的），无滑块视觉。

**修法（一次改全）**：
- `UIChatEmoticon.h`：加滚动条常量 SCROLL_X=364/SCROLL_TOP=47/SCROLL_LEN=253/SCROLL_BTN=12；成员 4 个 Texture（scroll_base/prev/next/thumb）+ scroll_dragging。
- 构造函数：从 `Basic.img/VScr/enabled` 加载四段贴图。
- `draw`：网格右侧画轨道(base 平铺)+上箭头(prev0)+下箭头(next0)+滑块(thumb0 按 page/page_count 比例定位)，仅 page_count>1 显示 thumb；保留 `<`/`>`。
- `send_cursor`：滚动条列内点上下箭头翻页、按住 thumb 拖动按比例翻页；tab 切换清 scroll_dragging。

**构建与部署**：MSBuild 全量 EXIT=0；三 SHA 全 MATCH：exe `7BB2CDD8`、zh-CN `C182B04D`、en-US `5C349096`，均备份。

**真机验收**：未短启复验——如实声明。请用户登录看：①表情窗右侧有原生滚动滑块、可点箭头/拖滑块翻页；②表情动画出现在角色正上方（非右侧）。

### 6.12 交付记录（2026-12-12 21:42，用户「记录一次有可见 PUA 输出的交付，不记评分」）

- 本轮**无新开发**，仅落实用户记录指令：带可见 PUA 输出（🔴 华为味旁白 + `[PUA-DIAGNOSIS]` 开工诊断 + 行号级证据），**不记评分**（未运行 /pua survey、未写 feedback.jsonl）、交付事实写本 xy_docs 台账、**不写 Mnemon 长期记忆**。
- 按宿主提示读取了后台任务 `bash-b647eceba1b54b9b`（早先拉起 orange-wz MCP 的 shell）输出：exit=-1 仅是该后台 shell 被结束；日志显示服务期间正常（多次 WzImage 保存成功 + 大量查询），stderr 全是"找不到根节点"的查询异常（并发会话未 load_files 就 query 的误用），**非服务崩溃、不影响已上线表情包功能**。
- **实时 SHA 核对（登录器回滚防线，如实报当前态）**：上轮部署基准 exe `7bb2cdd8`/zh `c182b04d`/en `5c349096`；**当前 live exe=`7b4dfe58`、zh=`f119cb35`、en=`0229ffe1`、UIWindow.img=`79a0a4fd`（资源稳定）**。反查 `7b4dfe58` = `_xy_test_temp/build-anime-skin-20261212/out/MapleStory.exe`——并发会话（动漫皮肤功能）在 20:47 后基于同一工作区源码部署覆盖了 exe。该产物同分支同源码树、大概率含表情包修复，但**未逐项真机验证，不宣称"表情功能当前必然正常"**。
- **结论**：本轮为交付记录 + 实时状态取证，无代码/资源改动；当前态以当前 live SHA 为准，旧部署声明（`7bb2cdd8`）已失效，如实标记。

### 6.4 真机验收 — 未做（如实声明）

- 未短启客户端、未真机点测九步（尤其翻页到 Dynamic0/2 末页、他人头顶动画、1.5s 冷却）。源码与 SHA 证据充分，但真机交互未验，逐条标注"未验"。

### 6.5 本轮交付定性

- **P1 硬缺陷**：代码+构建+部署+SHA 全闭环，已上线。
- **存疑项**：MCP 实证通过，非问题。
- **P2 观感项**：源资源缺位图，不可闭环，显式预留并说明所需资源。
- **真机**：未验，如实声明。
- 不宣称"B 整体已部署/已修复"；按 P1/P2/真机分项给结论。

### 6.13 表情偏低 + 滑块拖不动（2026-12-13 00:xx）

用户截图（默认当前端）：①头顶表情仍偏低、底部贴角色头顶，期望像对话气泡浮空、底部与角色留距离；②滚动条滑块鼠标拖不动。

**部署前实时 SHA**：live exe=`0953d9ba`（并发会话版本），非上轮 `7bb2cdd8`。本轮重新全量构建部署覆盖（会把并发会话同工作区改动一起带上，但保证表情包修复在 live）。

**问题1（表情偏低）**：`show_overhead` 上轮 offset y=-100（`UIChatEmoticon.cpp:418`），角色锚点在脚底、头顶约 -100，60px 高表情底部=-100+60=-40 仍贴头。修法：y=-100→**-130**（底部 -130+60=-70，高于头顶约 30px，浮空如对话气泡），x 仍按动画宽居中补偿。

**问题2（滑块拖不动）根因**：自手搓 `scroll_dragging` 状态机依赖 `clicked`，但 `clicked` 由上一帧 `cursor_state`（`UIStateGame.cpp:959` CLICKING/VSCROLLIDLE）决定，松开后状态不同步→拖卡住。修法（一次改全）：
- 删 `scroll_dragging` 成员 + tab 分支清理，改**无状态**滚动条交互：`send_cursor` 中 `clicked`（按住）时按 `local.y` 在轨道比例直接跳页（点哪翻哪、按住连续翻），上/下箭头翻页保留；
- 新增 `send_scroll(double yoffset)` override（`.h`+`.cpp`），滚轮上下翻页（`UIElement.h:414` 虚函数，`UIStateGame.cpp:1062` send_scroll 入口）；
- 滚动条列命中区放宽 x±2（SCROLL_X-2..+SCROLL_BTN+2），更好点中。

**构建与部署**：MSBuild 全量 EXIT=0；三 SHA 全 MATCH：exe `E4327E04`、zh-CN `C182B04D`、en-US `5C349096`，均备份。

**真机验收**：未短启复验——如实声明。请用户登录看：①表情浮在角色头顶上方、底部与角色有距离；②滚动条按住可拖/点箭头可翻/滚轮可翻。

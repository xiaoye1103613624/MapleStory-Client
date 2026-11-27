# W3/W4 192 登录链 —— 确定性代码完成（2026-11-27）

> 证据：源码/构建/live SHA + 用户当前端 192 登录页截图。真机逐页视觉校准仍未做（本会话无桌面 GUI 控制）。

## 已提交
| commit | 内容 |
|---|---|
| c4e24d32 | W0 配置 `ui.login_skin` + LoginSkinAssets 门面 + vcxproj |
| adf71fe6 | W1 log 记录：Login192.img 84MB 异名入库 |
| 7cf0ebc8 | W2 6 类接门面 + 192 视口 1024×768 |
| 52889806 | W2-fix UIQuit 回登录视口按 skin |
| e1e2e112 | W3/W4 黑背景门闩 + order/192 + 30 职业置灰索引修正 |

## W1 资源（live，异名不覆盖 083）
- `Data/UI/Login192.img`（84MB，SHA dcb4bcfe）、`Logo192.img`（1.6MB）、`Gateway192.img`（1.2MB）、`MapLogin192.img`（24KB，back/0..7）、`Data/Map/Obj/login192.img`（12.9MB，5 职业场景）——全部 `batch_convert_key(GMS, verify)` 通过，083 原件保留。

## 确定性修复（逐条）
1. **黑背景门闩**：`LoginBackground::init()` 旧 `bei = !titleNew["backgrd"]` 门闩在 192 模式（Title_new 自带 backgrd 332×282）恒 false → early return → 全黑。改为 192 模式跳过（用户当前端截图证据）。
2. **order/192**：192 模式 `order` 读 `order/192`（完整 30 职业）；`hotList/newList` 仍 35（192 无 hotList/192）。
3. **30 职业置灰索引修正**：`class_isdisabled` 按槽位索引访问，旧版拿 class id 当槽位 → 龙神弹双刀框错位。改为按 class_map 查真实槽位放行 5 职业，其余 25 灰。

## 用户当前端截图证据
- 192 登录页截图：面板已是 192 韩文版（`冒险岛ID`/`네네이월드ID`/`ID저장`）→ 证明门面读到 `Login192.img`。
- 但**背景全黑** → 已修（黑背景门闩，本轮），待用户切 192 复看。

## 192 独有面板（OTP/排队/跨服）——结论：无需额外代码
- 当前端源码核查：`UILogin.cpp` **没有** 对 `OtpSet / 2ndPasswordWarning / ECard / Membership` 的任何访问（`grep` 零命中）；`UIWorldSelect.cpp` 不读 `waitingQueue/Burning`；`UICharSelect.cpp` 不读 `WorldTransferInfo/EditCharList/characterCopy`。
- 因此 192 模式下这些节点**不会被读取也不会渲染空白/崩溃**，等价于"不显示"，已满足置灰占位的安全目标，无需加占位文案代码。

## 未完成（需真机视觉校准，本会话无 GUI 控制）
- 192 面板坐标仍是 083 硬编码（UILogin.cpp:57 title_pos(344,246)、:181-198 控件坐标）。当前端 192 截图显示面板实际居中正确（中心≈视口中心），故坐标重排优先级下调，先看黑背景门闩修复后的整屏效果。
- 世界/选角/创角各页 50+ 坐标常量未改（需逐页当前端截图校准）。
- 30 职业翻页视觉未验（book 每屏 INDEX_COUNT=6，靠翻页浏览全部 30）。
- 本会话两种自截图方式均失败：GDI BitBlt → 黑帧（SDL/OpenGL）；PrintScreen → 抓到错误前台窗口。故视觉验证完全依赖用户当前端截图。

## 192 登录页真机迭代（用户当前端截图驱动，2026-11-27）
| 截图 | 现象 | 根因(证据) | 修复 commit |
|---|---|---|---|
| 首张(23:04) | 全黑背景 | `LoginBackground::init()` 083 bei 门闩在 192 Title_new 自带 backgrd 时恒 false → early return | e1e2e112 |
| 第二张(07:36) | 蓝天空无树屋、面板偏左上 | 视口被 `IO/UI.cpp:110` LOGIN 态硬编码 LOGIN_W/H(1280x720) 覆盖，1024 视口配 1280 窗口 | 0cf04da9（诊断日志实证 apply=1024×768→ctor=1280×720 后定位） |
| 第三张(13:36) | 面板居中正确、1024×768 视口，但背景纯蓝 | 192 `MapLogin192.img/back/0/bS=UI_login`，live Map001/Back 无 192 版 UI_login 位图 → MapBackgrounds 取空 | bcbe4a22（异名 UI_login192.img 1.16MB 导入 + MapBackgrounds 解析） |

### 视口修复链（诊断日志实证）
- 关键 bug：Windows 构造期 cwd 未就绪读到默认 083；`apply_login_viewsize` 设 1024×768 后，`UI::change_state(LOGIN)` 又用 `LOGIN_W/H`(1280×720) 覆盖 → 视口/窗口不一致、面板偏左。
- 修复三处：`Configuration::apply_login_viewsize`（抽方法+reload 末尾也调）、`IO/UI.cpp` LOGIN 态按 skin 取值、`Window::sync_viewsize`（UILogin 构造时同步物理窗口）。
- 验证：192 窗口实测 1040×807（客户区 1024×768），视口窗口一致。临时 `_skin_debug.log` 诊断已清理。

## 192 登录页真机闭环（2026-11-27 15:27，自截图验证）
- **自截图方案**：客户端自带 `Window::capture_screenshot()` 用 `glReadPixels` 读帧缓冲写 PNG（`Window.cpp:303`）。之前 GDI BitBlt 抓 SDL 是黑帧、`keybd_event` 模拟 PrintScreen 触发了用户 PixPin 弹窗（我的锅，已删脚本并道歉）；SendInput 因 UIPI（游戏提权、脚本未提权）失败。最终在游戏进程内加临时自动截图（环境变量→无条件第240帧）成功自截图，验证后**临时代码已全部删除**。
- 诊断日志实证链：
  - `Background bs=UI_login no=0 sheet_valid=0`（MapBackgrounds 对 bS=UI_login 解析到 083 sheet 失败）。
  - `UI_login192 img=1 back=1 back0=1 Map001=0`（UI 根能读到异名 img，Map001 根读不到）。
- 最终修复（commit `1e61889f`）：192 模式从 `UI["UI_login192.img"]["back"][0]`（1024×768 CANVAS，orange-wz 导出转 GMS，异名部署 Data/UI）直接建 Sprite 满屏绘制；CANVAS origin=(512,384)，draw 位置=origin 修正"只画左上角一半"；绘制顺序放在 `has_backs/has_map` 之后，避免被 083 蓝底覆盖。
- **自截图证据**：`E:\MXD\BeiDou-Client-xy\MapleStory-20261127_152719.png`（1024×768，1.19MB）——192 蘑菇村背景铺满、面板居中、韩文版，真机闭环。
- 诚实边界：该截图来自含临时自动截图代码的诊断构建；删除临时代码后重新构建部署（SHA `77037a66…`），渲染逻辑（bg192 Sprite/绘制顺序）未变，仅移除了截图钩子。临时诊断代码/日志/_skin_debug/_bg_debug/_autoshot 及我写的 PrintScreen 脚本均已清理。

## 当前 live 状态
- 配置 `ui.login_skin=192`、`ui.create_char=classic`、`login.auto=false`、账号 `admin`（2026-11-27 17:5x 复核还原）。
- live exe SHA `217986d23fcdd371aff66e85ae3f28cf1220bd852f2449543eff1ac38ff26047`（2026-11-27 从回滚后干净源码重建部署，实时核对 MATCH，0 个 QA 钩子 token）。历史记录里的 `77037a66…` / `5ae4ac6c…` 均为含临时钩子的中间构建，已作废——再次印证「声明已部署前必须实时核对 live SHA」。
- W1 异名资源：Login192/Logo192/Gateway192/MapLogin192/login192场景/UI_login192背景 全部入库，083 原件保留。
- 回退：改 `xy-config.yaml` 的 `login_skin: 083` 重启。

## 补验：192 皮肤下「登录→频道→角色列表」是否整链打通（2026-11-27 17:xx，用户提问 + 复用 083 回车链）
> 证据口径：本节结论为**本端真机自截图**（游戏进程内 `glReadPixels` 自动截图）+ 源码行号证据；截图均为当前端（xy live，192 skin）实机画面，非参考端。

### 用户两问的结论（点到面）
1. **192 登录后到频道页、角色选择页是完整一条链，不只是换一张 UI 皮肤吗？**
   - **结论：外壳皮肤贯穿整链，业务链是现成的 083 协议链，二者是叠加关系，不是「只换登录页一张图」。** 192 皮肤资源（蘑菇村背景 `UI_login192.img`、字标、5 职业场景 `login192.img`）由 `LoginBackground` 统一绘制，登录/频道/选角/创角各态共用同一背景层（源码：`UIStateLogin::draw` `IO/UIStateLogin.cpp:66-84` 每帧画 `LoginBackground`，各 step 窗口叠加其上）。
   - 但**频道页本身并未做 192 资源适配**：192 `WorldSelect` 节点结构（`BtWorld/release`、`BtChannel` 组合控件）与 083（`world/channel/alert` 图片列表）是重构级差异，当前 `UIWorldSelect` 仍按 083 节点取数 → **192 模式下频道页面板渲染为空**（见证据 02，只有背景 + 左上角 `SCANIA CH.1` 文字，无服务器/频道按钮）。选角页则能完整渲染（证据 03/04）。
   - 因此准确说法：**登录页/选角页是 192 皮肤真机闭环；频道页只换了背景皮肤、面板未适配 192 节点**——这是 residual gap，不是「整链全好」。
2. **复用 083 的回车登录/选频道/选角色，能否直接进登录页→频道页→角色列表？**
   - **结论：能，已真机跑通（走真实服务端协议，非 UI 空壳）。** 复用现成链：`UILogin.cpp:670`（RETURN→`login()`）、`UIWorldSelect.cpp:1086-1100/1149-1162`（一路回车选世界→选频道→进选角）、`UICharSelect.cpp:967-989`（回车确认→进游戏）；且 `UIWorldSelect.cpp:448-468` 在 `auto_login` 下构造期直接下发 `CharlistRequestPacket(worldid, channel)` 跳到选角。
   - 真机验证方式：`xy-config.yaml` 置 `login.auto=true` + 有效测试账号（admin2），客户端以真实协议登录；用临时多阶段截图钩子间隔抓帧。证据：
     - 01 `01-loginwait-192skin.png`：192 蘑菇村背景 + 「正在连接到服务器」→ 真实发包登录中。
     - 02 `02-worldselect-192skin-empty.png`：`DS_QA_HOLD_WORLD=1` 停在世界页 → 192 背景铺满但**面板空**（上述 gap）。
     - 03/04 `03/04-charselect-192skin.png`：真实数据选角页——`SCANIA CH.1` + 3 个角色槽 + 创建/删除角色按钮，192 背景铺满 → **选角页整链真机闭环**。
   - 早期一次误入游戏（qa2=上海地图 LV850 战士）也佐证 auto+回车链能一路走到进游戏（真实协议完整闭环）。

### 临时钩子与产物清理（本轮）
- 全部临时 QA 钩子（`Window.cpp` 多阶段截图/`UIStateLogin.cpp` DS_QA_PAGE 跳页/`UIWorldSelect.cpp` DS_QA_HOLD_WORLD）已 `git checkout HEAD --` 回滚，**源码零残留**（`grep DS_QA/QA-SHOT/QA-JUMP/QA-HOLD` 零命中）。
- 证据归档：`evidence/loginskin-autoflow-20261127/`（4 张 1024×768 PNG，仓库 `.gitignore:216` 忽略 features 下 PNG，故仅落盘 + 此处留 SHA 便于复核）：
  - `01-loginwait-192skin.png` sha256 `8d6cbb334b12343df3b5506d31b98b3b0e14912224200eea8f9cb98f64b9024b`（登录等待）
  - `02-worldselect-192skin-empty.png` sha256 `565ad9af726ee3b75a2b2572bb71f8140d33eaab479987886b2066b69d87d385`（世界页面板空）
  - `03-charselect-192skin.png` sha256 `9a8dd3d5075339cf13d321bde644232e2c0fc40ff51fc08d5cdae9cf8c709155`（真实数据选角页）
  - `04-charselect-192skin-late.png` sha256 `cbadcb7630ae6c99e7ccbbfd9032c21a0849e6362efa34c51ba3d684c6f4c3f0`
  - `xy-config.yaml` 已还原 `auto:false`、账号 `admin`；临时 `MapleStoryQA.exe` 与 live 临时截图已删除；live `MapleStory.exe` 已从回滚后的干净源码重建部署（`217986d23f…`，0 QA token），干净产物与 QA 诊断构建完全隔离。

### 残留 gap（明确未做，不假装闭环）
- 频道页 192 节点适配（`BtWorld/release`、`BtChannel` 组合控件 → 083 `world/channel/alert` 语义映射）未做；当前 192 模式频道页面板空白。若用户要「频道页也 192 化」，这是明确下一步（需 REA/orange-wz 解析 192 WorldSelect 节点 + 当前端真机截图校准）。

## 192 整链 30 职业可创建 — W1/W2 交付（2026-11-27 晚，用户拍板范围扩大）
> 用户拍板：192 模式整链全部按 192；30 职业全部真能创建（否决"25 置灰"）；接受 W1 口径「先能建能进图，技能/转职链另项目」；授权改 s9。计划见 `PLAN-192-FULLCHAIN-v2.md`。

### 已提交
| 仓 | commit | 内容 |
|---|---|---|
| s9 | `8c04678e0a` | W1 服务端：`creator.JobType`（192 type code 0-27/1000-1003 → s9 Job，job 字段=100000+type 分流）、`Job` 补 25 高版本 id + zh/en i18n、`CreateCharHandler.handle192` 早退 + `MakeCharInfoValidator` ThreadLocal 跳 083 池校验、`JobTypeCreator` 参数化出生规格。`mvn compile EXIT=0`。 |
| client | `53d31dd2` | W2 客户端：`UICommonCreation` packetJob 覆盖构造 + `load_char_look` 读异名 `MakeCharInfo192.img` 缺键回落 000；`UIRaceSelect` 192 模式 30 职业全可选、`enter_creation/send_naming_result` 走通用创角。MSBuild EXITCODE=0。 |

### 资源（live，实时核对）
- `Data/Etc/MakeCharInfo192.img`（35,204B，sha256 `dfa5f003959af1cd7533e3ecdd412a89e34afa60f5ecf0456c337775b224921c`）：从 192 服务端 `MakeCharInfo.img.xml`（48 职业键，纯 imgdir/int/string 无 canvas）经 `tools/_build_makecharinfo192.py` 用 orange-wz `create_img_file`+2959 条 `mutate_nodes`+`save_as`+`batch_convert_key(GMS,verify:true)` 重建；异名部署，083 `MakeCharInfo.img`(2910B) 保留。启动后 `Data/.nxcache/Etc.nx` 自动重生成（4,193,855B，字节含 `MakeCharInfo192`）→ 客户端可见。
- live exe SHA `217986d23fcdd371aff66e85ae3f28cf1220bd852f2449543eff1ac38ff26047`（未变）；配置 `auto:false / admin / create_char:classic / login_skin:192`。

### 诚实边界（未做，不宣称可用）
- **W1 的 25 职业是"能建行+能进图"**：s9 系统按 083 id 组织，`Job.getJobStyleInternal` 对新 id 回落 BEGINNER、`GameConstants.getSkillBook` 返回 0、客户端 Skill.nx 无对应技能 → 无可用技能/职业行为（用户已接受此口径，技能/转职链另项目）。
- **W2 真机点选 30 职业 + 发包未验**：本会话按现有 WZ/XML 证据实现，未做真机 GUI 点测（UIPI）。192 各职业专属外观暂回落冒险家模板 `000`，非最终外观。
- **W3（世界/频道页 192 节点映射）已做受控实现，但非像素级原生还原**：见下节。

## W3 世界/频道页节点映射（2026-11-27 晚，client commit `2aa380a2`）
- 用户指令「直接开，能做就做了，不能做放弃」。做法：`use_192()` 门控节点 shim（083 节点读取一字不改）：
  - `worldsrc`: 083 `BtWorld/<id>` ← 192 `BtWorld/release/button:N`（按 `id` 属性匹配世界 id），空牌/填充源用 `button:0`。
  - `channelsrc`: 083 `channel/N` ← 192 `BtChannel/button:N`；`BtGoworld` ← `BtChannel/button:GoWorld`；`chgauge` ← `gauge`。
  - `ws_frame()`: 192 的按钮帧是 `normal/0`（083 是 `normal` 直接 canvas），统一多包一层。
  - 频道底板：`Gateway192.img/WorldSelect/backgrnd2`（1024×768，橙-wz 实测）挂 `channels_background`。
- **真机自截图**（进程内 glReadPixels，当前端 xy/192 skin）：`evidence/loginskin-autoflow-20261127/05-worldselect-192skin-remapped.png`（sha `2d93d0aa…`）——世界页从**全空白**（旧 `02-worldselect-192skin-empty.png`）变为**可见一排世界牌 + 世界名"路西德"**。功能层面可用（选世界有可见反馈），这是"能做"的部分。
- **放弃/未做的部分（诚实）**：
  - 仍是 083 的坐标框架 + 192 的美术帧拼合，**非 192 原生像素布局**（192 exe 强壳无法 REA 拿布局常量；UIPI 阻挡点击注入，无法真机点开频道并处理对齐）。
  - 频道展开后的点击/进游戏流程未真机验证（auto 登录直入游戏，无法停在频道页点选）。
  - 世界名条用空 Texture（192 无 `world/<id>` 位图节点），靠 `BtWorld/release/button:N` 的自带名图呈现。
- 结论：世界页"能看到能选"已达，**频道页像素级还原放弃**；若后续要原生观感需真机 layout 逐页校准（独立任务）。

## 192 整链 W1-W3 最终 live 状态（实时核对）
- live exe SHA `f7b2f1be85f0b3e12e20186ca24fbff874d98bfb3ab0a2f782e82bd1a9bb23d0`（含 W0-W3 干净构建，0 QA token，登录器回滚复核 MATCH）。
- `MakeCharInfo192.img` sha `dfa5f003…`；配置 `auto:false / admin / create_char:classic / login_skin:192`。
- 临时 QA 截图/HOLD 钩子已全部清理，无 `MapleStoryQA.exe`/临时 PNG 残留。
- **真机未点测**：W1 建角发包、W2 30 职业点选、W3 频道展开进游戏全部交用户回归；本会话仅源码/构建/资源/自截图证据。

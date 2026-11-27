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
- 配置 `ui.login_skin=192`、`ui.create_char=classic`。
- live exe SHA `77037a6639a96c0e`（干净最终构建，实时核对 MATCH）。
- W1 异名资源：Login192/Logo192/Gateway192/MapLogin192/login192场景/UI_login192背景 全部入库，083 原件保留。
- 回退：改 `xy-config.yaml` 的 `login_skin: 083` 重启。

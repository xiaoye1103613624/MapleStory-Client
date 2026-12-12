# 退出确认弹窗位置不对 — 只读地址级取证报告（cs-r309）

> 口径：只读取证，未改任何业务代码 / WZ / IMG / 配置。行号 = 当前工作树实时读取（2026-12-09）；地址 = Angel v83 IDA MCP 13338（Angel.i64，Hex-Rays 就绪）实时反编译。真机未点测。用户截图默认当前端，按"位置不对"理解。

## 一、当前端为什么不居中（行号级）

### 1.1 center_on_screen 本身数学正确
- `IO/UIElement.cpp:53-59` `UIElement::center_on_screen()`：取 `Constants::get_viewwidth()/get_viewheight()`，调 `HudLayout::center_on_screen(vieww,viewh,dimension)`。
- `Util/HudLayout.h:147-152`：`position = ((view_w - dim.x())/2, (view_h - dim.y())/2)`。
- `IO/UIElement.cpp:311` `sprite.draw(position, alpha)` / `:326` `button->draw(position)` —— position 确实作用到绘制，无"算了不用"问题。
- 背板 `IO/UITypes/UILoginNotice.cpp:265-270`：`dimension = bg_tex.get_dimensions()` = 362×219。
- **结论：给定任一视口，position 都落在"该视口"的几何中心。数学没错。**

### 1.2 UIQuitConfirm 构造与重锚链路
- 构造 `UILoginNotice.cpp:258-313`，末尾 `:312 center_on_screen()`。
- `draw()` `:315-322`（中文 Text 覆盖，`confirm_text.draw(position + text_pos)`）。
- `update_screen()` `:324-327`（入参 new_width/new_height 被忽略，直接重调 center_on_screen → **仍读 Constants 当前值**）。
- 创建点（emplace）：
  - `IO/UIStateGame.cpp:1117-1124` `UIStateGame::send_close()`：`has_quit_reward_dialog()` 为 false → `emplace<UIQuitConfirm>()`（游戏态 ESC/关闭路径）。
  - `IO/UIStateLogin.cpp:206-216` `UIStateLogin::send_close()`：非 logo/login/region active → `emplace<UIQuitConfirm>()`（登录态关闭路径）。
  - `IO/UITypes/UIMiscShells.cpp:6210-6218` `UIGameMenu::button_pressed(BT_QUIT)`：同样 gate → `emplace<UIQuitConfirm>()`。
  - `IO/UI.h:106-119` `UI::emplace<T>` → `state->post_add()`；`IO/UIStateLogin.cpp:252-282 post_add()` 不对新元素喂 update_screen。
  - **结论：UIQuitConfirm 的 position 完全由构造瞬间（:312）的 Constants 视口决定；之后只有视口变化帧才经 UIState::update 的 update_screen 重锚。**

### 1.3 根因：视口口径三处打架（行号级）
构造时 `center_on_screen` 读的 `Constants::get_viewwidth/height()` 在退出确认出现时可能不是实际渲染视口。存在三个互相覆盖的写入口径：

1. `Util/ResolutionTiers.h:29-31` `LOGIN_W=1280, LOGIN_H=720`（档位表 :51 亦含 1280×720）。
2. `IO/UI.cpp:112-128` `UI::change_state(LOGIN)`：
   - `:123-124` `if (LoginSkinAssets::use_192()) apply_viewsize(1024,768)`
   - `:126-127` else `apply_viewsize(LOGIN_W=1280, LOGIN_H=720)`
   - **`:121-122` 源码注释原文："必须经 LoginSkinAssets 判定，否则会把 Configuration::apply_login_viewsize 设好的 1024×768 覆盖回 1280×720（当前端截图面板偏左上的根因）。"** —— 当前端自己已把这行注释钉为根因线索。
3. `Configuration.cpp:611-624 apply_login_viewsize()`：`skin192 = get_login_skin()=="192"` → 1024×768，否则 `Setting<Width/Height>`（083 默认 1280×720）；`:448 load()` 里调用。
4. `IO/UITypes/UIQuit.cpp:192-198`（用户点"是"回登录时）：`skin192 = get_login_skin()=="192"` → set_viewwidth/height(1024,768) 或配置宽高。**注意这是 UIQuit（有 askReward 的退出窗），不是 UIQuitConfirm；二者同一进程共用 Constants。**
5. **`Util/LoginSkinAssets.cpp:17-21 use_192() 现恒返回 false`（注释"2026-12-08: 192登录全移除，恒false锁死083"）→ UI.cpp:123 恒走 else → 恒 apply_viewsize(1280,720)。**

**口径冲突点**：若配置文件 `ui.login_skin == "192"`，`Configuration::apply_login_viewsize`(:616-623) 设 1024×768，但 `UI::change_state(LOGIN)`(:123-127) 因 use_192() 恒 false 覆盖回 1280×720（或反过来在用户环境被 UIQuit.cpp:196 的 get_login_skin 再次设成 1024×768）。`center_on_screen` 按 Constants 当前值算，与实际窗口/截图视口不一致 → 弹窗中心偏移。

**量化示例**（背板 362×219）：
| Constants 视口（计算用） | 实际渲染视口 | 算得 position | 正确 position | 偏差 |
| --- | --- | --- | --- | --- |
| 1024×768 | 1280×720 | (331, 274) | (459, 250) | x -128（偏左）、y +24 |
| 1280×720 | 1024×768 | (459, 250) | (331, 274) | x +128（偏右）、y -24 |

用户报"偏在左上区域"与"Constants=1024×768 / 实际更大视口"这一档的 x 方向一致；y 方向是偏下 24px（感知上整体仍在左上象限）。**真机未验，不能断言是哪一档。**

### 1.4 其它 center_on_screen 调用点（同类排查）
`UILoginNotice.cpp:196,212`（UINotice/Confirm）、`:401,426,431`、`:522,527`、`:606,611`（其它 notice 类）同样模式——**同类问题可能波及所有登录 notice 弹窗**，不只退出确认。修一处要泛化。

## 二、原生位置（地址级，IDA 13338 / Angel.i64）

### 2.1 调用链（逐层反编译实证）
| 地址 | 函数 | 关键证据 |
| --- | --- | --- |
| `0x5FC272` | `sub_5FC272` | `:0x5FC299` `CLoginUtilDlg::YesNo(a1=53, a2=this+125)`；a1=53=text 帧号（与 WZ text/53"Are you sure you want to exit?"对齐） |
| `0x60EB58` | `CLoginUtilDlg::YesNo` | `:0x60F799` `Init(v12, 0, a1)`；`:0x60EC0C` `CFadeWnd::CreateFadeWnd(362, 219, bg, z=10, a6=1, a7=0)` |
| `0x60F799` | `CLoginUtilDlg::Init` | 只写 `*(this+55)=a2`、`*(this+56)=a3`（message/text 号），并调 `SetOption(...)`；**未写任何屏幕坐标字段** |
| `0x51F93D` | `CFadeWnd::SetOption` | 写 `+31/+32/+33`（fade 参数）、`+148/+156/+164`（POINT fade 色）、`+34/+35/+36`；**未写 +37/+38** |
| `0x51F9AD` | `CFadeWnd::CreateFadeWnd` | `:0x51F9FE` `CWnd::CreateWnd(nLeft=*(this+37), nTop=*(this+38), nWidth=362, nHeight=219, z=10, bScreenCoord=1, pData=a7=0, bSetFocus=0)` |
| `0x9DE4D2` | `CWnd::CreateWnd` | `:0x9DE515` 虚调 `(*(*this+8))(nLeft,nTop,nWidth,nHeight,...)` → 由 CWnd 派生类虚函数按 UIOrigin 定位；`+37/+38` 字段在 CWnd/CFadeWnd 构造路径中未见显式赋值，默认保持 0/基类态 |

### 2.2 原生位置结论
- 原生退出确认弹窗**不使用视口尺寸参与定位**：`YesNo` 只把背板 362×219 + UIOrigin(=0) 交给 `CreateFadeWnd`，`CreateFadeWnd` 用对象字段 `*(this+37)/(+38)`（构造默认值，调用链中未显式设居中坐标）作为 nLeft/nTop，再交 CWnd 虚定位。
- **IDA 可见路径中无 `get_viewwidth/get_viewheight` 类的 viewport-based center 计算。** 原生居中（参考端观感）来自 CWnd/UIOrigin 基类默认行为，不在 CLoginUtilDlg 层显式算 (view-dim)/2。
- **没有证据表明原生把弹窗固定在某个非零偏移坐标**；也**没有证据表明原生在 YesNo/Init/CreateFadeWnd 里显式做屏幕正中计算**。地址级能钉死的是：原生位置由 CWnd 对象态 + UIOrigin 决定，与当前端"按 Constants 视口算中心"是两套机制。

## 三、根因判定
**是 center_on_screen 的视口错，不是原生本来就不居中。** 证据：
1. center_on_screen 数学正确（HudLayout.h:147-152），position 生效（UIElement.cpp:311/326）。
2. 当前端 UI.cpp:121-122 源码注释自承"当前端截图面板偏左上的根因"= 视口口径打架。
3. use_192() 恒 false（LoginSkinAssets.cpp:20）与 Configuration/UIQuit.cpp 的 get_login_skin()=="192" 判定不一致 → Constants 视口与实际渲染视口可能错位。
4. 原生根本不走 viewport center 那套，不能拿"原生也不居中"当本端借口。

## 四、修复方案（行号级，未实施）
1. **统一视口单一真源**：让 UIQuitConfirm 创建/重锚所用的 Constants 视口 == 实际渲染视口。优先在 `IO/UI.cpp:118-128 change_state(LOGIN)` 与 `Configuration.cpp:611-624 apply_login_viewsize()` 之间只保留一个口径；鉴于 `LoginSkinAssets.cpp:20 use_192()` 已恒 false 锁死 083，应把 `UIQuit.cpp:196-198` 与 `Configuration.cpp:616` 的 `get_login_skin()=="192"` 分支一并清掉或统一走 use_192()，消除 1024×768 残留。
2. **update_screen 用入参而非全局**：`UILoginNotice.cpp:324-327` 忽略 new_width/new_height，改为 `position = HudLayout::center_on_screen(new_width, new_height, dimension)`（对齐 `UIElement.cpp:68` 的 LayoutPolicy::Center 范式），保证视口变化帧必按新尺寸重锚。
3. **创建时兜底重锚**：`UI::emplace<T>`（UI.h:106-119）post_add 后对新元素调一次 `update_screen(Constants::get_viewwidth(), get_viewheight())`，消除"构造瞬间视口已过期"的一帧错位。
4. **同类泛化**：UILoginNotice.cpp 其余 10+ 处 center_on_screen（:196/212/401/426/431/522/527/606/611）同模式，一并评估；避免只修退出确认、其它 notice 弹窗仍偏位。
5. **验证口径**：改后需真机在 083（1280×720）与配置残留 192（1024×768）两种情形下点测退出确认，量 position 是否 == ((vieww-362)/2,(viewh-219)/2)。

## 五、未验声明
- 真机未点测：未确认用户截图对应的确切视口值（1024×768 还是 1280×720），未确认是登录态还是游戏态弹窗。
- 原生 CWnd 虚定位函数 `(*(*this+8))`（vtable off_B3F028）内部是否含 UIOrigin 居中逻辑，本次未逐指令展开；地址级证据止于"位置来自对象字段 +37/+38 + UIOrigin，无视口尺寸参与"。
- 未改任何代码 / 资源 / 配置；以上修复方案均为候选，待 lead 决策与真机验收。

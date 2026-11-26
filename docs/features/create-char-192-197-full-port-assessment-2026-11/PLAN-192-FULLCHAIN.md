# 083 → 192 登录整链切换：一次性完整可执行 Plan（2026-11-27 启动）

> 依据：[FULL-CHAIN-192-ASSESSMENT.md](FULL-CHAIN-192-ASSESSMENT.md)（证据/可行性）。本 Plan 为用户"按推荐执行"后锁定版本。
> **目标**：`ui.login_skin=192` → 从登录到创角整条 UI 使用 192 原生资源与布局，启动视口 1024×768；`=083` → 完全保持现状（1280×720）。两套共存，可来回切。
> **诚实边界**：本会话无桌面控制工具，不能做真机 GUI 点测；逐页布局 PASS/FAIL 需用户当前端截图确认。源码/构建/资源层做到可验，未验项逐条标 ⏳。

## 0. 已锁定决策

| 项 | 决策 |
|---|---|
| 资源隔离 | **异名 img 共存**（受 nlnx 单组全局根约束，改用本仓库 HUD 已验证的异名 img 范式；两套资源同进程可切，不覆盖 083。见 §1.1 架构校正） |
| 分辨率 | 192 模式启动 **1024×768**；083 模式保持 **1280×720**（`Common/frame`：192=1×1@(512,384)，live=1280×720 canvas，orange-wz 实测） |
| 职业谱系 | 192 `order/192` **30 职业全显示**；5 个已闭环可选，其余 **25 个用 `buttonDisabled/<id>` 置灰**（不隐藏、不假开） |
| 192 独有面板（OTP/排队/跨服转区/ECard/Membership） | **置灰显示"暂未开放"**，与职业占位一致 |
| 协议 | 保持 083 服务端字段（`CharCreationPackets.h:38-60`），192 独有字段不下发 |
| 工期 | 数周级，分波次；每波独立构建+提交，不半途留残 |

## 1. 架构设计（关键工程决策）

### 1.1 共存实现：异名 img（架构校正 2026-11-27）
- **架构约束（证据）**：`nl::nx` 是第三方 nlnx 库的**单组全局根**——`includes/NoLifeNx/nlnx/nx.hpp:29-31` 只声明一套 `nl::nx::UI/Map/String/...`，`RootTable.cpp:34-67` 把这 28 个根写回该唯一组。因此**无法**新增 `nl::nx192::*` 第二命名空间；字面"双 namespace"不可行。
- **等价方案（本仓库已验证范式）**：HUD 多版本共存靠**异名 img**——`StatusBar.img`(083)/`StatusBar3.img`(modern)/`StatusBar2.img`(192)，由 `UiAssetResolve.cpp:47-117` 按主题选名（`UiThemeLayout.cpp:49-121`）。登录链照此办理：
  - 192 登录链资源以**异名节点**并入同一 live Data：`Login192.img`、`Gateway192.img`、`Logo192.img`、`Map001/Back/login192.img`（不覆盖 083 的 `Login.img` 等）。
  - 登录链 8 个 UI 类把硬编码 img 名改为按 `ui.login_skin` 选名：`"192" ? "Login192.img" : "Login.img"`（节点 Inside 名差异如 `Title_new` vs `Title` 走类内已有 fallback 分支，如 `UILogin.cpp:90-93`）。
  - 新增 `Util/LoginSkinAssets.h/.cpp` 门面：`ui_img("Login.img")` / `back_img("login.img")` 按皮肤返回异名，仅登录链 8 类接入；游戏内 HUD/战斗/协议零改。
  - **保持的能力（用户决策不变）**：两套资源同进程共存，`ui.login_skin=083|192` 切换，192 失效回落 083。
- 192 资源来源：`E:\MXD\...\Data\UI\UI_000..008.wz` 的 `Login.img`(21 节点)/`Logo.img`/`Gateway.img`(世界页)/`Map/Obj/login.img`(创角场景)，导出到 staging 后零 IV → GMS IV `batch_convert_key(verify:true)`，再以异名合入 live Data。
- `Map/Obj/login.img` 定位：`Obj_000..026.wz` 各 ~100MB，用 orange-wz `find_node` 逐包找（不要用字节明文搜，PKG1 加密）。

### 1.2 分辨率按模式
- 启动读 `ui.login_skin` → 设 `Constants::viewsize`（`Constants.h:34-41`）+ `window.width/height` 语义：
  - 192 → 1024×768（`ResolutionTiers.h:30-31` 的 `LOGIN_W/H` 改为按皮肤取值，或新增 `LOGIN192_W/H`）
  - 083 → 1280×720（现状）
- `LoginBackground.cpp:151-160` 的 frame 名匹配（frame1280/frame1024）随基准切。
- 视口切换只在启动/回登录时（`UI.cpp:105`、`UIStateLogin.cpp:128-152`），非运行时热切。

## 2. 波次分解（W0–W7，依赖顺序）

### W0 基础层（配置和门面，不动视觉）
1. `Configuration.h/.cpp` 新增 `LoginSkin : StringEntry("ui.login_skin","083")`（auto 别名 083）+ getter/setter + section 映射 + locale 注释。
2. `Util/Resource/*`：新增 `nl::nx192` 根组与 `ResourceService` 第二套装载（按 `ui.login_skin` 选 base）；`RootTable` 增加 192 变体；失败降级 083 并记日志。
3. 新增 `Util/LoginNodes.h/.cpp` 门面，仅登录链 8 类接入（先接入不改行为）。
4. `ResolutionTiers` + `Configuration` 启动视口按皮肤取值。
5. 验证：`ui.login_skin=083` 行为零回归；=192 且无 Data192 时安全降级 083 不崩；MSBuild EXIT=0。

### W1 资源层（192 登录链资源导入）
6. 192 `UI_000..008.wz` 里导出登录链所需 img 到 staging（零 IV）：`Login.img`、`Logo.img`、`Gateway.img`（世界页）、`Map/Obj/login.img`（创角场景，逐包定位）、`String.img` 相关段、依赖 `UIWindow*.img`。
7. 全量 `batch_convert_key(零IV→GMS, verify:true)` + SHA 指纹落 evidence。
8. 部署到 `Data192/`，`--resource-probe` 逐 img 验证 children 数 + 短启不崩（0xC0000374 门禁）。
9. 192 职业谱系：`order/192` 30 项完整写回（不用缩水版）；`button`/`buttonDisabled` 32 槽齐全；5 可选+25 置灰的判定表落配置。

### W2 登录页（UILogin + LoginBackground）
10. `UILogin.cpp:50-658` 按 192 节点重建：`Title_new` 替代 `Title`、新按钮/输入框坐标（1024×768 基准）、`OtpSet`/`2ndPasswordWarning` 置灰占位。
11. `LoginBackground.cpp:37-56,93-102,151-160`：相机 step 常量与 frame 名按 1024 基准重算。
12. 逐页截图对照 192 原生（用户当前端）→ Layout Contract PASS/FAIL。

### W3 世界/选角页（UIWorldSelect + UICharSelect）
13. `UIWorldSelect.cpp` 按 192 `Gateway.img/WorldSelect`（800×600+1024×768 双背景）重建；`waitingQueue`/`Burning`/`SoftKey` 置灰占位。
14. `UICharSelect.cpp` 按 192 `CharSelect`（683 CANVAS）重建；`WorldTransferInfo`/`EditCharList`/`characterCopy`/event 横幅置灰占位（s9 无字段）。
15. 保留 083 发包（`SelectCharPackets.h:25-124` 不动），PAGESIZE 按 192 选角页重设。

### W4 创角页（UIRaceSelect + UICommonCreation）
16. `UIRaceSelect`：走 `RaceSelect_new`，`SELECTED_LIST` 35→192；`order` 与 `button` 索引同源（根除"龙神弹双刀"）；30 职业全显示，5 可选+25 用 `buttonDisabled` 置灰。
17. `UICommonCreation`：192 `CustomizeChar` 场景背景（`Map/Obj/login.img`）导入后 `:228/242` 不再空节点；按 192 `charSet 201×320`/`avatarSel 160×17` 重排九行；空节点守护防闪退。
18. 发包仍走 `CharCreationPackets.h:38-60`（083 字段），job 0–4 映射不变。

### W5 独有面板置灰 & 文案
19. OTP/排队/跨服/ECard/Membership 统一"暂未开放"置灰渲染；locale 补 192 模式文案；`version.prefix` 等沿用。

### W6 验证门禁
20. 每波：MSBuild EXIT=0 + live SHA 实时核对 + 无 0xC0000374 + orange-wz probe。
21. 全链真机回归（用户）：登录→世界→选角→创角页1→页2→发包→进游戏，逐页当前端截图 PASS/FAIL。
22. 192 独有面板不得空白；25 置灰职业不得可点。

### W7 归档提交
23. 每波原子 commit；产物 `docs/features/create-char-192-197-full-port-assessment-2026-11/` 下 evidence/布局 JSON/回滚说明。

## 3. 爆炸半径与回滚
- 改动面：8 个 UI 类 + `Util/Resource/*` + `Configuration` + `ResolutionTiers` + `RootTable`；游戏内 HUD/战斗/协议零改。
- 回滚：`ui.login_skin=083` 即回现链路；Data192 独立目录不覆盖 live；每波 commit 可 revert。
- 风险最高：W1 资源导入（大包/跨 key）、W2-W4 坐标（需真机校准）。

## 4. 验收清单（用户执行，本会话未做）
- [ ] 192 模式启动 1024×768，登录页整屏 192 风格无错位
- [ ] 30 职业书架全显示，5 可选 / 25 置灰，点置灰无反应
- [ ] 创角页1 点龙神弹龙神确认（不再弹双刀）
- [ ] 页2 角色设置正常（有场景背景、九行对齐）
- [ ] 发包建角成功（DB 新角色 job 正确）、不闪退
- [ ] 192 独有一键置灰"暂未开放"，无空白
- [ ] 切回 083 完全恢复现状（1280×720 五卡页）

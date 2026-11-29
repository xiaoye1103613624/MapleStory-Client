# 键盘设定键帽 → 192 原生青绿套（只覆盖 live 已有键帽）· 2026-11-25

> 状态：**已部署 live（资源层）+ orange-wz 部署后重载 / resource-probe 已验；游戏内视觉点测未做**。未改源码/exe，未做 git commit。

## 0. 重要纠偏（2026-11-25 晚，用户指正）

第一版误把 **095 风格橙/肉色** 键帽当成了 192 原生色，来源是 `192\Data\UI\UI_004.wz → UIWindow2.img/KeyConfig/icon`。用户指出「橙色是 095 的，192 不是这个配色」。取证证实 192 客户端里有**两套**键帽：

| 192 内资源 | icon/2 配色 | SHA12 | 结论 |
|---|---|---|---|
| `UI_004.wz → UIWindow2.img/KeyConfig/icon` | 橙/肉色（095 风格） | `7131461b33e4` | ❌ 第一版误用 |
| `UI_002.wz → StatusBar3.img/KeyConfig/icon` | **青绿/灰/黄混色（192 原生）** | `afc6691a2dd8` | ✅ 正确来源 |

见 [version-colors.png](evidence/version-forensics/version-colors.png)、[green-montage.png](evidence/green-probe/green-montage.png)。

**第一版橙色部署已回滚**（live 恢复 `ab80d0bd…`），随后按青绿套重做并部署。**当前 live 是青绿版**（`c859e3ee…`）。

## 1. 需求与范围（用户拍板）

- 原话：「把键盘设定里的按键的图标换成192的，包含右小角快捷键中的；就是肉色的图标，不是底图」；后经用户确认：192 的配色是 **StatusBar3.img 那套青绿混色**（非橙色）。
- 「肉色图标 = `KeyConfig/icon/*` 键帽美术；底图 `backgrnd*` 不动；字形 `key/*`、按钮、坐标一律不动」。
- 用户拍板：**只覆盖 live 已有的键帽节点，不新增 192 独有索引**。

## 2. 证据链

| 项 | 结论 | 依据 |
|---|---|---|
| 两套配色辨析 | 192 有橙（UIWindow2）与青绿（StatusBar3）两套，用户确认要青绿 | `evidence/version-forensics/version-colors.png` |
| 键盘窗读取路径 | 主题 `classic`（live `Settings:174`）→ `StatusBar.img` 无 KeyConfig → `UiAssetResolve::window()` 回落 `UIWindow.img/KeyConfig`；`UIWindow2.img` 顶层无 KeyConfig | `Util/UiAssetResolve.cpp:45-58`；`IO/UITypes/UIKeyConfig.cpp:75-88`；orange-wz list |
| 右下角快捷键读取路径 | 共用 `UIWindow.img/KeyConfig/icon`（`refresh_classic_qs_icons` / `refresh_qs_icons`） | `IO/UITypes/UIStatusBar.cpp:2461-2470,2630-2637,2886-2890` |
| 为何改 UIWindow.img | live 的 `StatusBar3.img/KeyConfig/icon` 本就等于 192 青绿套（逐字节相同），但键盘窗/快捷键在 classic 主题下读的是 `UIWindow.img/KeyConfig/icon`（紫红套），故把青绿位图覆盖过去 | 前文相同 SHA 证据；`tools/_keycap_color_probe.py` |
| 192 青绿源 | `E:\MXD\【2023.8.8…192整合版\…\冒险岛online192\Data\UI\UI_002.wz → StatusBar3.img/KeyConfig/icon`（零 IV `AAAAAA==`，128B key） | orange-wz `get_node_tree_json` |
| 节点对应 | 192 StatusBar3 icon 69 节点；与 live UIWindow icon 40 节点**全集交集**；其中 33 个位图不同需替换，7 个（100-106）两端 SHA 本就相同 | [green-scan.json](evidence/green-probe/green-scan.json) |

## 3. 实施（最终：33 替换 / 7 本就相同）

- 替换 33 个：`icon/0–27, 50–54`（192 StatusBar3 青绿位图 → live UIWindow 对应节点）。
- 保持 7 个：`icon/100–106`（两端 SHA 本就一致，是同一批猫脸表情图）。
- 手法：orange-wz `mutate_nodes(set_png)` 在内存 live GMS 根写入 → `save_as` 到异路径 staging（`tools/_keycap_green_stage/UIWindow.img`）→ 校验 → 原子替换回 live。无跨 IV 容器复制。
- **跨端密钥**：源 192 零 IV `AAAAAA==`，目标 live GMS IV `TSPHKw==`，两者都用 128B `tools/_gms_key_128.b64`；因是逐节点 PNG 写入目标根，不涉及 `batch_convert_key`（避免源侧加密残留）。
- 校验：33 节点 SHA == 192 StatusBar3；7 节点 + 底图/字形/按钮 == live 原样；子树 500 节点无增删（0 mismatch）。
- 部署：
  - 改前备份：`E:\MXD\BeiDou-Client-xy\Data\UI\UIWindow.img.bak-keycap40-20261125-182353`（原始 `ab80d0bd…`，橙色第一版也回滚到此）。
  - live 现 SHA：`c859e3eed323f6b19122c21214973d02511df9cecad949cc028ba02b555714b4`。
  - 只动 `Data/UI/UIWindow.img`；源码/exe/服务端/其它 IMG 未改。

## 4. 验证（逐条，区分证据级别）

1. **orange-wz 部署后磁盘重载**：33 青绿节点 == 192 StatusBar3、7 节点保持、底图 SHA `f28819c64315c2ae` 不变 → **PASS（资源层实证）**。
2. **`--resource-probe`**（22:15 fresh log）：`ui root children 38 (root bound)`、`UIWindow[KeyConfig] : UIWindow2=no UIWindow=yes backgrnd=yes children=12`、`[UIWindow.img] children=117`；fresh runtime dump 中 `KeyConfig/icon` 40 子节点 → **PASS（运行时解析实证）**。
3. **短启**：本机有另一会话 PID 107852 正在运行客户端（1.1GB 工作集，exe 忙碌），本机无法再起第二个实例（`Device or resource busy`）。→ **BLOCKED（环境占用，非资源问题）**。资源层与 probe 已通过，客户端稍后由你目视确认。
4. **游戏内视觉点测（键盘设定窗 & 右下角快捷键实际变青绿）**：**未做**，不采信任何截图，需你在游戏内确认 → **NOT DONE**。

## 5. 回滚

```bash
cp "E:\MXD\BeiDou-Client-xy\Data\UI\UIWindow.img.bak-keycap40-20261125-182353" \
   "E:\MXD\BeiDou-Client-xy\Data\UI\UIWindow.img"
```
回滚后 SHA 回到 `ab80d0bd…`，客户端需重启重新载入资源。

## 6. 产物索引

- `evidence/version-forensics/version-colors.png` — 橙 vs 青绿两套配色辨析。
- `evidence/green-probe/green-scan.json`、`green-montage.png`、`192sb3_icon*.png` — 青绿源取证。
- `evidence/green-scope.json` — 33 replace / 7 same 清单。
- `evidence/resource-probe.log`、`UIWindow.img_runtime.json` — 运行时证据。
- `evidence/cover40-plan.json`、`degenerate-scan.json`、`final-scope.json`、`verify40.json`、`samples-40/` — 第一版（橙色，已废弃回滚）的取证留存，仅作纠错链。
- `tools/_keycap_*` 系列脚本 — 解析/构建/校验脚本。

## 7. 边界与声明

- 本轮未改源码、未编译、未发包、未做游戏内视觉点测；PASS 项均为资源层/运行时解析证据。
- 192 的 `StatusBar3.img/KeyConfig` 与 live 本就字节相同，未对其改动；换配色是通过覆盖 `UIWindow.img/KeyConfig/icon` 实现。

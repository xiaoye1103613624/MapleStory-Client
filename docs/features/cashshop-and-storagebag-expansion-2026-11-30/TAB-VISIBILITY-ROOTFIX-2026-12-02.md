# 扩展背包分类 tab 不可见——根因修复（2026-12-02）

## 一、根因（7 轮返工真根因）

`IO/UITypes/UIBagWindow.cpp` 用 `nl::nx::UI["Item"]` 取资源根节点，缺少 `.img` 后缀。
`UI.nx` 顶层节点均为 `UIWindow.img` / `UIWindow2.img` 这类带后缀名，裸 `Item` 节点恒空
→ `New["Tab0"/"Tab1"][k]`、`Tab["disabled"/"enabled"][k]` 全取不到真像素
→ tab 底板退化为无贴图 AreaButton、文字贴图全空 → tab 不可见。

原生范本对照（GBK 源，经 Python gbk 解码取证）：
- `IO/UITypes/UIItemInventory.cpp:74` `#include "../../Util/UiAssetResolve.h"`
- `IO/UITypes/UIItemInventory.cpp:187` `nl::node Item = UiAssetResolve::window("Item");`
- `Util/UiAssetResolve.cpp:45-58` `window()` = `UIWindow2.img[name]` 优先 / `UIWindow.img[name]` 兜底。

原代码同一错误共 2 处：背景 fallback（原 :93）与 tab 根（原 :107）；
唯 `:95` `nl::nx::UI["UIWindow.img"]["Item"]["backgrnd"]` 写法正确，所以背景能显示、tab 不能——这正是「背景显示但 tab 不可见」的分叉点。

## 二、修复（file:line，改后行号）

| 位置 | 改动 |
| --- | --- |
| `UIBagWindow.cpp:5` | 新增 `#include "../../Util/UiAssetResolve.h"`（对齐原生 :74） |
| `UIBagWindow.cpp:95` | 背景 fallback `nl::nx::UI["Item"]` → `UiAssetResolve::window("Item")`；`:97` 正确 fallback 保留不动 |
| `UIBagWindow.cpp:112` | tab 根同上改动（对齐原生 :187）；`:113-116` New/Tab 下游分支不变 |

零回归约束遵守：分类语义（KINDS=5，本端装备/消耗/设置/其他/特殊，用户明确要与角色背包同款分支）、
交互逻辑（:859-885 tab 切换已实装）、协议（BagWindowPacket 未动）全部未修改；未 git commit / 未部署 / 未碰 ItemParser / 服务端。

## 三、验证证据（证据驱动 / 行号级）

### 3.1 tab 节点真像素（orange-wz 端点在但 MCP 本会话未注册，按 AGENTS §2 回退 `_wz.py` + 65536B key）

orange-wz `http://127.0.0.1:10012/mcp` HTTP 400（GET 空 body 正常，服务在）；
工具清单无 `mcp__orange_wz__*`，`ops_discover_tools` 未匹配到可用能力 → 用项目自带
`tools/_wz.py <img> <node> <depth>` 解析 live `E:/MXD/BeiDou-Client-xy/Data/UI/`：

| 节点路径 | UIWindow.img | UIWindow2.img |
| --- | --- | --- |
| Item/New/Tab0/0..4 | bitmap 34x18 ×5 | bitmap 34x18 ×5 |
| Item/New/Tab1/0..4 | bitmap 34x19 ×5 | bitmap 34x19 ×5 |
| Item/Tab/disabled/0..4 | bitmap 26x14~27x14 ×5 | bitmap 26x14~27x14 ×5 |
| Item/Tab/enabled/0..4 | bitmap 27x15~27x16 ×5 | bitmap 27x15~27x16 ×5 |

导出实测：`python tools/_wz.py ".../UIWindow.img" "Item/New/Tab0/0" 2 _xy_test_temp/tab0-0.png`
→ `wrote ... 34x18`，PNG 208 字节落在 `_xy_test_temp/tab0-0.png`。

### 3.2 编译零 error C

`cmd.exe /c "E:\project\MapleStory-Client\build-eight-issues-20261129.bat"`（独立 OutDir/IntDir/log）
→ `EXITCODE=0`，`build-eight-issues-20261129\MapleStory.exe` 生成。
`build_eight_issues_20261129.log:3883` `UIBagWindow.cpp` 编译、:7045 obj 生成；
全 log `grep -c -E "error C[0-9]+|fatal error"` = **0**；UIBagWindow 关联 error 行 = 0。
（编译期仅有既存 warning C4005/C4505/C4456/LNK4098，与本次修改无关。）

## 四、用户 4 症状的因果链（同源，无独立根因）

```
资源根错 → tab 底板/文字空 → tab 不可见 → 点不到 tab
  → kind 卡 0（UIBagWindow.h:231 默认 kind=0，仅 BT_TAB0..4 会改，cpp:859-878）
  → 卷轴在消耗分类 kind=1 却看不到（cpp:299 items[kind] 过滤）
  → 拿不出放不进（cpp:287/724/747 withdraw/deposit 均带 kind）
  → 槽位数量看不出（cpp:410 items[kind].size()/slot_limit 按 kind）
```
卷轴数量 0 的显示分支已独立实现（cpp:319-336：kind==0 传 -1 不画数量，其它 kind 传真实 quantity），
随 kind 解除自动生效，无需另改。无其它独立根因需要修。

## 五、未做到项 / 风险声明

- **真机未验**：未部署、未真机点测（按本轮约束）。源码与资源验证闭环，不等于真机观感已确认。
- orange-wz MCP 工具本会话不可用，按 AGENTS §2 回退 `_wz.py`（已记录端点状态与回退理由）。
- 构建输出在独立 `build-eight-issues-20261129` 目录，未覆盖 live 客户端。

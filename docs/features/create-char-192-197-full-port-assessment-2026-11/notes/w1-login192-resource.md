# W1 — 192 Login.img 异名资源入库（2026-11-27）

> 证据：orange-wz MCP 只读导出/转 key/probe；live 文件落盘 + SHA。**未做真机 GUI 点测**。

## 已完成
- 从 192 `UI_001.wz/Login.img`（21 顶层节点）整体导出为独立零 IV img `Login192.src.img`（84,267,229 B）。
- `batch_convert_key(192零IV AAAAAA== → GMS TSPHKw==, verify:true)` 通过，fingerprint `48e1bc873208765c294831306c1569544c993ed9d71be847034f6b7e6ad9fbf8`。
- 以**异名** `Login192.img` 部署到 live `Data/UI/`（不覆盖 083 的 `Login.img`），SHA `dcb4bcfe991b7c73c15b8a02405be6921b72c803324ebd641c14deadaac723d6`（实时核对 MATCH）。
- orange-wz GMS key 复查 live `Login192.img`：RaceSelect_new 31 / CustomizeChar 32 / Title_new 15 / CharSelect 63 / WorldSelect 12 节点，解析正常。

## 意义与边界
- 这是完整 192 登录链（登录→世界→选角→创角）**同名节点全集**的异名副本，为 `ui.login_skin=192` 提供资源基础。
- 仍是**资源层**：`Util/LoginSkinAssets` 门面已能 `ui_node("Login.img")→Login192.img`（W0），但**8 个登录 UI 类尚未接入门面**（W2-W4），且 `ui.login_skin` 未切 192。故当前 live 仍走 083 链路，不受影响。
- 未导入：`Logo.img`（Wizet 动画，UI_001.wz）、`Gateway.img`（世界页另一半，UI_000.wz）、`Map/Obj/login.img`（创角场景，Obj_000..026.wz 逐包定位）。这些是 W1 后续。

## 回滚
- 删除 live `Data/UI/Login192.img` 即可；083 `Login.img` 从未改动。

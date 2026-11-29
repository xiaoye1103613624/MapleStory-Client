# 域6 地图/物理/天气/相机 · 四源审计（2026-11-24）

> agent audit-map 只读审计；三端 IDA HTTP 直连 health=ok hexrays=true。逐条 file:line，未编译未真机。注意：map-angel-calibration README §1.1「13339=Angel」是过期口径，以 health 实测为准（13337=Angel v83）。

## closed（勿重报）

| 项 | 结论 | 三端 IDA 证据 |
|---|---|---|
| A8 物理常量 | 保持当前端 Journey 原值（`Physics.cpp:22-28`），MINMS-RECALIBRATION 站得住 | Angel `CWvsPhysicalSpace2D::ctor@0xa43433`+`Load@0xa43e7b` 从 IWzProperty 逐字段读 19 double；095 ctor@0xa173e0 同（`get_double` 铁证）；192 ctor@0x1b9f430+Box2D。三端均 WZ 数据驱动，无 0.3/0.055/0.15 官方字面量；MinMS 注释自承调校 |
| 相机 tremble | 已闭环无漂移（`Camera.cpp:35-49/91-113/140-158`，`Stage.cpp:218` clear） | 083 `Effect_Tremble@0x43da05`（force×reduction 指数衰减）、095 @0x439a70（DOUBLE_0_85/0_92 具名）、192 多层 origin 状态机；架构分列功能等价。当前线性收敛已解决主问题，不需改。附带：Camera.cpp:98 注释引"MinMS 0.85/0.92"真源是 095@0x439a70，标注不精确但值对 |
| FootholdTree::limit_horizontal | Wave2 已修飞行怪豁免 | MinMS FootholdTree.cpp:235 对齐 |

## 版本分叉（记录，非本端缺陷）

### 动态 foothold（P1 能力缺口，但 083 权威无）
- 当前端 `FootholdTree.h:38-98` 静态 unordered_map，无 SN/state/网络接口。
- 三端：083 无动态台符号（只 CStaticFoothold + GetFootholdAbove@0xa4549d 等）；095 `CField_DynamicFoothold::Init@0x551050` + `OnFootHoldInfo@0x53a810`（Decode4 count + name/state/SN 列表 → FootHoldStateChange@0x620240 + FootHoldMove@0x620020）；192 同族 + Boss 同步 + 钩爪链。
- 判定：083 权威无动态台→当前端不算缺；095/192 属版本分叉。
- 修复前置 unresolved：s9 是否有 foothold 动态同步 s2c opcode 未核；若 s9 无此包则不发明能力。

### 天气层（P2 只记录，用户已拍板自研）
- 当前端 `Weather/` 18 文件自研（服务端时钟/调色板 + 多分层渲染，`Stage.cpp:240-293`）；三端 WZ 驱动的短生命周期 TransientLayer（083 `CMapLoadable::TransientLayer_Weather@0x63fe57`、095 @0x6177c0 签名 `sPath/nType/nDirection/nSpeed`纯客户端本地）。
- 差异：三端 nDirection/nSpeed 是 WZ 静态配置，本端 WeatherWind 是服务端 sky_token 主导阵风；三端瞬时层随图加载生成/清除，本端跨图 keep_weather 保留（`Stage.cpp:157`）。功能等价方向不同，不变更。

## unresolved
1. s9 是否有 foothold 动态同步 s2c opcode（能否修的前置）。
2. TransientLayer_Weather 三端大函数逐帧粒子行为未穷尽（签名+调用族已钉死，不影响语义结论）。
3. 083 reduction 常量 dbl_AF1210/dbl_AF1208 实际数值未读（095 DOUBLE_0_85/0_92 已给同族精确值，结论不依赖）。

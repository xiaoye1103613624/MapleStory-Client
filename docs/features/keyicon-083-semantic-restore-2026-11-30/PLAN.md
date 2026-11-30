# 083 按键图标语义错配 — 恢复原生图标（不改代码/不移植功能）（2026-11-30）

> 状态：**Plan 阶段，待用户确认；未改任何资源/代码；真机未验。**
> 触发：用户报"083 按键设置图标被换成高版本，B 键图标写商城但打开怪物手册；是否功能丢失/高版本按键是否该连带移植"。
> 证据：git + orange-wz MCP 画面判读 + 083 live 备份 + MinMS 源码三方互证（子代理 keyicon-native-audit）。

---

## 0. 结论先行（逐条回答用户）

1. **功能丢失了吗？——没有。** B 键→MONSTERCOLLECTION→怪物手册链路完整（UIKeyConfig.h:181-182/236、UIStateGame.cpp:724-728）；商城是 CASHSHOP→EnterCashShopPacket（UIStateGame.cpp:719-723，绑 ` 键 UIKeyConfig.h:151）。UIStateGame 39 个 case 覆盖所有 083 功能按键，无缺失。
2. **高版本多出的按键图标功能要移植吗？——不需要。** 逐格核对：icon/23"向联盟"对应 ALLIANCECHAT（UIStateGame.cpp:681 有 case）、icon/25"冒险岛联盟"对应 MANAGELEGION(:477)/MEDAL、icon/26"勋章"对应 MEDAL(:801)/MEDALS——**本仓都有对应功能**，没有"图标有但无 action"的高版本按键。
3. **图标该换回 083 吗？——该。** 这是纯资源错配：11-25 提交 `8a44f62d` 把 live KeyConfig/icon 换成 192 青绿套（33 格），只换美术、没动源码 `bind_icon(MONSTERCOLLECTION,22)`/`bind_icon(CASHSHOP,23)`（UIKeyConfig.cpp:611-612）依赖的 icon[22]=手册、icon[23]=商城 语义 → 前提被摧毁。

---

## 1. 错配证据（三方互证）

| 图标格 | 083 原生（.bak + MinMS） | 当前 live（192 换装后） | 绑定功能（UIKeyConfig.cpp:611-612） | 结果 |
|---|---|---|---|---|
| icon/22 | 怪物手册（MinMS MONSTERBOOK=22） | **商城** | MONSTERCOLLECTION（手册） | ❌ 写商城开手册 |
| icon/23 | 商城（MinMS CASHSHOP=23） | **向联盟** | CASHSHOP（商城） | ❌ 写向联盟开商城 |
| icon/17/18/24/25/26 | 家族/向家族/对联联盟/寻找组队/学院 | 家族/向家族/寻找组队/冒险岛联盟/勋章 | 各 action | 语义漂移（本仓功能都在，仅图标文字不符） |

- orange-wz 实查（127.0.0.1:10012，128B key tools/_gms_key_128.b64，IV TSPHKw==）：live icon/22=商城(32x32 ARGB4444,508B)、icon/23=向联盟(873B)；083 备份 icon/22=怪物手册(838B)、icon/23=商城(725B)（ARGB8888）。PNG 已导出、modlens/read_image 目视判读。
- live 资源：UIWindow.img/KeyConfig/icon（theme=classic → status_bar_root→UIWindow.img，UiAssetResolve.cpp:170-184）；实时 SHA `c859e3ee…5714b4`（未变）。
- 083 备份：`Data/UI/UIWindow.img.bak-keycap40-20261125-182353`（11MB，SHA ab80d0bd…）。

---

## 2. 修复方案（用户倾向：只替换相同功能的图标，保留 192 青绿配色）

### 方案 A（推荐，最小改动）
只把 live `UIWindow.img/KeyConfig/icon/22` 换回 083"怪物手册"、`icon/23` 换回 083"商城"，**其余 31 格 192 青绿美术不动**。
- 走 orange-wz 安全流：关闭客户端 → 复制 live UIWindow.img 到 staging → `load_files(staging, exclusive:false)` → `copy_paste_nodes`（从 083 备份 copy icon/22、icon/23 的 canvas）或 `mutate_nodes(set_png)` → `save_as` 到**异于 loaded 根**的 staging 输出 → `unload_all` → 原子替换回 live。
- **密钥门禁**：083 备份与 live 同为 GMS 数据源（IV TSPHKw==、128B key），若两源 key 规格不同必须 `batch_convert_key(verify:true)`，禁止裸拷（AGENTS.md §3.1）。icon 位图跨源复制需确认 key 一致，否则按转换流水线。
- 保留 192 青绿配色：只换"语义图案"两格，配色风格仍是 192 套。

### 方案 B（备选，简单但丢弃 192 配色）
整包回滚 UIWindow.img 到 083 备份。丢弃 192 青绿键帽美术，用户明确"只替换相同功能图标"倾向 A，不推荐。

### 方案 C（不推荐）
改源码 `bind_icon` 下标去适配 192 图标（如 MONSTERCOLLECTION→23）。会再与服务端 action/wire 语义打架（39e0eabf 修的就是这个），牵一发动全身。

---

## 3. 验证门禁
- 改前：orange-wz 对 staging 图标位图 `verify`/抽样，确认 icon/22=手册、icon/23=商城。
- 原子替换后：live UIWindow.img SHA 变化、 Sakura 备份留存；启动客户端不崩（0xc0000374 是跨 key 裸拷典型症状，若出现立即回滚备份）。
- 真机：按键设置窗 B 键图标=怪物手册、打开仍是怪物手册；商城键图标=商城、打开商城；其余键帽青绿配色保留。
- 核对 live exe SHA（登录器回滚防御）。

## 4. 用户追问"只有这一个按键被替换错？还有没有多移植的功能按键？"——全量核对（2026-11-30 16:20）

子代理 keyicon-full-scan 逐格导出 66 张 PNG（live + 083 备份各 33 格）+ read_image 目视判读 + 两轮放大交叉验证（vision 限流后按预案改本地判读），结论：**不是只有 22/23 一格错配。**

### 4.1 关键结构性更正（推翻我上面"只有 22/23 错配"的判断）
- `UIKeyConfig.cpp:564-602` `load_actions()` 对**每个** `icon[i]` 都绑 `KeyAction(i)`（actionbyid=static_cast，KeyAction.h:107-110）——33 格全是功能图标，**没有一格是字母键帽**。
- 22/23 只是额外多了 `bind_icon` 特例（:611-612）覆盖绑定。**所以任何一格 192 图标语义 ≠ 083 语义都是错配**，不止 B 键。

### 4.2 全量错配清单（8 格功能错配 + 1 格功能缺失；22 是刻意兼容映射）

| 下标 | 本端 action | 083 语义 | live(192) 语义 | 判定 |
|---|---|---|---|---|
| 16 | TOGGLECHAT | 对话板 | 聊天+ | 功能微变 |
| 20 | NOTIFIER | 讯息 | 提示 | 错配①（NOTIFIER 死键，服务端无后端，刻意灭活 :501-509） |
| 21 | MAPLENEWS | 对夫妻说 | 冒险岛消息 | 错配②（MAPLENEWS 无 case，TOSPOUSE 有 case:689） |
| **22** | CASHSHOP→bind MONSTERCOLLECTION | 怪物手册 | 商城 | **刻意兼容映射**（bind_icon 项目自洽，非 bug；但图标画面是商城、开手册，用户观感错） |
| 23 | ALLIANCECHAT→bind CASHSHOP | 商城 | 向联盟 | 错配③（点了商城却显示向联盟） |
| 24 | 无对应（PARTYSEARCH 概念） | 对联盟说 | 寻找组队 | 错配④（本端该 action 不存在，图标多余） |
| 25 | MANAGELEGION | 寻找组队 | 冒险岛联盟 | 错配⑤（v83 PARTYSEARCH 语义 vs 192 联盟） |
| 26 | MEDALS | 学院 | 勋章 | 错配⑥（MEDALS 家族窗却画勋章） |
| 27 | MEDAL | 勋章 | 怪物首领 | 错配⑦（勋章窗却画 BossParty） |
| **54** | INTERACT_HARVEST | NPC对话 | 互动采集 | **错配⑧+功能缺失**（UIStateGame.cpp 全文无 INTERACT_HARVEST case，图标绑了按键无响应） |

- 纯措辞同义（不算错配）：2/5/6/9/10/12/13/14/18（能力值/世界地图/按键设定等 192 新版术语，功能一致）。
- 语义一致：0/1/3/4/7/8/11/15/17/19/50/51/52/53。

### 4.3 "多移植功能按键"结论
- **live 未引入 083 完全没有的全新功能**——问题是 192 新版图标语义（冒险岛消息/联盟/勋章/怪物首领/聊天+/互动采集）覆盖了 083 v83 旧功能槽位。
- 图标有但功能缺失的格子：**idx54 INTERACT_HARVEST**（采集图标绑了但无 case，按键无响应）；idx21 MAPLENEWS（无 case，TOSPOUSE 有 case 但图标画的是冒险岛消息）。这与"要连带移植高版本功能"不同——本端缺的是 v83 旧功能对应的正确图标，不是缺新功能。

### 4.4 修复范围建议（扩大，待用户拍板）
用户原诉求"只替换相同功能的图标"在查全后应升级为：**把 33 格 192 青绿图标中语义错位的格子换回 083 语义位图（保留 192 青绿配色不可能——因为语义图案和配色在同一张位图里，换回 083 位图即换回 083 配色）**。
- **选项 A'（查全后推荐）**：整包回滚 `UIWindow.img` 到 083 备份（`ab80d0bd`）——一次性消除全部 8 格错配 + 1 格功能缺失观感，代价是丢掉 192 青绿配色（回到换装前的紫红/肉色套）。
- **选项 B'**：只换回语义错配的 9 格（20/21/22/23/24/25/26/27/54）到 083 位图，其余 24 格保留 192 青绿；**缺陷**：这 9 格会变回 083 配色、与周围 192 青绿混搭（视觉不统一），但功能语义全对。
- **选项 C'**：改源码 KeyAction 绑定去适配 192 图标语义（如 NOTIFIER→提示、MEDAL→怪物首领）——牵扯 wire/server 语义、且 idx54 INTERACT_HARVEST 本端无功能仍无法解决，**不推荐**。

### 4.5 待用户确认（更新）
1. 范围：A' 整包回滚（配色也回退、功能语义全对）vs B' 只换 9 格错配（配色混搭、功能语义全对）？
2. idx54 INTERACT_HARVEST 功能缺失：是否要顺带在 UIStateGame.cpp 补 case（这是"连带移植高版本功能"的唯一实质项，但 v83 本身无此功能，需用户裁决要不要 192 的采集功能）？
3. 是否授权 orange-wz 改 live 资源 + 原子替换？

> 确认前不动 live 资源。8 格错配 + 1 格功能缺失为 PNG 画面判读 + 源码级证据；真机效果未验。

---

## 5. 用户拍板执行（2026-11-30 16:35）

用户定：**方案 B'**（只换 9 格错配回 083 语义，24 格保留 192 青绿）+ **采集功能可移植** + 追加调研"高版本 V核心/5-6转是否按键开启、有无移植功能缺按键"。

### 5.1 B' 已执行（资源层完成，真机待验）
- 脚本 `tools/_keycap_restore_083_semantic.py`：从子代理已导出的 083 PNG（`_tmp_owz/png/v83_{20,21,22,23,24,25,26,27,54}.png`）→ `mutate_nodes(set_png, pngFormat=ARGB8888 按源格式)` → `save_as` staging 异路径 → **9 格逐格 SHA 校验全 OK** → `unload_all` → 原子替换回 live。
- live UIWindow.img SHA `c859e3ee…` → `7e672e1a5e228e21ae566869538a5a8fd7892309bd633e0db7ecfffab07fb2b9`；备份 `UIWindow.img.bak-before-083restore-20261130`（c859e3ee）。
- **本端解析验证 PASS**：`--resource-probe` 生成 `UIWindow.img_runtime.json`（1.4MB 完整），KeyConfig/icon 40 子节点全在，9 格均 32x32 bitmap，无解析崩溃。诚实标注：probe 日志缺 "probe result: OK" 结束行、AV 日志有退出期 Configuration 析构栈——**资源解析本身完整（runtime dump 为证），但真机启动不崩仍需用户确认**。
- 9 格恢复 083 语义：20 讯息/21 对夫妻说/22 怪物手册/23 商城/24 对联盟说/25 寻找组队/26 学院/27 勋章/54 NPC对话；其余 24 格 192 青绿保留。

### 5.2 采集功能移植（用户同意）—— 阻塞，不盲加
子代理 highver-key-features 实测：**s9 服务端无采集 opcode/handler**（RecvOpcode 仅 ITEM_PICKUP/PLAYER_INTERACTION，全 handlers grep gather/harvest/extract/采集=0），v83 也无采集功能。**加 case 只能空开窗口、无实际采集后端** → 按门禁 7（不发明客户端能力）**不加按键**。若要移植须服务端先做采集协议；本轮列为阻塞项，如实告知。

### 5.3 V核心/5-6转按键调研（用户问"是不是按键开启"）—— 无证据，不猜
- 本端 `KeyAction.h:27-110` 全量枚举**无 VMatrix/V core/FIFTH/SIXTH/传授/极限**任何 action。
- 但 **V 矩阵 UI 已完整存在**：`UIVMatrix.cpp:48-99`（构造即 `VCoreActionPacket::request_list()` 拉列表）、`VCorePackets.h:64-77`、`Net/OutPacket.h:367-371` VCORE_ACTION=14192、`Util/FeatureRegistry.cpp:117-119` 有 `@vmatrix/open_ui` opener（**命令 opener，非 KeyAction 按键**）。
- s9 服务端**完整**：RecvOpcode VCORE_ACTION(0x3770)、VCoreHandler/DAO/Service 全实现（equip/unequip/enhance/decompose/ACTION_LIST=3），VCoreDAO 真 JDBC。**唯一缺口是 KeyAction 枚举项 + UIStateGame case + KeyConfig 槽位**（技术上可补，指向 `emplace<UIVMatrix>()`）。
- **192 侧无 keymap 证据**证明 V 核心是按键开启：`docs/features/fifth-sixth-job-2026-11-30/UI-STRUCTURE-CORRECTION.md:22` 明确"V/VI 页签与 V 矩阵窗快捷键未验，不从截图编造按键"；MinMS KeyAction.h 也无 V 核心键（只到 BOSS/PROFESSION）。**不能猜绑哪个键**。
- 5/6 转技能页签已以 UI tab 落地（`Job.h:38-39`/`UISkillBook.h:161-162`），原生走技能栏 tab，不做独立按键。

### 5.4 "没有按键的移植功能"结论
本端多数高版本功能走 `FeatureRegistry`（40+ opener 命令），**不是 KeyAction 按键**——精灵收藏/公会技能/神秘之力/拍卖行/V 核心都有 UI+协议+服务端，但只有命令 opener 无按键。这些是"新增功能"非"恢复缺失键"，且 192 是否用按键无证据。**不擅自加按键**（避免编造 192 按键语义）。若用户明确要某个功能加按键并指定键位，可单独立项。

### 5.5 真机复验（待用户，未验不宣称修复）
1. 按键设置窗：9 格图标语义对（B=手册、商城键=商城、讯息/学院/勋章/NPC对话等对应），其余 24 格仍 192 青绿、配色混搭可接受。
2. 启动不崩（ARGB8888 写回后本端解析，runtime dump 已 PASS，真机再确认）。
3. 若后续要 V 核心按键：需用户指定键位 + 真机确认 192 语义，本轮不做。

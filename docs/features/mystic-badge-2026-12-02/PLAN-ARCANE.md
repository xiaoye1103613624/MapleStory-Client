# 神秘徽章宝珠装备栏 · 官方 ArcEquip 全套移植开发文档（PLAN-ARCANE）

> 日期：2026-12-02（Asia/Shanghai）
> 性质：**只读取证 + 完整开发详细文档**。本轮**零实现、零文件修改**（唯一产物为本文件）。真机**未验**。
> 决策来源：用户拍板「移植官方 ArcEquip 全套到神秘徽章宝珠装备栏」。
> 权威取证链：orange-wz MCP（192 `UI_002.wz` 零 IV `AAAAAA==` + 128B key；本端 live `TSPHKw==` + 同 128B key）→ 客户端/服务端源码逐行 → 参考图 → 既有文档。
> 配套文档：同目录 [`RESEARCH-PLAN.md`](RESEARCH-PLAN.md)（前序取证）、`docs/features/mystic_badge/README.md`、`docs/features/setindent-compare-mystic-2026-11-25/README.md:33-36`、`docs/features/native-engine-full-parity-2026-11/README.md:41-42`、`equip-slot-192-audit.md`。
> 方法门禁：遵循 `xiaoye-maple-story-dev` 门禁 1/5/8/17/18/19（先证据后文档后实现、WZ 走 MCP、DDL 须授权、IMG 为 UI 权威来源、截图仅备选）。

---

## 0. 一句话结论（先给结果）

1. **官方 192/TMS 没有「神秘徽章宝珠」系统**——192 全 UI 分片搜 `MysticBadge`=0、String 搜 `Mystic/Badge/Soul Orb`=0、IDA 符号 0 命中（RESEARCH-PLAN.md:20-22）；192 `UIWindow4.img/Equip` 明确无 `MysticBadge` 子节点（equip-slot-192-audit.md:38-39、89）。本端 70–75 六格是**自定义扩展**。
2. 官方对应系统是 `UIArcaneForce.img/ArcEquip`（奥术之力）与 `UIAuthenticForce.img/AutEquip`（神秘之力）。**权威节点表已逐节点取证**（本文 §1），与参考图的「200级可解锁 + 6 格锁」结合设计——这是**借鉴原生机制设计的扩展**，非原生照搬。
3. 本端 live 资源**已完整转 key 入库、有真像素**（17/12 节点齐全，PNG base64+hash 已验证，§3），但客户端代码**只用了 `backgrnd` 一张背景**（UIForce.cpp:60-65/75-83），`box/disablebox/guage/button:enchant/ani/effect_*` 全部没被读取；升级按钮找的是 img 中**不存在**的 `BtUpgrade*`，全部走 `Basic.img::BtOK` 通用壳兜底（UIForce.cpp:108-131）。
4. 协议栈 C→S `0x3780` / S→C `0x3781` **客户端与服务端都已实现且字段对齐**（ForcePackets.h / ForceHandlers.cpp / ForceHandler.java），但只是 197 TMS280 移植的「神秘/奥术之力数值 + 升级」骨架；**不是**神秘徽章解锁协议，**无 DB 持久化、无地图门槛、无「200级 + 徽章栏解锁」语义**（§2）。
5. 服务端真正运行仓库已定位：`E:\project\BeiDou-Server_s9\gms-server\src\main\java\org\ms`（非 `E:\MXD\BeiDou-Client_S9` Data 包）。DDL `V1.11.33__arcane_force.sql` 已落文件**但未执行**、缺 level 字段（§5）。

---

## 1. 官方 ArcEquip / AutEquip 完整节点表（orange-wz 逐节点取证）

### 1.1 源与密钥

| 项 | 值 |
| --- | --- |
| 源包 | `E:\MXD\【2023.8.8江浩生日福利】怀旧岛192整合版\怀旧岛192客户端\冒险岛online192\Data\UI\UI_002.wz` |
| 节点路径 | `UIArcaneForce.img/ArcEquip`（LIST_PROPERTY）、`UIAuthenticForce.img/AutEquip`（LIST_PROPERTY） |
| 密钥规格 | IV `AAAAAA==`（LATEST/192 全零）+ 128B `tools/_gms_key_128.b64`（`EwAAAFIAAAAq...`，B64 长 172） |
| 调用 | orange-wz MCP `load_files(exclusive:false)` → `get_node_tree_json(maxDepth:6, includePng:false)` → `unload_all`；服务端错误文本 GBK 原样留证 |
| 取证件 | 完整树 `/tmp/arc_tree_arcane.json`（79,730 B）、`/tmp/arc_tree_authentic.json`（73,032 B）；本轮为临时路径，正式交付请把脱敏摘要归入 `docs/features/mystic-badge-2026-12-02/evidence/` |

> **证据纠偏（与任务书描述不符处，如实记录）**：任务书称 ArcEquip 含 `slotPos`，实测 **ArcEquip 无 `slotPos` 节点**；`slotPos` **只在 AutEquip 下**（3 个 VECTOR）。ArcEquip 的实际 17 个根节点见下表。

### 1.2 ArcEquip 根节点表（17 项，全部 canvas ARGB4444）

| 节点 | 类型 | 尺寸 (W×H) | origin (x,y) | z | 帧/子项 | _hash(前12) | 备注 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `backgrnd` | CANVAS | 189×135 | (0,-1) | 0 | 1 | ba9748a7baad | 面板主背景 |
| `backgrnd2` | CANVAS | 176×109 | (-4,-16) | 0 | 1 | 9b7e0229318d | 内层背景 |
| `backgrnd3` | CANVAS | 189×84 | (0,0) | 0 | 1 | 6ab1a016484b | 下部背景 |
| `backgrnd4` | CANVAS | 189×7 | (0,0) | 0 | 1 | 7f84deb4456c | 细分隔条 |
| `backgrnd5` | CANVAS | 187×20 | (-1,0) | 0 | 1 | a305ec2cd9fa | 底部条 |
| `base` | CANVAS | 42×13 | (0,0) | 0 | 1 | 667c7247dfdf | 文本底衬 |
| `base2` | CANVAS | 42×14 | (2,0) | 0 | 1 | 9c3888938e26 | 文本底衬 2 |
| `button:enchant` | LIST | — | — | — | **4 态** | — | 升级按钮，见 1.3 |
| `ani` | LIST | — | — | — | **8 帧** | — | 升级动画，见 1.4 |
| `textUp` | LIST | — | — | — | **17 子项** | — | 上排数值字带，见 1.5 |
| `textDown` | LIST | — | — | — | **11 子项** | — | 下排等级字带，见 1.6 |
| `box` | CANVAS | **48×84** | (0,0) | 0 | 1 | 644f749bbcc8 | **正常槽位框（官方 84 高）** |
| `disablebox` | CANVAS | **48×84** | (0,0) | 0 | 1 | a05d7cb7b378 | **锁定槽框（灰锁）** |
| `guage` | LIST | — | — | — | **3 帧** | — | 解锁进度条，见 1.7 |
| `effect_equip` | LIST | — | — | — | **8 帧** | — | 装备特效，delay=90，见 1.8 |
| `effect_enchant` | LIST | — | — | — | **12 帧** | — | 升级特效，delay=60/90，见 1.9 |
| `addLine` | LIST(INT) | — | — | — | 2 个 INT | — | `0=1465`、`1=34478`（线色/绘制参数，语义待 REA 校准） |

### 1.3 `button:enchant` 四态（每态 1 帧 canvas 40×16，origin (0,0)，z=0）

| 状态 | 尺寸 | _hash(前12) |
| --- | --- | --- |
| `disabled` / 0 | 40×16 | 31eb359c9d5c |
| `normal` / 0 | 40×16 | d516e0feb03f |
| `pressed` / 0 | 40×16 | 9d4a3357a7ae |
| `mouseOver` / 0 | 40×16 | ef90542efe07 |

> 对照 AutEquip 的 `button:enchant` 同为四态，但尺寸 **34×16**（disabled=4ad18951 / normal=790c1678 / pressed=c6524c9d / mouseOver=eb5bd5a6）。

### 1.4 `ani` 8 帧（origin 逐帧微变，构成上升动画）

| 帧 | 尺寸 | origin | _hash(前12) |
| --- | --- | --- | --- |
| 0 | 107×51 | (-57,-52) | e8f16354e6a4 |
| 1 | 107×52 | (-57,-50) | 9caa22d6201b |
| 2 | 107×56 | (-57,-44) | 558c7a398480 |
| 3 | 108×58 | (-56,-44) | 064907f35a4c |
| 4 | 106×57 | (-58,-44) | e9b4fb520eee |
| 5 | 107×55 | (-57,-46) | f8d51080488b |
| 6 | 106×53 | (-58,-50) | 8662ba3bdce9 |
| 7 | 105×56 | (-59,-47) | 91ddc42eae3e |

### 1.5 `textUp`（17 子项：标签 6 + 数字 0–9 + 符号 +）

- 标签（尺寸/origin）：`arcane` 58×21 (1,1)、`str` 34×22 (0,0)、`int` 34×22、`dex` 35×22、`luk` 35×22、`hp` 35×22。
- 数字：`+` 14×14；`0` 15×17、`1` 14×17、`2` 15×17、`3` 15×17、`4` 17×17、`5` 14×17、`6/7/8` 15×17、`9` 15×17（均 origin (0,0)）。
- 语义：官方用字带拼「神秘之力 +N / STR+N …」上排数值；AutEquip 对应标签名为 `authentic`（45×16），数字为 5–6×11 小号。

### 1.6 `textDown`（11 子项）

- `lv` 26×14 (0,0)；数字 `0` 8×10、`1` 5×10、`2`..`9` 8×10（均 origin (0,0)）。AutEquip 的 `1` origin 为 (-2,0)。

### 1.7 `guage`（解锁进度）

| 端 | 帧 | 尺寸 | origin |
| --- | --- | --- | --- |
| ArcEquip | 0 | 2×11 | (0,0) |
| ArcEquip | 1 | 1×11 | (0,0) |
| ArcEquip | 2 | 2×11 | (0,0) |
| AutEquip | 0 | 34×10 | (0,0) |
| AutEquip | 1 | 32×8 | (0,0) |

> ArcEquip 的 guage 是窄条像素（1–2px 宽）用于逐格填充；AutEquip 是整条进度条。本端解锁进度显示优先参考 AutEquip 形态。

### 1.8 `effect_equip`（8 帧，每帧含 `delay=90` INT 子项）

| 帧 | 尺寸 | origin | 帧 | 尺寸 | origin |
| --- | --- | --- | --- | --- | --- |
| 0 | 61×46 | (30,31) | 4 | 82×93 | (41,50) |
| 1 | 61×54 | (30,31) | 5 | 86×105 | (44,58) |
| 2 | 73×79 | (37,37) | 6 | 80×108 | (42,59) |
| 3 | 80×83 | (37,41) | 7 | 65×62 | (33,16) |

### 1.9 `effect_enchant`（12 帧，delay=60（帧0-2,6-11）/90（帧3-5））

| 帧 | 尺寸 | origin | 帧 | 尺寸 | origin |
| --- | --- | --- | --- | --- | --- |
| 0 | 43×43 | (22,21) | 6 | 193×171 | (89,90) |
| 1 | 77×76 | (39,37) | 7 | 203×183 | (94,93) |
| 2 | 104×102 | (52,50) | 8 | 210×190 | (98,95) |
| 3 | 154×154 | (78,76) | 9 | 213×194 | (100,95) |
| 4 | 144×146 | (73,74) | 10 | 209×178 | (98,77) |
| 5 | 171×155 | (80,86) | 11 | 116×160 | (43,61) |

### 1.10 AutEquip 特有 `slotPos`（3 个 VECTOR，权威槽位坐标）

| 索引 | (x, y) |
| --- | --- |
| 0 | (25, 136) |
| 1 | (75, 153) |
| 2 | (125, 136) |

> AutEquip 是 3 槽（官方神秘之力只 3 个符号位），间距 x=50/50、中间槽 y 下沉 17px——与本端 6 格横排不同源。本端 6 格坐标是**自绘扩展**（见 §4.2）。

### 1.11 官方节点 → 本端使用状态（差距矩阵）

| 官方节点 | 本端 live 资源 | 客户端代码是否使用 | 结论 |
| --- | --- | --- | --- |
| `backgrnd` | ✅ 有真像素 | ✅ UIForce.cpp:60-65 用它作背景 | 已用 |
| `backgrnd2..5` | ✅ | ❌ | 未用 |
| `box` (48×84) | ✅ | ❌ | **缺：正常槽渲染** |
| `disablebox` (48×84) | ✅ | ❌ | **缺：锁槽渲染** |
| `guage` (3/2 帧) | ✅ | ❌ | **缺：解锁进度** |
| `button:enchant` 四态 | ✅ | ❌（找的是不存在的 `BtUpgrade*`，走 Basic.img::BtOK） | **缺：原生四态按钮** |
| `ani` 8 帧 | ✅ | ❌ | 缺：升级动画 |
| `textUp`/`textDown` 字带 | ✅ | ❌（用 Text 类拼字符串 UIForce.cpp:147-150） | 缺：原生数值字带（可用 Text 近似，像素级差异） |
| `effect_equip`/`effect_enchant` | ✅ | ❌ | 缺：装备/升级特效 |
| `addLine` | ✅ | ❌ | 缺：分隔线 |

---

## 2. 协议：官方 opcode、字段、升级/解锁流程与 s9 现状

### 2.1 重要定性：s9 现有 opcode 不是「官方 192 原生奥术协议」

- 用户任务书要求「官方奥术/神秘之力 opcode（192 C→S/S→C）」。取证结论：**192 客户端的奥术/神秘之力面板是纯 UI 展示，其协议由各服务端自定义**；本端 s9 的 `0x3780/0x3781` 是 **197 TMS280 → s9 移植的私有段协议**（ForceHandler.java:2、RecvOpcode.java:252-254、SendOpcode.java:453-455），不是从 192 二进制逆向出的原生 opcode。
- 官方 192 的 ArcEquip 面板如何发包需 REA/IDA 校准（本任务范围内未做，见 §6 风险与 §7 待决项）。**本端扩展可沿用现有 0x3780/0x3781 骨架 + 增加专属解锁协议**（见 2.4）。

### 2.2 现有双向协议（已实现，字段对齐，代码位置）

| 方向 | opcode | 文件:行号 | 字段 |
| --- | --- | --- | --- |
| C→S | `FORCE_ACTION = 0x3780 = 14208` | 客户端 `Net/OutPacket.h:376-379`；服务端 `RecvOpcode.java:252-254` | `int mode`（0=查询 / 1=升级神秘之力 / 2=升级奥术之力），无其它载荷 |
| C→S 包构造 | — | `Net/Packets/ForcePackets.h:20-47`（`query()`/`upgradeArcane()`/`upgradeAuthentic()`，`write_int(mode)`） | 同上 |
| S→C | `FORCE_INFO = 0x3781` | 客户端 `Net/PacketSwitch.cpp:509-511,962-963,1383`；服务端 `SendOpcode.java:453-455` | `int arcaneForce + int authenticForce + int arcaneLevel + int authenticLevel`（4×int=16B） |
| S→C 回包 | — | 服务端 `ForceHandler.java:77-85`（`infoPacket()` 按序 writeInt） | 同上 |
| S→C 解析 | — | 客户端 `Net/Handlers/ForceHandlers.cpp:15-35`（`available()<16` 守卫 → 顺序 `read_int` ×4 → `UIForceState::set_info`）；声明 `ForceHandlers.h:13-18` | 同上 |
| 分发注册 | — | `Net/PacketSwitch.cpp:963` `emplace<FORCE_INFO, ForceInfoHandler>()` | — |

### 2.3 现有升级/解锁流程（服务端 handler）

`ForceHandler.java:52-75`：
- `mode=0` → 直接回 `infoPacket(cid)`（`ForceHandler.java:62`）。
- `mode=1` → `ArcaneForceService.levelUpForce(cid, TYPE_ARCANE)` → 回包（`:63-67`）。
- `mode=2` → `ArcaneForceService.levelUpForce(cid, TYPE_AUTHENTIC)` → 回包（`:68-72`）。
- 未知 mode → `log.warn`（`:73`）。
- 公式：`ARC_PER_LEVEL=10`、`ATTRIBUTE_PER_LEVEL=100`（`ArcaneForceService.java:52-54`），`levelUpForce`（`:113-125`）每次 +10/+100，等级=升级次数。
- **没有**等级门槛校验、金币/材料消耗、**没有**「徽章槽解锁」语义、**没有** DB 读写。

### 2.4 缺什么（s9 现状 → 目标）

| 缺口 | 证据 | 目标 |
| --- | --- | --- |
| DB load/save TODO | `ArcaneForceService.java:19-23`（类注释明写「未接数据库读写，load/save 留 TODO，进程重启后数据丢失」） | 登录 load / 升级 save / 下线 flush（§5） |
| 未挂 Character | `ArcaneForceService.java:22-23`、`ArcaneForceProvider.java:13-14` | 挂 Character 或 DAO，缓存落地 |
| 地图门槛未接 | `ArcaneForceService.java:24-25`、`ArcaneForceProvider.java:9-15`（`provide()` 强制 `List.of()`，不产 Modifier） | 地图进入校验显式调用 `getArcaneForce/getAuthenticForce` |
| 200 级门槛 | 全仓无 | 客户端入口门控 + 服务端二次校验（§4/§5） |
| 徽章栏 6 槽解锁状态 | 全仓无（Net/ 仅 ForcePackets） | 新增解锁协议（建议复用 0x3780 扩 mode 3..8，或新 opcode，见 §7 待决） |
| admin.full 未实现 | `ArcaneForceService.java:28`、`ADMIN_FULL=true` 常量仅登记（`:56`） | 可选，非必须 |

---

## 3. 资源清单与跨 key 导入状态（§3.1 门禁）

### 3.1 本端 live 资源实测（orange-wz probe，真像素已确认）

| 项 | 值 |
| --- | --- |
| 本端 live 路径 | `E:\MXD\BeiDou-Client-xy\Data\UI\UIArcaneForce.img`、`UIAuthenticForce.img` |
| 密钥 | IV `TSPHKw==`（GMS）+ 同 128B key；`load_files(exclusive:false)` 成功（loadedCount=2） |
| 节点完整性 | ArcEquip 17 根全齐、AutEquip 12 根全齐，**与 192 源逐节点一致**（`isError:false`） |
| 真像素 | `get_node_detail` 返回 PNG base64，非空壳。抽样 SHA256(前16)：`box` a707c8a8de5ac38f、`disablebox` 051635734e0fec39、`button:enchant/normal/0` ad33b90699df7eb0、`backgrnd` b3454b4459ed47e2、`guage/0` 211d0622926b54fa；尺寸分别 48×84 / 48×84 / 40×16 / 189×135 / 2×11 |
| 结论 | **资源侧不需要再从 192 导入节点**——已全量入库且有真像素。缺的是**代码没用**（§1.11）。 |

### 3.2 需要新取/新做的资源（真正缺口）

| 资源 | 现状 | 获取方式 |
| --- | --- | --- |
| 本端 6 格面板 `UIWindow.img/MysticBadge/backgrnd` | 已入库 187×340（README.md:3、UIMysticBadge.h:4-5 写 UIWindow.img，代码 cpp:27 实际走 `UiAssetResolve::window4("MysticBadge")`，**注释与代码资源归属矛盾，实现前必须核实一份**） | orange-wz 核对两份路径实际生效者 |
| 锁图标 `lock.png` | `docs/features/mystic_badge/` 有透明底 PNG（README.md:11、:24） | 直接用，或改用官方 `disablebox`（48×84，更贴合原生） |
| 「200级可解锁」文案图 | 参考图中有（187×340 深蓝区白字）；本端 README.md:37 明确「已去除」 | 若走 Photoshop MCP 重绘（门禁 16，默认 1x、原生风格），或直接用 Text 类渲染中文（注意 GBK/字体） |

### 3.3 跨 key 导入硬门禁（AGENTS.md §3.1，若将来任何资源需重导）

- 192 零 IV `AAAAAA==` → 本端 GMS `TSPHKw==` **禁止裸拷 img**。必须：`load_files(源, 零IV, exclusive:false)` → `copy_paste` → `save_as` 到 staging 异路径 → **`batch_convert_key(target=GMS, verify:true)`** → 最终 `save_as` → `unload_all` → 关客户端→原子替换 live → `--resource-probe` 确认 UI 根含目标 img 且进程不 `0xc0000374`。
- 历史教训（StatusBar3）：`change_key` 单独用会出现 `verified:true` 但目标 IV 解失败；必须 `batch_convert_key` + 本端 probe/短启双证（AGENTS.md §3.1）。
- 图标默认 ARGB4444；`config.ini` 不带 UTF-8 BOM。

---

## 4. 客户端实现落点（file:line，逐条可执行）

### 4.1 `UIMysticBadge.h`（`IO/UITypes/UIMysticBadge.h`）

| 位置 | 现状 | 改法 |
| --- | --- | --- |
| `:13-14` | 注释「无官方解锁协议证据前不画锁、不弹限制提示」 | 用户已拍板移植，改注释为「按参考图 200 级门 + 官方 ArcEquip disablebox 机制」 |
| `:53` | `SLOT_COUNT=6` | 保留 |
| `:55-62` | `SLOTS` = MYSTIC1..6（wire 70–75） | 保留 |
| `:64-67` | `CELLS` = (18,149)/(68,149)/(118,149)/(18,239)/(68,239)/(118,239) | **复核**：官方 `box` 为 48×84，本端 `CELL_H=82`（`:70`）差 2px；按参考图 187×340 底板维持 82 或改 84（见 §7 待决） |
| `:69-70` | `CELL_W=48 / CELL_H=82` | 同上 |
| 新增成员 | 无 | `Texture disablebox/box/guage`；`std::array<bool,6> slot_unlocked`；`int level_gate=200`；`Button::State` 升级四态；`MapleButton* bt_enchant` |
| `:72-86` | `MysticIcon` | 保持不变 |

### 4.2 `UIMysticBadge.cpp`（`IO/UITypes/UIMysticBadge.cpp`）

| 位置 | 现状 | 改法 |
| --- | --- | --- |
| `:27` | `UiAssetResolve::window4("MysticBadge")` | 与 h:4-5 的 `UIWindow.img/MysticBadge` 矛盾——先 orange-wz 核实实际生效路径，统一 |
| `:36-49` | 只加载 `backgrnd` | 增载 `box`/`disablebox`/`guage`/`button:enchant`；缺节点则 `diag_once` + 通用壳兜底（参照 UIForce.cpp:69-71） |
| `:54-66` | `draw` 只画背景+图标 | 按 `slot_unlocked[i]`：锁槽画 `disablebox` + 锁图标、解锁槽画 `box` + `icons[i]`；深蓝区画「200级可解锁」；`guage` 画进度；`bt_enchant` 画四态 |
| `:77-103` | `update_slot` 只判空 | 增加等级门：`Player level < 200` → 全部槽视为锁；穿戴/卸下拦截并弹限制提示 |
| `:105-123` | `modify` | mode 0/2/3 后同步刷新 `slot_unlocked` |
| `:125-137` | `slot_by_position` | 锁槽仍可命中（用于点锁弹提示），但 `send_icon`/`doubleclick` 拒绝穿戴 |
| `:139-175` | `send_cursor` | 锁槽：`selected_slot=slot` 后弹提示、返回 IDLE，不 `start_drag` |
| `:191-219` / `:221-236` | 键盘/双击卸下 | 锁槽拦截 |
| `:243-249` | `send_icon` | 锁槽拒绝 `drop_on_equips`，提示 |
| 新增 | 无 | 升级按钮点击 → 发送专属解锁/升级包（复用 ForceActionPacket 扩 mode 或新增，见 §7）；四态按 `Button::State` 响应 |
| `:269-275` | `button_pressed` 仅 buttonid 0 | 增加 `bt_enchant` 分支 |

### 4.3 `EquipSlot.{h,cpp}`

| 位置 | 现状 | 改法 |
| --- | --- | --- |
| `EquipSlot.h:109-116` | MYSTIC1..6 = 70..75（wire 对齐，勿改） | 保留 |
| `EquipSlot.cpp:215` | `if (islot=="Mb") return Id::MYSTIC1;` | **补全**：模型/资源若存在 `Mb2..Mb6`（或重复 `Mb`）→ MYSTIC2..6；否则维持「Mb→MYSTIC1 + 号段兜底」，并在文档标注缺口。先 orange-wz 查 `Character/ArcaneForce/01712000-06.img` 的 `info/islot` 实际取值（setindent README:34 说「info 无 islot，靠号段兜底」） |

### 4.4 `UIEquipInventory.cpp`（入口门控）

| 位置 | 现状 | 改法 |
| --- | --- | --- |
| `:292-293` | `BT_MYSTIC_SHOW` 用 `aut` 图创建按钮 | 保留按钮；点击时按等级门控 |
| `:458-461` | `case BT_MYSTIC_SHOW/HIDE: set_mystic_panel(!mystic_panel_open)` | **加等级门**：`< 200` 不 `set_mystic_panel`，改为弹「200级可解锁」提示 |
| `:724-725` | `have_mystic_src` 判定 | 保留 |
| `:772-797` | 面板展开/收起 | 门控后展开逻辑不变 |

### 4.5 等级来源（必须确认）

- 客户端角色等级：`Character/Player.cpp` 的 `get_level()`（或等价接口）——实现前 grep 确认精确行号（本轮未逐行取，标为待补）。
- 服务端 200 级门槛：服务端二次校验，不信任客户端（§5）。

---

## 5. 服务端实现落点（file:line）

仓库：`E:\project\BeiDou-Server_s9\gms-server\src\main\java\org\gms`。

| 文件:行号 | 现状 | 改法 |
| --- | --- | --- |
| `service/ArcaneForceService.java:19-23` | 缓存非 DB，load/save TODO | 接 DAO：`loadForce(cid)`（登录/进入游戏调）、`saveForce(cid)`（升级/下线调） |
| `ArcaneForceService.java:67-72` | 4 个 `ConcurrentHashMap`（force + level） | 保持缓存，增加与 DB 双向同步；level 落地需扩表（见 DDL） |
| `ArcaneForceService.java:113-125` | `levelUpForce` 无门槛/无消耗 | 加 200 级门槛（读 Character level）+ 可选消耗校验 |
| `combat/provider/ArcaneForceProvider.java:13-15,27-31` | 地图门槛未接、`provide()` 返回空 | 在地图进入流程显式调用 `getArcaneForce(cid)` 比对门槛值（不改 `provide()`，避免污染伤害乘区） |
| `net/server/channel/handlers/ForceHandler.java:52-75` | 只处理 mode 0/1/2 | 扩 mode 3..8（6 槽解锁/查询），或新增 `MysticBadgeHandler` + 新 opcode |
| `RecvOpcode.java:252-254` / `SendOpcode.java:453-455` | 私有段 0x3780/0x3781 | 若新增 opcode，按 0x3782..0x378F 保留段分配（段注释见 RecvOpcode.java:255） |
| `server/ItemInformationProvider.java:628-632` | `→"Mb"`（setindent README:35） | 如需多槽 islot，扩展此处映射 |
| `EquipSlot.java:66` | `Mb -70..-75` | 已覆盖 6 槽，保留 |

### 5.1 DDL（**需用户授权，仅文档标出 SQL，本轮不执行**）

现有 `V1.11.33__arcane_force.sql:15-20` 只建 `character_force(characterid, arcaneForce, authenticForce)`，**缺口：无 level 字段**。建议新增迁移（**不执行**，交用户授权后由 DBA 执行）：

```sql
-- 建议 V1.11.34__arcane_force_level_and_mystic.sql（仅文档示例，未执行）
ALTER TABLE `character_force`
  ADD COLUMN `arcaneLevel`     INT NOT NULL DEFAULT 0 COMMENT '神秘之力等级（升级次数）',
  ADD COLUMN `authenticLevel`  INT NOT NULL DEFAULT 0 COMMENT '奥术之力等级（升级次数）';

-- 若 6 槽解锁状态需要独立持久化（当前装备槽走 inventoryequipment，不另建槽表；
-- 本表仅记解锁状态/门槛达成，按产品形态二选一）：
CREATE TABLE IF NOT EXISTS `character_mystic_badge` (
  `characterid`  INT NOT NULL,
  `slot`         TINYINT NOT NULL COMMENT '槽位 1..6（对应 wire 70..75）',
  `unlocked`     TINYINT NOT NULL DEFAULT 0 COMMENT '0=锁定 1=解锁',
  `progress`     INT NOT NULL DEFAULT 0 COMMENT '解锁进度（对应 guage）',
  PRIMARY KEY (`characterid`, `slot`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='神秘徽章宝珠栏解锁状态（本端扩展；需用户授权后执行）';
```

> 门禁 17：未经用户明确同意，**禁止**执行上述 DDL/DML。本轮只写文档。装备位本身走既有 `inventoryequipment`（native-engine README:42），无需为穿戴另建表。

---

## 6. 任务分解 + 验证门禁 + 风险回滚

### 6.1 任务分解（有序，依赖标注）

| # | 任务 | 依赖 | 闭环/预留 | 落点 |
| --- | --- | --- | --- | --- |
| 1 | orange-wz 核实 `MysticBadge` 底板实际生效路径（UIWindow vs window4） | — | 闭环 | §4.1/§4.2 |
| 2 | 查 `Character/ArcaneForce/01712000-06.img` 的 `info/islot` 真实取值 | — | 闭环/预留 | §4.3 |
| 3 | 查客户端 `Player::get_level()` 精确行号；确认 200 门槛读取方式 | — | 闭环 | §4.5 |
| 4 | REA/IDA 校准 192 ArcEquip 原生发包（可选，决定协议是否对齐原生） | 无 → 独立 | 预留（本端扩展可不依赖） | §2.1、§7 |
| 5 | 客户端：UIMysticBadge 加等级门 + 锁槽渲染 + guage + 四态按钮 + 拦截 | 1,3 | 闭环 | §4.1/§4.2 |
| 6 | 客户端：islot 补全 MYSTIC2-6 | 2 | 闭环/预留 | §4.3 |
| 7 | 客户端：BT_MYSTIC_SHOW 等级门控 | 3 | 闭环 | §4.4 |
| 8 | 服务端：ForceHandler 扩解锁 mode / 新 handler | — | 闭环 | §5 |
| 9 | 服务端：ArcaneForceService DB load/save + Character 挂载 | DDL 授权 | 预留（无授权则维持缓存） | §5 |
| 10 | 服务端：地图门槛接入 | 9 | 预留 | §5 |
| 11 | DDL 执行（用户授权后） | 授权 | 阻塞待授权 | §5.1 |
| 12 | 构建 + 真机点测 + 截图验收 | 5-10 | 闭环 | §6.2 |

### 6.2 验证门禁

| 层 | 门禁 | 命令/方法 |
| --- | --- | --- |
| 资源 | orange-wz `get_node_detail` 抽样 box/disablebox/guage/button:enchant PNG 非空 + 尺寸正确 + `verify_canvas_formats` | 本轮已做（`box` 48×84 等，§3.1） |
| 资源跨 key | 若重导：`batch_convert_key(verify:true)` + 本端 `--resource-probe` + 短启不 `0xc0000374` | AGENTS.md §3.1 |
| 客户端编译 | VS2019/MSBuild 过，`UIMysticBadge.obj`/`UIEquipInventory.obj` 新于 cpp，无 error C | 参照 setindent README:23-25 的隔离 OutDir 脚本法 |
| 服务端编译 | `mvn -pl gms-server -am compile`（按仓库实际构建脚本）通过 | skill 门禁 3 |
| 协议 | 0x3780 mode 0/1/2 发包 + 0x3781 4×int 回包不变；新增 mode 需客户端/服务端字段对齐 | ForceHandlers.cpp:4-6 字段对齐铁律 |
| 真机 | ① <200 角色点 BT_MYSTIC_SHOW 不展开+提示；② ≥200 展开见 6 槽锁态+「200级可解锁」；③ 解锁/升级发包与回包正确；④ 穿戴/卸下走 MYSTIC1-6 | **本轮未做**，待实现后 |
| 数据库 | DDL 未授权前有 9/10 项维持缓存、重启丢失，交付必须明示 | 诚实边界 |

### 6.3 风险与回滚

| 风险 | 等级 | 缓解/回滚 |
| --- | --- | --- |
| 底板路径矛盾（UIWindow vs window4）导致改错文件 | 高 | 任务 1 先核实；回滚=恢复 §4 的 5 处文件到 git HEAD |
| `CELL_H` 82 vs 官方 84 造成图标错位 | 中 | 与参考图 187×340 对齐后定；按 CELLS/CELL_H 单点可回滚 |
| 200 门控误伤已穿戴 70–75 的老角色 | 高 | 门控只拦「新穿戴/展开」，不卸下已装备；服务端二次校验留开关（config） |
| 新增 opcode 与 0x3782..0x378F 保留段冲突 | 中 | 优先扩 0x3780 mode，避免新 opcode；分配前 grep 全表 |
| DDL 未授权却写库 | 红线 | 门禁 17：只文档标注 SQL，不执行；9/10 维持缓存并明示 |
| 客户端锁槽拦截导致无法卸下已装备物品 | 高 | 拦截只针对「穿戴」，卸下始终允许（§4.2 :191-236） |
| 真机未验即宣称完成 | 红线 | 本轮明写「真机未验」；实现后须截图验收 |

---

## 6.5 DB 口径（用户 2026-12-02 拍板）
- 业务 SQL（ArcaneForceService load/save 所需 DDL、level 字段、解锁表）一律落服务端 `gms-server/src/main/resources/db/migration/` 的 migration 脚本（如 V1.11.40__arcane_force_level.sql），由 Flyway 随部署执行，禁止嵌 java 常量。
- 测试数据由 lead 用 dbx 直接改库验证，SQL 摘要脱敏归档到 evidence/。
- DDL 已获用户授权（按 migration 方式，与金币市场口径一致）。

## 7. 待用户拍板项（阻塞点，仅列真正需要决策的）

> 以下均非「信息不足」类——能 MCP 消解的（节点表、坐标、字段、协议现状）本文已全部取证，不再抛给用户。

| # | 决策 | 选项 | 建议 |
| --- | --- | --- | --- |
| D1 | 协议扩展方式 | A) 复用 `0x3780` 扩 mode 3..8（6 槽解锁/查询）；B) 新增 opcode（0x3782..0x378F 段） | **A**：改动面小、不碰 opcode 分配，符合最小改动 |
| D2 | 槽位框高 | A) 维持本端 `CELL_H=82`（配合 187×340 自绘板）；B) 改官方 `box` 的 84 | **A**：保持已验收底板坐标，除非真机发现错位 |
| D3 | 锁的表现 | A) 用官方 `disablebox`(48×84)；B) 用现有 `lock.png` 叠空槽 | **A** 更原生；但 B 改动小，二者可并存（disablebox 底 + lock 图标） |
| D4 | 升级/解锁按钮资源 | A) 接官方 `button:enchant` 四态；B) 维持 Basic.img::BtOK 通用壳 | **A**：用户要「全套移植」；B 仅作缺节点兜底 |
| D5 | DB 持久化 | A) 授权执行 DDL + 接 DAO（跨注册门）；B) 本版维持内存缓存并显式预留 | 若要真上线选 **A**；本轮按 **B** 出文档、待授权 |
| D6 | 200 门槛规则来源 | A) 按参考图 200 级 + 官方机制设计（本端扩展）；B) 等 REA/IDA 校准 192 原生发包后再定 | **A**：官方无此系统（§0.1），无原生可照搬；B 为可选增强 |

---

## 8. 诚实边界（源码证据 vs 真机验证）

- **已验证（源码/配置/MCP 证据）**：192 ArcEquip/AutEquip 全节点表（尺寸/origin/帧/hash）；本端 live 资源全齐且有真像素；客户端/服务端协议栈字段对齐；s9 DB TODO/地图门槛未接/DDL 未执行；参考图 187×340 + 6 锁 + 「200级可解锁」；官方 192 无此系统。
- **未验证（真机）**：任何 UI 呈现、点击、发包、解锁、穿戴、门槛拦截、DB 持久化——**本轮零实现、零真机点测**。
- **未逐字复验**：197 TMS280 源码/配置（本机未找到，ArcaneForceService.java:5 明示由任务书给定）；192 ArcEquip 原生发包逻辑（未做 REA/IDA，§7 D6）；`Player::get_level()` 精确行号（实现前 grep）。
- **live SHA**：本轮未部署、未声明任何 exe 已上线；任何「已部署/已修复」声明须重新核对 live 产物 SHA（登录器会回滚）。

---

## 9. 一句话摘要

**官方 192 没有神秘徽章宝珠系统，只有 ArcEquip/AutEquip 奥术/神秘之力面板；节点全套已逐帧取证、本端 live 已有真像素但代码只用了 1 张背景；协议 0x3780/0x3781 双向已通但无 DB/无门槛/无解锁语义。本轮只出文档，待 D1–D6 拍板后再进入实现，且真机未验。**

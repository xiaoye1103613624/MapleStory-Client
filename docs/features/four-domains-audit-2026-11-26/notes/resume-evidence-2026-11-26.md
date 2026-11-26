# 接续取证：CodeBuddy 会话 ce9cf29f 续作（2026-11-26）

> 来源：CodeBuddy IDE 会话 `ce9cf29f9cd94d3da60fd51d85b4c189`（标题「切换dsh会话权限」，状态 Failed），
> 用户指令「总之就是补齐五窗中的所有逻辑」「一定要结合三端（angel、192、197）+img 再参考 minms 源码进行校验和复原原生逻辑」。
> 本轮以三端 IDA MCP + orange-wz IMG + MinMS 源码 + s9 源码取证，**推翻旧会话两项前提**。
> 口径：全部为静态证据（IDA 反编译 / IMG 节点 / 源码）+ 编译验证；**未做真机点测**，不声称已实测。

## 1. 【翻案 A】宠物 uniqueId int32→int64 全链 = 伪缺口（NO-FIX）

旧会话 todo #2「修宠物 uniqueId int32→int64 类型链」应撤销。

| 证据层 | 事实 | 位置 |
|---|---|---|
| s9 服务端写包 | `writeLong(pet.getUniqueId())`，wire 8B 正确 | `BeiDou-Server_s9/.../PacketCreator.java:4993 addPetInfo` |
| s9 字段真实宽度 | `private int uniqueid;`（Java **int** = 4B） | `.../client/inventory/Pet.java:47`、`getUniqueId():int` @164 |
| s9 id 生成器 | `public static synchronized int generateCashId()` 返回 **int** → 值域恒 < 2^31 | `.../util/CashIdGenerator.java:64-71` |
| MinMS 参考实现 | 全链 int32_t 强转，与当前端一致 | `MinMS/src/client/Character/Look/PetLook.h:149`、`Char.h:223`、`MapObjectHandlers.cpp:301/415-441` |
| 三端原生 | spawn 读 8B（LARGE_INTEGER）但这是 wire 宽度，非内部存储宽度 | Angel `CPet::Init DecodeBuffer(+160,8)@0x7033c0`；192 `m_liPetLockerSN@0xe436b2`；095 `@0xa0a5413` |

- wire 8 字节：当前端 `MapObjectHandlers.cpp:503 read_long()` 与原生/s9 **一致**，正确。
- 内部 `static_cast<int32_t>`（`:515`）：s9 都生成不出 >2³¹ 的 pid，MinMS 也强转 int32，**无高 32 位可丢**。
- 结论：NO-FIX。已在 `MapObjectHandlers.cpp:493-502` 把旧「pid 会过 2^31」的错误注释改为证伪结论 + 「勿再 widening」。

## 2. 【翻案 B】坐骑外观「资源缺失」= 路径 bug（已修）

| 证据层 | 事实 | 位置 |
|---|---|---|
| orange-wz 读通 | live `Data/Character/TamingMob/01902000.img` 有 `walk1=4/stand1=6/tired/jump/rope/fly` 完整帧（8 位补零命名） | MCP get_node_tree_json，GMS key `TSPHKw==`+128B |
| 目录规模 | live `Data/Character/TamingMob/` 下 2807 个 `019*.img` | find |
| 旧会话误判源 | 只搜了 `Data/TamingMob/0001-0010.img`（82–86B，仅 `info/{speed,jump,fs,swim,fatigue}` 属性桩） | — |
| 真因 | `TamingMobLook.cpp:26` 读 `nl::nx::TamingMob[...]` → 指向属性桩根，永远空画 | 源码 |
| 三端原生 | 190 系有完整 `LoadTamingMobAction` 状态机（动作码 4→2、疲劳态→40、190 三部件合并） | Angel `0x4138be/0x413a43` |

**修复**（`Character/Look/TamingMobLook.cpp:24-52`）：改走 `nl::nx::Character["TamingMob"][extend_id(iid,8)+".img"]`，
兼容原样/7 位命名并保留 `nl::nx::TamingMob` 兜底；帧名补 `stand1/stand2`、`walk1/walk2`。
`extend_id(iid,8)` 用 `Util/Misc.cpp:66 pad_string` 把 1902000 → `01902000`，与 live 文件名一致。
证据链：`nl::nx::Character` 经 `ImgSource.cpp:126-130` 绑定 `Data/Character`（`Character[category][id.img]` 同款路径，见 `ItemData.cpp:46`）。

## 3. 【真缺口，但不可盲补】家族 buff 图标

| 证据层 | 事实 | 位置 |
|---|---|---|
| 三端原生 | `OnFamilySetPrivilege → CTemporaryStatView::SetTemporary(nType=4, tDuration, tooltip)`，确有 buff 图标+倒计时 | Angel `0xa34fa4`/192 `0x1b6ff30`/095 `0xa0af70` |
| 当前端 | handler 只 LOG，无图标落点 | `WaveAShellHandlers.cpp:2986-3016` |
| s9 字段语义 | `buffnr` 实为特权小枚举（2–10：EXP/DROP/BONDING 等），**不是技能 id** | `FamilyUseHandler.java:102-123`、`Family.java:174` |
| live 资源 | `UI/BuffIcon.img` 只有 stat 图标（incEVA/incPAD/…），`united/{anniversary,buff}`；**无家族特权图标**（orange-wz 实读） | MCP get_node_tree_json |
| 全端搜索 | 17 个客户端根 `FamilyBuff/bonding` 命名资源 0 命中 | resource-hunter |

**定性**：不能把 `buffnr` 当 skillid 传 `UIBuffList::add_buff`（会取 `Skill.img/.../0000002/icon` 得到空图标，属想象修复，已回退）。
原生用专用 `CTemporaryStatView` nType=4 通道 + 对应图标资产；本端既无该通道也无图标资产。
→ **显式预留**：需 (a) 确认/设计家族特权图标资源（Photoshop MCP 出图 + orange-wz 入库）与 (b) 落地 nType=4 临时状态通道后，方可闭环。

## 4. 其余项定性（资源代理逐一取证）

- **勋章任务窗**：三端 + MinMS + 当前端 `UIMedal` 均存在（当前端已有 Title 真材 + ColorBox 兜底），无重大 gap。
- **MapleTV / dcMark**：live 已有；265 版尺寸不同，不可直接当同款。
- **Ride 按钮 / 疲劳条专用 UI**：全部 17 个客户端根 0 命中；live 只有 `BtTamingShow/Hide` 与 `TamingMob/0001.img/info/fatigue=5` 数值。用户选「走 Photoshop 出图」，但**本 DSH 会话未暴露 Photoshop MCP、无 connector 注册工具**（已在结论中列为工具链阻塞，不伪造产物）。
- **SP_4419/4420**：全端 0 命中（近似命中均 ID 巧合）。
- **跨端迁移硬门禁**：192 `TamingMob_000..005.wz`（零 IV `AAAAAA==`）→ xy（GMS `TSPHKw==`）必须 `batch_convert_key(verify:true)` + 本端 probe；本轮未迁任何资源、未宣称已入库可测。

## 4b. 【翻案 C】Ride/疲劳条 UI 不是缺失，是布局 bug（已修）

前序资源代理「Ride/疲劳条专用 UI 全端 0 命中、需 Photoshop 出图」结论**误判**：只搜字面 `BtRide`/`Fatigue` 节点，漏了原生实际命名。

| 证据层 | 事实 | 位置 |
|---|---|---|
| orange-wz 实读 | live `UIWindow.img/UserInfo` 有 `BtTamingShow`/`BtTamingHide`（47×17，normal+pressed，贴图自带「骑宠▼/▲」）、`backgrnd5`（275×361） | `evidence/BtTamingShow_*_native.png`、`backgrnd5_native.png` |
| 像素测量 | backgrnd5 底部烘焙标签：种类(6-53,y292-307)、等级(6-53,y310-325)、经验值(138-185,y292-307)、疲劳度(138-185,y310-325) | `evidence/backgrnd5_mount_bottom_4x.png` + PIL 逐行扫描 |
| 代码 | `UICharInfo.cpp:96` 已加载 BtTamingShow 为 BtRide；`:444-448` 点击开 MOUNT 子窗 | 源码 |
| 真 bug | 旧 `draw_mount_panel` 把「种类+等级」「经验+疲劳」各拼一行、都画 x=110（压标签），且 `update_full` 只填 2 个 Text | `UICharInfo.cpp:937-952/1037-1054`（改前） |

**修复**：`UICharInfo.cpp/.h` 拆成四格 `mount_info_text`(种类)/`mount_exinfo_text`(等级)/`mount_exp_text`(经验)/`mount_tired_text`(疲劳)，按原生两列四格对齐：`(56,293)/(56,311)/(188,293)/(188,311)`。
**结论**：不需 Photoshop 出图。Photoshop MCP 已连通（ping 成功），但此项原生资源齐备，生成新图反而是想象修复。

## 5. 验证

- `tools/build_smoke.bat`：GATE OK，`EXITCODE=0`（中途因并发会话新增 INHERIT_ACTION/14231、INHERIT_RESULT/14232 opcode 触发一次 GATE FAIL，按提示 `python tools/gen_opcode_matrix.py` 重生成矩阵后恢复 OK）；`TamingMobLook.cpp`、`UICharInfo.cpp` 均实际编译，仅既有 USE_NX/转换 warning，无 error。
- 真机点验（骑乘动画实际播放 / 家族 buff 图标）：**未做**，由用户自验。
- live `E:\MXD\BeiDou-Client-xy\MapleStory.exe` 构建后 SHA256 实时变更（7c8b30…→bcb1dfa…），不沿用旧部署声明。

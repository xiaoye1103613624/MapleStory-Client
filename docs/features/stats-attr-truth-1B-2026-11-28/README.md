# 1B 属性接真 + 图标落位 + 强化UI资源核查（2026-11-28）

## 目标（用户拍板 1B + 2A）
- 1B：服务端+客户端让属性真实生效，不要假属性；本端没有高版本有的可移植。
- 2A：特殊栏高版本强化道具 tooltip 名称 + UI 完整可用。

## 已交付（源码+编译证据，非真机验收）

### 1B 服务端（BeiDou-Server_s9，分支既存工作树）
数据源链：ItemOptionData option id → PotentialStatProvider 映射 → CombatStatResolver 聚合 → CombatStatProfile → PacketCreator 0x175 下发。
- `CombatStatType.java`：新增 ASR_R / DAMAGE_REDUCE / ITEM_DROP / MESO_DROP / BUFF_TIME 五个类型（ADDITIVE_CAP/ADDITIVE）。
- `CombatStatProfile.java`：新增 5 字段 + 16 参构造器 + `damageReduceMultiplier()`；保留旧构造器兼容。
- `CombatStatResolver.java`：resolve() 聚合 5 项新属性。
- `PotentialStatProvider.java`：接真 incAsrR / ignoreDAMr / incRewardProp / incMesoProp 四条有 option id 的潜能。
- `PacketCreator.java:8209-8216`：0x175 尾部由写死 0 改为下发真实值；stance_prop 仍 0（无 option 源，不臆造）。
- `TakeDamageHandler.java`：加通用 damageReduce 减伤乘区（clamp [0,1]，damage>0 守卫）。
- `Character.java:giveDebuff()`：加 ASR 概率抵抗（Randomizer.rand(0,99) < asrR），覆盖 MobSkill+StatEffect 所有疾病来源。
- 验证：`mvn -q -DskipTests compile` → 退出码 0。

### 1B 客户端（MapleStory-Client，feature/dev_0.0.1）
- `Attack.h`：新增 `float damage_rate`（伤害%乘区）。
- `Player.cpp`：prepare_attack 从 CombatPanelStats 灌入 dam_r→damage_rate、crit_dam→暴击区间（synced 守卫）。
- `Mob.cpp`：伤害公式新增 damage_rate 乘区（finaldamage 之后、clamp 之前）。
- `UIStatsInfo.cpp`：详细属性 12 项由硬编码 "0%" 改为读 CombatPanelStats 真值；未 synced 显示 "-"/真实回退，去假值。
- `Icon.cpp`：移除误加的 `texture.shift(0,32)`。依据 47fd9045 逐像素实测（Coat/Cap origin (-2,-1) 等，原生无 32px 下移）；e4adf717 误加回导致图标下移一格出格。
- 验证：`build_1b_stats_20261128.bat`（MSBuild Release x64 Rebuild）→ EXITCODE=0，生成 build-1b-stats-20261128/MapleStory.exe。

## 三路子代理结论的实证翻案（orange-wz MCP，128B key + GMS IV）
1. **图1 tooltip 无名**：子代理称"String/Etc.img 缺 name" → 实证翻案。5xxxxx 是 Cash 段（prefix=5→String/Cash.img），7 个 id（5062000/5062010/5062006/5062500/5062503/5530111/5062400）在 live `Data/String/Cash.img` **均有 name/desc 真值**（黑色魔方/白色附加魔方/白金神奇魔方/大师附加魔力魔方/白色潜能附加魔方/黑色潜能印章升级券/大师作品）。根因不在资源缺失，指向运行时资源后端（nxcache 陈旧或客户端未重启加载 live）。
2. **图2 图标偏移**：根因坐实 `Icon.cpp` 误加 shift(0,32)，已移除。
3. **强化道具 UI 灰壳**：子代理称"live UIWindow2.img 仅 56KB 占位、需迁移 64MB" → 实证翻案。live `Data/UI/UIWindow2.img` 实为 11.5MB，UIEnhance FAMILIES 20 个节点中 18 个含 backgrnd（仅 AdditionalPotentialStamp/SoulCollector 缺 backgrnd）。`window_enh()` 回退链（UiAssetResolve.cpp:60-89）正确。无需重做资源迁移。灰壳指向运行时后端/缓存，非资源缺失。

## 诚实声明（未做项，严禁当作已交付）
- **未真机点测**：ASR/减伤/掉落/金币是否真生效、面板显示、图标落位、tooltip/强化UI 均未在运行的客户端验证。
- **未部署**：新 build exe SHA `867ac131...` ≠ live `MapleStory.exe` SHA `0aeee976...`。按用户硬规则不声明"已部署"；登录器会回滚 exe，部署需用户配合（关客户端→替换→校验 SHA）。
- **图1 tooltip / 强化UI 灰壳根因未100%静态定案**：live 数据齐全、代码映射正确，差异在客户端运行时资源后端（`.nxcache/String.nx`/`UI.nx` 是否陈旧、nl::nx 根绑定、进程是否重启）。需真机 probe 确认；未做假修。
- **服务端口径**：s9 基础 damage 来自客户端发包（`TakeDamageHandler.java:75 p.readInt()`），服务端减伤是在报数上打折，非原生全服务端结算模型；客户端伤害显示口径需真机对齐。
- **服务端改动边界**：Character.java/PacketCreator.java 工作树本就有大量分支既存未提交改动（192/38 行），本轮实际改动仅为 giveDebuff ASR 判定与 0x175 尾部 6 行，未触碰其余。

## 产物
- 客户端 exe：`build-1b-stats-20261128/MapleStory.exe`（SHA 867ac131...）
- 构建脚本：`build_1b_stats_20261128.bat`；日志 `build_1b_stats_20261128.log`
- 只读取证脚本：`tools/_probe_etc_names.py` / `_probe_cash_names.py` / `_probe_live_uiwindow2.py` / `_probe_enh_nodes.py` / `_probe_icon_origin.py` / `_probe_item_names.py`
- 服务端编译：`mvn -q -DskipTests compile` 退出码 0

## 2026-11-28 21:10 最终部署闭环（SHA 实证，非自嗨）
用户授权 B（结束进程+部署）：
- 8×MapleStory.exe + UDClientService taskkill 多数 Access denied（Path/Owner 读不到，保护/他目录进程）。换方法：PowerShell 独占写探测证明 live exe 与 Etc.img **WRITABLE (not locked)**，这些进程不占用目标文件 → 无需杀，未误伤。
- tools/_deploy_final.ps1：独占探测 → 备份 `_backup_20261128_final` → 替换 exe+Etc.img → SHA。
- **live exe SHA = build SHA = CA108C020FC9D034CE0376FD295BD027E083FA4B4A5FACBE667F3AD8A5F1AB83**
- **live Etc.img SHA = staging SHA = A02BFB18F7AEC71D12565BCFF717F15D482C7A1D054301230DA01D7DED4F5E84**
- orange-wz 从 live 读回 Etc/4001536/name、Etc/4001839/name + desc，节点存在。

### 关键纠正：图标 shift(0,32) 必须保留
上文"移除 shift"是错的（拿 2026-11-05 旧定案 origin.y≈-1 套新资源）。orange-wz query_nodes 实测当前 live `Character/Coat/01040000.img/info/icon/origin=(-2,30)`、Cap/01000000 同、Item/Consume/0200.img/02000000 同 —— origin.y=30 使图标整体上移 30px（用户「有数字没图标/图标偏下」）。`shift(0,32)` 令 origin.y 30→-2（Texture.cpp:133）恢复落位。19:53 版 Icon.cpp 保留 shift 是**正确**的；最终 build `build-final-20261128` 以它为准。工具 `_probe_origin_verify2.py`。

### 无名道具 id/真名
3 格=2 个 id：DB inventoryitems(inventorytype=4,cid=1,slot26/27/28)→4001536×2(数量10)、4001839(数量300)。真名来自 mxd.dvg.cn 正式服版：4001536=灵魂结晶、4001839=星星（怀旧版 mxdc + 本机 7 端 + 服务端 wz XML 全缺，V227 道具塞进 v83 端）。补节点 tools/_patch_etc_names.py（orange-wz create_child_node type=LIST/STRING，非 *_PROPERTY）→ save_as → 部署 live。

### 本轮对应用户截图三项
1. 图标偏下/有数字没图标 → shift(0,32) 保留（origin.y=30 实证），最终 exe 已部署。
2. 无名道具 → String/Etc 补 name/desc，已部署（live 读回验证）。
3. 属性假值/伤害乘区 → 1B 改动在 build-final exe，已部署。

## 2026-11-28 22:54 图标二次修复（特殊道具下移）
用户真机确认：无名三格（灵魂结晶/星星）已好；但「特殊道具图标偏移到下面」仍在，且用户已删 .nxcache（下次启动从 live img 重建）。

RCA（自我批判：上轮"无条件 shift(0,32)"以偏概全）：
- 实测证据 A：orange-wz query_nodes 当前 live `Character/Coat/01040000.img/info/icon/origin=(-2,30)`；服务端 `Item.wz/Cash/0506.img.xml` origin.y 普遍 29~35。装备/消耗/普通道具 origin.y≈30，需 shift(0,32) 令其 → -2 落格。
- 实测证据 B：orange-wz 读 live `Item/Cash/0506.img` 出 0 子节点；部分高版本特殊道具重建后无 icon 节点 → Texture 无 origin → sanitize_origin 返回 (0,0)（Texture.cpp:80）。此类无条件 shift 会使 origin.y 0→-32 → 图标下移一格画出格子（用户现象）。
- 根因：一个无条件 shift 套在两类不同 origin 的资源上。

修复（Icon.cpp:34-55）：改条件式——仅当 `texture.is_valid() && ITEM/EQUIP && origin.y >= 20`（A 类）才 shift；B 类（origin=0/小值）不动。阈值 20 依据两类的实测分布（A≈30、B≈0）中间取。

构建部署：build_icon_cond_20261128.bat → EXITCODE=0；tools/_deploy_icon_cond.ps1 独占探测 UNLOCKED → 备份 bak2 → 替换 exe。
**live exe SHA = build SHA = 71EC7041C75AFB87500C04E96760783FADD0F8D984A4E6BCBEFD16CBD2312101**。
String/Etc.img 保持上轮 A02BFB18...（无需动）。

真机待验：重启客户端（.nxcache 已删会重建）看特殊栏图标是否落格、装备/消耗是否仍正常、tooltip 是否仍显示灵魂结晶/星星。若 A/B 划分或阈值 20 有偏差，按真机现象微调阈值。

## 2026-11-28 23:51 四项 UI 修复 + 并发部署冲突处理
用户真机 4 项反馈：①tooltip 描述超框 ②特殊栏最后一个道具无图标信息 ③强化面板双击只有空背景无按钮/槽位 ④tooltip 名称太长与图标重叠。批评"高版本强化 UI 逻辑没深入了解"——接受，通读全链路后定案：

### ③ 强化面板空背景根因（子代理 probe-enh-real + nx_inspect 实证，非资源缺失）
- 按钮"加载了却画错地方"：`UIEnhance.cpp:234` 裸 `make_unique<MapleButton>(root[node], Point(bx,by))`，未补偿 192 资源按钮的大负 origin（实测 PotentialStamp/BtOk/normal/0 origin=(-50,-151)、Cube_Black/BtOnemore=(-31,-356)）。MapleButton::position 是锚点、draw 时左上角=position-origin → 裸传 (bx,by) 使按钮落到窗口下方 100~300px 外，视觉消失。
  修复：:234 改用 `try_maple_btn(...)`（MapleButton.cpp:43-51 现成工具，读 normal/0 origin 以 position+origin 补偿，使左上角落 (bx,by)）。
- 槽位底图从未绘制：`backgrnd` 只是空框+装饰；原生装备槽底图在 `eqp_back` 子节点（MasterPiece 有 cap/capeglove/coat/shoes/weapon 五个实体位图），旧代码只加载 backgrnd/backgrnd0/backgrnd2，grep 无 eqp_back 引用 → 面板只剩空背景。
  修复：UIEnhance.h 加 `slot_backs`（vector<pair<Texture,Point>>），ctor 遍历 root["eqp_back"] 各子位图 origin 归零、叠到 drop_area 区域 (40,56)；draw() 在背景后绘制。
- 排除：has_assets=false（用户能看到背景证明 true）、Enh 包空壳遮蔽（实测 UIWindow2Enh.img 节点完整，与 UIWindow2.img 同 hash）。

### ①④ tooltip
- 描述超框：`ItemTooltip.cpp` set_item 旧 fillheight=86+name.height()+（desc.height()-80）魔数基准不足。改为按内容自适应：max(NAME_Y+name.height()+4, BOX_Y+DESC_DY+desc.height()+14)，descdelta=0。
- 名称压图标：`NAME_Y` 8→4（上移），`NAME_CENTER_X` 从整框中心 139→正文区中心 168，name maxwidth FRAME_W→FRAME_W-DESC_DX=180（与 EquipTooltip BODY_CENTER_X 同源），长名称左缘≈78>图标框右缘72。

### ② 特殊栏最后一个道具
DB inventoryitems characterid=1/inventorytype=5 position=31 → itemid 5000000，是 CASH 页唯一在 String/Cash.img 缺 name 的道具；orange-wz + nx_inspect 实测 Item.nx `Cash/0500.img/5000000/info/icon` 也不存在（图标真缺，本地各客户端无 0500.img 来源）。小册子正式服版 mxd.dvg.cn/item_info.php?id=5000000 = 褐色小猫。
补 String/Cash.img 的 5000000/{name,desc}，save_as staging → 部署。**图标本地无资源，显式预留（需资源站导入），未假装修好。**

### 并发部署冲突（重要）
部署时发现另一 DSH 会话并发 `cp build-diag-20261128/MapleStory.exe → live`（23:42:41 写入 live SHA 7c3d81e2），早于我源码修改(23:43:54)，不含四项修复。未盲抢写：查时间戳确认 live 不含修复→等并发结束→锁探测 UNLOCKED→原子部署。
最终（23:51 build + 8 秒后复核）：
- **live exe = build-ui-four SHA = 167DDC9DAEC234005B570862F59F55D76BBBBA79D0F9E54977959A62232DBCA7**
- **live Cash.img = staging = 27CE877556D7A07853240D4C549ACE6F1426D16326A3EF197465D0C47E20DE1F**
- String/Etc.img 保持 A02BFB18（上轮补名未受影响）

## 2026-11-29 00:18 六项反馈修复
用户 6 图反馈，逐条处理：

①② tooltip 截断/超框（oracle-wz 实证根因）：
- 5064501/5064502（黑色/觉醒涅槃火焰）在 String/Cash.img **只有 name、无 desc 节点** → 上一版纯内容自适应 fillheight 对空 desc 塌缩成一条。修复：ItemTooltip.cpp set_item 加最小高度 MIN_H=BOX_Y+ICON_BOX_SIZE+14。
- 5062022（闪耀镜射魔方）desc 含字面量 `\r\n` + `#c..#` 颜色标记 → formatted 布局不认字面量 \r\n，整段不换行横向溢出。修复：set_item 预处理 desc，把字面量 `\r\n`→真 '\n'、剥 #c/#C/#s 标记，desc 宽度改正文满宽 FRAME_W-DESC_DX=180。
- **④ 名称上方加 ID**：ItemTooltip.h 加 `itemid_label` Text，draw 里画 "ID: <真实id>"（y=2）；名称下移 NAME_Y=18、图标框 BOX_Y=40 避免重叠。
③ 5000000（褐色小猫）图标：oracle-wz + nx_inspect 实测 Item.nx `Cash/0500.img/5000000/info/icon` 不存在，本地各客户端无 0500.img 来源 → 图标**显式预留**（上轮已补 name/desc，tooltip 文字已正常，图4 实锤）。
⑤ 装备对比窗：EquipTooltip.cpp:280 `BUILD_COMPARE_WINDOW=false` 是 2026-11-25 旧决定主动关掉右窗；用户本次"算了差值却没对比窗"是最新指示覆盖 → 改 true。主窗 statdeltas 差值保持不变。
⑥ 属性支持矩阵见下方答复（本次为问答+核实，未改属性代码；running s9 classes 18:32 含 0x175 尾部改动，字段序与客户端一致）。

构建部署：build_six_20261129.bat EXITCODE=0；tools/_deploy_six.ps1 独占探测 UNLOCKED → 备份 bak4 → 替换。
**live exe SHA = build = EC1C10FC8F766D5A5272C20F91EAB7690C563DC5924954939FD1A5FBDA9F57B0**（8秒后复核未回滚）。
String/Cash.img 保持 27CE8775、String/Etc.img 保持 A02BFB18。

## 2026-11-29 10:30 可移植项 padR/madR + 技能系统设计
用户拍板"可移植的移植，补全服务端和客户端逻辑"。
- 服务端链路已完整（子代理+实测）：CombatStatType.java:28/30 PAD_R/MAD_R → PotentialStatProvider.java:94-95 incPADr/incMADr → Resolver → CombatStatProfile.java:28/30 → 0x175 下发；CombatPanelStats.h:24-25 有 pad_r/mad_r。
- 客户端此前无显示位。本次补全：UIStatsInfo.h StatLabel 加 PAD_RATE/MAD_RATE；UIStatsInfo.cpp dets[] 加 row10（底图 layout_cn.json 有 dL_txt_10/dR_txt_10 标签位）、Text 初始化、v4_detail_rows 绘制列表、update_all_stats 从 cps.pad_r/mad_r 赋值（未 synced 显"-"）。
- build_port_20261129.bat EXITCODE=0；_deploy_port.ps1 部署。
- **live exe SHA = build = 7DD99F788983AC96CBC313FAAFC8516C9175D30C91585342048FAFFFCFE9568D**（8秒复核未回滚）。Cash.img=27CE8775 / Etc.img=A02BFB18 保持。

### 技能/被动 buff 属性系统设计（架构答复，未改代码）
服务端已有天然扩展点：CombatProfileService.java:23-34 注册 EXTRA_PROVIDERS（6 个 CombatStatProvider），:44-59 collect 聚合；CombatStatModifier.java:6-15 record(type,value,source,sourceId,priority) 支持来源追溯+优先级。
关键现状：BuffStatProvider.java:15-19、TalentStatProvider.java:12-16、SkillModProvider.java:11-17 均为**空占位**（返回空/0），正是自定义被动技能系统的接入点。
稳如泰山：StatEffect.java:564-568 已把 Hero/Paladin/DarkKnight 的 STANCE 写入 BuffStat.STANCE（服务端有 buff 数据），但 0x175 stance_prop 写死0、未从 buff 聚合 → 面板显示的是错位/占位值。
经验加成：Character.java:230 expRate=1、:4882 getExpRate()、:6635 等级加成 —— 与 CombatStat 体系是两套，需单独接。

## 剩余真机验收（用户侧）
- 重启客户端加载新 exe+Etc.img（登录器可能回滚 exe，重启后核对 live SHA 仍为 CA108C02...）。
- 真机确认：详细属性真值、图标落格、tooltip 显示「灵魂结晶/星星」、伤害乘区生效。
- 强化 UI 灰壳根因仍指向运行时资源后端（.nxcache/UI.nx 陈旧），未静态修复；若仍灰壳删 .nxcache 重建（Configuration.h:1211）后验。
- 服务端已在运行（19:09 起，含改动的 target/classes）；0x175/结算改动需服务端重启才完全生效。

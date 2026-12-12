# TMS282.5 宠物系统 IDA 逆向深挖（2026-12-09）

## 来源与基准声明
- 用户指令：「深入了解 282（MapleStory.exe pid=47500 port=13339）的完整过程」。pid=47500 是 IDA Pro 9.4，打开 `E:\MXD\反编译IDA\282MapleStory.exe.i64`（TMS282.5 x64，imagebase 0x140000000，hexrays ready），port=13339 是 ida-pro-mcp server。
- 282 是**高版本参考端**，仅作目标行为基准，非本端验收证据。
- 方法：REA→IDA 主路径 + 4 子代理并行 + 父代理逐行复核关键函数。全程只读，未 patch/rename/改 IDB。

## 坐实的证据（地址级）
### 1. 宠物动作状态机（父代理复核 sub_1445BF010 伪代码）
- `sub_1445BF010`@0x1445BF010：含日志 `"Pet%d Act : %s(%d)"`@0x1486c4488，`for(v13<34)` 状态循环，`sub_1445BEAC0(a1,v13,&v18)`取动作→`sub_1445BEE30`执行。
- `sub_1445BEAC0`@0x1445BEAC0：a2<9 查 qword_149ECDE20[9] 基础动作表，否则从 `*(*a1+504)+80` 按 a2-9 取。
- `sub_1445BEE30`@0x1445BEE30：`sub_1441B2040`取动作数据→`sub_1441A43B0`选1112/1120偏移表→执行。
- `sub_1445BECD0`@0x1445BECD0 前置检查；`sub_141CA8250` 批处理（giant/delay/all 修饰）。
- 大型状态机驱动：`sub_1417FEBC0`(CEffectPet 族，递归 while1)、`sub_1441A7BC0`(普通宠物姊妹)。调用链 `sub_145AC3590→sub_1417FC550/sub_14419E080→状态机驱动→动作状态机`。

### 2. 拾取过滤位运算（子代理 agent-5）
- `notPickupByPet` 字符串→掉落物模板对象 +0x60 bool（`sub_140A1F2A0`@0x140a1fed9）。
- 配置 mask getter `sub_140A05BC0`（pickupItem bit0 / pickupAll bit4 / ignorePickup bit3 / pickUpBlock 等）。
- 过滤位运算 `sub_142134EF0`@0x1421351c5 起：配置 mask 与掉落物属性 code（混淆校验 `sub_14043C6B0` 用 0xBAADF00D/ROR4）按位与/或，命中跳过。

### 3. 亲密/饱食度（子代理 agent-7，报告见 _xy_test_temp/pet_2825_report.md）
- **客户端侧不加亲密度**：`pet_closeness`@0x1481c0a40 getter `sub_140498C70` 只零初始化+写 vtable，无 +N；亲密 SID xrefs 全落数据段（本地化表）零代码消费；`pet_inc_tameness` 是埋点统计字段（事件枚举 case 0x2E），非加值函数。加值算法在服务端。
- 饱食度衰减由 16 个 config key 决定（MAX_SATIETY@0x146a9c02f、SATIETY_DEC_ON_TICK@0x146a9c260 等，`sub_146A9BF30` 加载），按 tick 扣减不在客户端显形。
- 升级阈值客户端无硬编码，大概率在服务端或 WZ(Pet.img growth)。

## 证据边界（拿不到就说拿不到，不编）
- 用户给的锚点 pet_target/CPet RTTI/SID_FOLLOW_LIMIT 全是数据，xref 断链：SID 表 0 xref、CPet RTTI 无 COL、函数全 strip 成 sub_。
- **跟随距离/阈值/跳跃/跨平台/朝向/foothold 寻路的具体代码与数值：未取得可核对证据**。四个子代理从字符串/RTTI/状态机多路径追查均断在 SID 数据表/虚表间接层。
- **拾取发包时机（到位才发 vs 发现即发）：静态无法确证**，需动态 hook（WSASend/send）观察拾取包触发时宠物坐标。
- 不能把"静态断链"说成"282 没有该逻辑"——可能是虚表间接调用/动态索引。

## 下一步（需换证据源或用户决策）
1. 动态调试：x64dbg 附加 282，对宠物移动/拾取包 handler 下断，观察发包时机与宠物坐标（skill 门禁：二进制行为取证）。
2. 换带符号 IDB / REA 动态抓包。
3. 若要用 282 行为改造本端，属重大架构改造，须先坐实跟随/拾取算法——当前证据不足，禁止想象开发。

## 声明
全部为静态 IDA 反编译证据（关键函数父代理复核），未真机发包验收、未动态调试。不记评分，未写 Mnemon。

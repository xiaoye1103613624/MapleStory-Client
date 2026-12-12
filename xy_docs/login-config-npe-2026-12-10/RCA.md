# LoginPasswordHandler NPE（getClientConfig writeString null）RCA（2026-12-10）

## 报错
```
NullPointerException: Cannot invoke "String.getBytes(Charset)" because "value" is null
 at ByteBufOutPacket.writeString(ByteBufOutPacket.java:79)
 at PacketCreator.getClientConfig(PacketCreator.java:1051)
 at LoginPasswordHandler.login(LoginPasswordHandler.java:128)
```
包0100=登录密码包，账号admin。

## 逐环验证（javap反编译运行class，非猜）
1. 运行 PacketCreator.class(15:12) getClientConfig：4个writeString前都调 `GameConfig.get("login",key,默认URL)`，字节码#886确认。
2. 运行 GameConfig.class 有两个重载：
   - `get(String,String,String)`（3String版）：字节码 `aconst_null` 作为第4参传给 `get(String,String,String,Object)` —— **把默认值丢成null**（bug）。
   - `get(String,String,Object)`（正确版）：valueProp为null时返回defaultVal。
3. getClientConfig第3参是String字面量("https://...") → 编译器选了3String坏重载 → 默认值被丢成null。
4. DB game_config 表 config_type='login' **0行** → getValueProp返回null → 坏重载返回null → writeString(null) → NPE。

## 归属
- **不是本会话DB写入导致**（我只改了inventoryequipment突破字段）。
- 是**服务端GameConfig的3String重载bug**（默认值丢成null），被并行会话今天新增的 `LoginPasswordHandler.java:128 getClientConfig补发` 触发——这条路径以前没走，握手阶段可能在别处下发。
- 空DB（login配置0行）是触发条件：若DB配了这4项，getValueProp非null，不回退默认值，不触发。

## 修复方案（服务端源码，需IDE重编译+重启服务端）
方案A（推荐，最小）：`PacketCreator.getClientConfig` 的4个get调用第3参强转Object，强制选正确重载：
`GameConfig.get("login","joinlink",(Object)"https://...")` —— 但要注意String是Object子类，强转Object后编译器选get(String,String,Object)，默认值正确传递。
方案B（治本）：修 `GameConfig.get(String,String,String)` 实现，把第3参默认值传给4参版而非null。
方案C（配置兜底）：DB game_config 插入4条login配置（joinlink/website/findid/findpass），让getValueProp非null绕开默认值路径——治标，不修bug。

## 待用户拍板
这是服务端源码改动+需IDE重编译+重启服务端；或临时用方案C插配置绕过。问用户选哪个再动。不改客户端。

## 真机未验
javap字节码+DB查询为静态实测；未改代码、未重启验证。

# 装备继承（传承卷轴 2538000）客户端闭环 — 2026-11-26

## 决策与范围

- 方案 A：双击 USE 背包卷轴 2538000「额外属性传承卷轴」先发开窗校验包，回包允许后才开继承窗。
- 照搬 197 语义：源装备由服务端 remove（源消失），客户端不自行处理物品，依赖服务端随后发的 `modifyInventory(true)`（已有 handler）。
- 严格按协议契约，未发明字段；未改服务端 / locale / DB；未改 UIEnhance / UIScrollQuality；UIItemInventory 仅加一个 case。

## 协议（服务端代理同步实现）

- C→S `OutPacket::Opcode::INHERIT_ACTION = 0x3797 (14231)`
  - `int mode`；mode=0(gpen校验)：`int scrollSlot`；mode=1(执行)：`int scrollSlot, int srcSlot, int decSlot`
- S→C `PacketSwitch::INHERIT_RESULT = 0x3798 (14232)`：`int mode, int code`
  - mode0：code0 可开窗；mode1：code 0成功/1无卷轴/2无源/3无目标/4错误

## 资源取证（orange-wz MCP，2026-11-26）

- 192 原生资源：`UI_004.wz / UIWindow3.img/Inheritance`，子节点 backgrnd/backgrnd2/backgrnd3/Bt_X/CheckBox0/Complete/Notice/backgrndcn（lead 已取证）。
- 本端 orange-wz MCP 探测（`tools/_probe_inherit_ui_20261126.py`，128B key + TSPHKw== IV，load_files exclusive=false → find_node → search_node）：
  - live `E:/MXD/BeiDou-Client-xy/Data/UI` 根 `find_node(UIWindow3.img/Inheritance)` 返回“节点路径不存在”；
  - `search_node(keyword=Inheritance)` 返回 `matches:[]`。
- 结论：本端 UI 根无该原生节点，ctor 判空降级通用壳（默认尺寸 + AreaButton + diag_once 记录 `inherit.no_img`），绝不崩。若后续资源入库 UIWindow3.img，窗口会自动加载原生背景与 Bt_X/Complete/Notice。

## 文件与关键行号

| 文件 | 行号 | 内容 |
| --- | --- | --- |
| `Net/Packets/InheritPackets.h` | 29/37/48 | `open(scrollSlot)` / `execute(...)` 工厂，ctor 写 mode 并挂 0x3797 |
| `IO/UITypes/InheritState.h` | 31/35/38/40 | result_seq / pending_scroll_slot / awaiting_open / set_result |
| `Net/Handlers/InheritHandlers.h/.cpp` | 46/57/72/77/80 | 8B 校验、mode0 code0 开窗、mode1 UIOk 反馈 |
| `IO/UITypes/UIInheritance.h/.cpp` | 64/75/81/91/127/166/207/214/247/268-272 | 资源探测与降级、Bt_X/Complete、拖放/SoftKey 选槽、execute、Enter/Esc |
| `IO/UITypes/UIItemInventory.cpp` | 942-953 | USE 分支 `case` 2538000：缓存 scrollSlot、发 open |
| `Net/OutPacket.h` | 386-391 | `INHERIT_ACTION = 14231` |
| `Net/PacketSwitch.cpp` | 52/509-512/946-947/1353 | include、enum 0x3798、emplace handler、opcode_msg |
| `IO/UIElement.h` | 321 | `INHERITANCE` 枚举（EnumMap 尺寸变化 → 整工程 Rebuild） |
| `IO/UI.cpp` | 523-524 | Esc 白名单登记 INHERITANCE |
| `Util/FeatureRegistry.cpp` | 19/140 | include + `@inherit` builtin |
| `MapleStory.vcxproj/.filters` | 412-413/865-868、605-608/1581-1590 | 源文件/头文件入工程 |
| `build_inherit_20261126.bat` | 全文件 | 隔离 obj + `/t:Rebuild` 全量构建 |

## 构建结果

- `build_inherit_20261126.bat`：`EXITCODE=0`；`build_inherit_20261126.log` 中 `error C` / `error LNK` / `fatal error` 计数 **0**。
- 产物：`build-inherit-20261126/MapleStory.exe`（5,971,456 字节）；链接输入含 `UIINHERITANCE.OBJ`、`INHERITHANDLERS.OBJ`。
- 仅既有 warning（C4005 USE_NX 重定义、C4505 未引用函数、LNK4098/LNK4099 等），非本次引入、非 error。

## 交互流程

1. USE 背包双击 2538000 → 缓存 `pending_scroll_slot = slot`、发 `open(slot)`（不发普通 USE_ITEM，不消费道具）。
2. S→C 0x3798 mode0 code0 → `InheritHandlers` remove 旧窗并 `emplace<UIInheritance>(scrollSlot)`；非 code0 仅记 WARN，不开窗。
3. 继承窗内：从 EQUIP 背包拖两件装备（第一件=源 src，第二件=目标 dec），或点选 EQUIP 槽后按 `1`/`2` 选 src/dec；窗口显示卷轴名（ItemData，缺名不造）与 src/dec 槽位。
4. `Complete` 按钮或 `Enter` → 若 scrollSlot/src/dec 均有效，发 `execute(scroll_slot, src_slot, dec_slot)`；未选齐仅状态栏提示。
5. `Bt_X`/`BtClose`/`Esc` 关窗。
6. S→C 0x3798 mode1 → `UIOk` 提示 code 0..4；成功后服务端 `modifyInventory(true)` 重建物品、源装备消失，由已有 handler 处理，本客户端不重复写物品逻辑。

## 诚实声明

- 本轮仅完成源码实现 + 构建验证 + orange-wz 资源取证；**未做真机点测**（无登录服务端联调、无双击/发包/收包的运行时验收）。
- 服务端代理提交 `416f69d240`（lead 提供）未在本端验证；协议字段按书面契约实现，未对实际服务端二进制/日志做发包校验。
- 未部署到 live 客户端目录；产物仅在隔离构建目录。

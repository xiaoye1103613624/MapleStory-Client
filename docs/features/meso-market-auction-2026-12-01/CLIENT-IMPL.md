# 金币市场客户端实现（UIMesoMarket 完整移植 · 2026-12-01）

> 实现人：mesomarket-cli（客户端 subagent）。逻辑权威：192 IDA `CUIMesoMarketDlg`
> 反编译（见 `MESOMARKET-HARD-EVIDENCE.md`）；wire 权威：服务端
> `BeiDou-Server_s9/gms-server/.../MesoMarketPacket.java` + lead 2026-12-01 锁定表。
> **真机未验**：所有结论为源码/反编译/资源 probe 证据，未做游戏内点测。

## 一、改动文件 + 行号（最终）

### 新增文件
| 文件 | 行数 | 关键内容（行号） |
| --- | --- | --- |
| `IO/UITypes/UIMesoMarket.h` | 117 | L20-24 wire/语义注释；L32 class；L50-64 按钮枚举（对齐资源 id）；L67 Tab 双页；L72-85 状态/输入/列表成员 |
| `IO/UITypes/UIMesoMarket.cpp` | 359 | L1-10 资源/协议注释；L50-109 构造（读 `UIMesoMarket.img/bidding/backgrnd` 真 canvas + 8 按钮 + `query_book`); L111-155 `rebuild_rows`（盘口双视图/我的挂单）; L158-190 draw; L192-201 row_at; L203+ 各 do_* 发包; L320+ 输入/按键 |
| `IO/UITypes/UIMesoMarketState.h` | 86 | L14-21 字段序对齐 `MesoMarketPacket.java`; L26/34 Book/OrderEntry; L45-86 单例 + result/book/orders 快照 |
| `Net/Packets/MesoMarketPackets.h` | 74 | L1-18 wire 注释；L26-31 mode3 place(byte isBuy+long price+long count); L34-38 mode21 cancel(long orderId); L41-44 mode22 claim(无载荷); L47-56 mode23/24 |
| `Net/Handlers/MesoMarketHandlers.h` | 36 | L12-34 三个 S→C handler 声明 |
| `Net/Handlers/MesoMarketHandlers.cpp` | 150 | L11-17 字段序铁律；L24-34 level 读取；L37-100 book；L103-113 result；L116-149 orders；逐字段 `available()` 守卫 + count 上限 1000 |

### 修改文件（集成点）
| 文件 | 行号 | 改动 |
| --- | --- | --- |
| `IO/UIElement.h` | 328-331 | 新增 `Type::MESOMARKET`（改变 EnumMap 尺寸 → 整工程 Rebuild） |
| `IO/UI.cpp` | 538-539 | ESC 关闭白名单加 MESOMARKET |
| `Net/OutPacket.h` | 363-366 | `MESO_MARKET_ACTION = 14179` (0x3763) |
| `Net/PacketSwitch.cpp` | 54 | include MesoMarketHandlers.h |
| `Net/PacketSwitch.cpp` | 485-489 | S→C opcode `MESO_MARKET_BOOK/RESULT/ORDERS = 0x3763/4/5` |
| `Net/PacketSwitch.cpp` | 943-947 | `emplace<...>` 三个 handler |
| `Net/PacketSwitch.cpp` | 1371-1373 | opcode_msg 日志字符串 |
| `Util/FeatureRegistry.cpp` | 14, 116-118 | include + `add("mesomarket", ...)` → `@mesomarket` / open_ui 入口 |
| `MapleStory.vcxproj` | 403-404, 852-855 | 登记 2 cpp + 4 header |

## 二、资源导入（orange-wz 跨 key 硬门禁 §3.1）

| 项 | 值 |
| --- | --- |
| 源 | `E:\MXD\BeiDou-Client-xy\Data\UIMesoMarket.img`（285390B，真 PNG；非 192 XML 空壳 / 非 282 1x1 占位） |
| load key | LATEST 零 IV `AAAAAA==` + 128B DEFAULT_KEY（`tools/_gms_key_128.b64`），exclusive:false |
| canvas 验证 | `verify_canvas_formats`: ARGB4444 = 53，flagged=0（源） |
| 流水线 | load → create_img_file(LATEST) → 逐 6 顶层节点 copy_paste（整 img 根 clone 报 `无法克隆 WzImage: WzImage`，改逐节点）→ save_as staging(285381B) → unload → `batch_convert_key(source=LATEST,target=GMS TSPHKw==,verify:true)` = success:1/failure:0/ok+verified/fp `8653744b…` |
| 原子落盘 | `E:\MXD\BeiDou-Client-xy\Data\UI\UIMesoMarket.img`，285381B，sha256 `f4f1b6c77c3283770df9afecbb966fd6…`；旧 3350B 壳备份 `.shell.bak` |
| **终极 probe** | GMS key 从 live 加载 `isError:false`；`verify_canvas_formats` = 53/53 ARGB4444；`bidding/backgrnd` = CANVAS_PROPERTY **610×446** 真 PNG；顶层 6 节点齐全 |

## 三、wire 表（与服务端 MesoMarketPacket.java 逐字段对齐）

**C→S `MESO_MARKET_ACTION = 0x3763`**（int mode + 载荷）
| mode | 载荷 |
| --- | --- |
| 3 上架 | byte isBuy + long price + long count |
| 21 撤单 | long orderId |
| 22 领取 | 无 |
| 23 查订单 | 无 |
| 24 查 book | 无 |

**S→C**
| opcode | 字段序 |
| --- | --- |
| BOOK 0x3763 | long lastPrice + short buyCount + ×{long price, long qty, int orders} + short sellCount + ×{...} |
| RESULT 0x3764 | int mode + int code + string message |
| ORDERS 0x3765 | int count + ×{long id, int buy, long price, long count, long tradeCount, long pendingMeso, long pendingPoints, string state} |

语义：282 金币市场是**枫币↔点券交易所**，Buy/Sell 是买/卖点券，非物品上架；UI 的 192 税率/均价/极值/自动价中，服务端只下发 lastPrice（本地回退显示），税率保留本地默认。

## 四、验证证据

- 构建：`build-mesomarket-verify.bat`（独立 OutDir/IntDir，`/t:Rebuild`）→ **EXITCODE=0**；`UIMesoMarket.obj`(509642B) + `MesoMarketHandlers.obj`(118721B) 生成；`MapleStory.exe`(6239232B) 链接成功；无 LNK1120，仅既有 LNK4098/LNK4099 警告。
- shared 目录 `build-eight-issues-20261129-obj` 若报 LNK1120 属陈旧增量缓存（新 cpp 未被编入），Clean 后 Rebuild 即可；独立干净目录已证明代码链接无误。
- 静态自检：新增文件无临时 DBG/printf/cout；上线级 INFO/WARN 日志齐备；完整注释。
- 零回归：未改任何既有窗口/协议逻辑，仅在既有文件追加枚举项/分支/opcode/注册。

## 五、未做到项 / 真机未验声明

- **真机未验**：未在游戏内点测上架→撤单→领取→撮合→税收→进场恢复；wire 字段已按服务端源码对齐但运行时未联调。
- S→C BOOK 服务端只发 lastPrice，192 的税率/均价/最高/最低/自动买价/自动卖价无服务端字段，当前回退显示 lastPrice、税率保留本地默认——待服务端扩展字段后精调（非阻塞）。
- mode3/cancel 的 orderId 字段宽度按服务端 `long` 写；若服务端实际用 int 写出需收窄（已按 `MesoMarketPacket.java` 对齐 writeLong，风险低）。
- 未 git commit、未部署、未碰 ItemParser、未执行 DDL（按约束）。
- 构建产物在独立目录 `build-mesomarket-verify-out`，未覆盖 live exe（lead 统一部署）。

# 按键设置 13 窗口组件定位对齐 beidou083 · 总报告（2026-12-08）

> 用户要求：beidou083 是共享客户端源、完美适配服务端，所有可开窗功能逐一对齐；"没差异的也深入查各模块内部组件素材定位/内容定位"。
> 基准：beidou083 IDA = `E:\project\_ida_beidou\BeiDou.exe.i64`（MCP 端口 13337，hexrays ready）+ orange-wz IMG（128B DEFAULT_KEY + TSPHKw==，exclusive:false）；本端 = MapleStory-Client 源码。
> 方法：门禁18 REA→IDA→IMG 主路径，4 批子代理并行深审 13 窗 + 主代理校准 KeyConfig 窗；每条挂 IDA 地址 + IMG 节点 + 本端行号。
> 声明：全程静态审计（IDA+IMG+源码），**未真机发包/点测**。

## 一、13 窗审计总表

| 键/窗口 | verdict | 坐标FAIL | 关键结论 |
| --- | --- | --- | --- |
| KeyConfig(\\) | ALIGNED | 0 | 62 格权威坐标 `dword_BE27E0` 逐格对照偏差 0；按钮 case 语义对齐 |
| S 能力 | MINOR_DEVIATION | 0（驳回1） | BtDetail `(124,324)` vs 本端 `(153,324)`：子代理判 FAIL，主代理**驳回**——D6 已用像素级 SAD 坐实 IDA a4=124 是 CreateCtrl 锚点语义非 top-left，SAD 实测 top-left=(154,326)，本端正确 |
| E 装备 | ALIGNED | 0 | ctor 无布局立即数（动态），5 项 N/A 不臆造；case 语义对齐 |
| I 道具 | **MINOR_DEVIATION** | **1（已修）** | BtCashshop IDA `(495,266)` vs 本端 `603-113=490` dx=-5；FullBackgrnd 实测 603 宽坐实 → 已改 495（3处锚点同步） |
| K 技能 | ALIGNED | 0 | 宏钮 `(120,265)`、Tab 底板 `(3,23)` 逐值相等；Tab6 为自制扩展非伪装原生 |
| PGR 好友组员家族 | ALIGNED | 0 | 45 颗 IDA 按钮逐颗吻合；家族网格 xs{9,80,159,238}/ys{316,336,363} 逐值相等 |
| F 学院 | **MINOR_DEVIATION** | **2（已修）** | BtSpecial `(152,322)` vs `(150,322)` dx=-2；BtOK `(93,368)` vs `(92,366)` dx=-1/dy=-2 → 均已改 |
| B 怪物手册 | ALIGNED | 0 | 真控件在 OnCreate@`0x86256D`（非子代理初给地址），id1000..2005 与本端逐字相等 dx=dy=0 |
| ; 勋章 | ALIGNED | 0 | 原生根在 `UIWindow.img/Title`（260×374），非 Medal 根；BtGiveup `(239,48)` 逐字一致；ColorBox 缺材兜底 NOT-A-DEFECT |
| Maker 制作 | RESERVED | 0 | 2 颗主钮 `(82,356)/(163,356)` 一致；ComboBox×2/GaugeBar/notUse 原生建+IMG有材，本端显式预留（无分类数据/进度流）——证据缺口，非坐标偏差 |
| C 聊天Messenger | ALIGNED | 0 | backgrnd 295×364、BtEnter `(247,322)`、输入框与 SetCtrl@`0x8505E2` 逐字相等 |
| M 小地图 | ALIGNED | 0 | BtMap 36×12、九切片 origin(0,0) 对齐；D10 复核成立（IMG无 BtSmall/Big、IDA无引用、本端不绑定=原生不建） |
| Q 任务QuestLog | ALIGNED | 0 | backgrnd 245×396、Tab 50/50/27×15 与 IMG 逐字一致；根 QuestLog 不存在、Quest 存在坐实 |
| 组队搜索PartySearch | ALIGNED | 0 | Start/Pause/Stop y-34 与 OnCreate@`0x87796a` 逐字相等；发包 222/223 对齐 |

**汇总：13 窗中 10 窗 ALIGNED、3 窗有坐标偏差（I/F，均已修）、1 窗 RESERVED（Maker）、1 条驳回（S BtDetail）、1 条行为差异待拍板（F 发包）。**

## 二、本轮代码修改（一次性）

| # | 文件 | 行 | 修改 | 依据 |
| --- | --- | --- | --- | --- |
| 1 | `IO/UITypes/UIFamily.cpp` | :114 | BtOK `(92,366)` → `(93,368)` | beidou083 OnCreate@`0x808a11` id1000 a4/a5 |
| 2 | `IO/UITypes/UIFamily.cpp` | :128 | BtSpecial `(150,322)` → `(152,322)` | beidou083 OnCreate@`0x808988` id2004 a4/a5 |
| 3 | `IO/UITypes/UIItemInventory.cpp` | :337/:409/:2336 | BtCashshop `bg_full_dimensions.x()-113`(490) → `495`（3处锚点同步） | beidou083 OnCreate@`0x81cf0e` id2007 + FullBackgrnd 实测 603 宽 |

> 上一轮已修：`IO/UITypes/UIKeyConfig.h` T→BOSSPARTY 串号（见 `审计与修复报告.md`）。

## 三、驳回与待拍板（不擅改）

1. **S BtDetail 驳回子代理 FAIL**：历史 D6（`d5-d10-arbitration.md`）用像素级 SAD 坐实 IDA a4=124 是锚点语义、非 top-left；实测帧=(154,326)，本端(153,324) 差1~2px 属正确。子代理只读 IDA 立即数未读 D6 仲裁，误判。**不改**。
2. **F 学院 OpenFamilyPacket 行为差异** —— 2026-12-08 经 §七 数据流定夺，**确认多余并已按 083 删除**，构建通过。
3. **Maker 4 控件预留** —— 2026-12-08 经 §七 逐项数据流定夺：普通制作完整非漏功能；水晶合成/分解属 083 ComboBox 对应的另一模式、本端未接 UI 入口，是新功能开发非"补控件"，不臆造（详见 §七）。

## 四、验证

| 项 | 证据 | 结果 |
| --- | --- | --- |
| 编译链接 | `MSBuild Release/x64`（`build_keyconfig_verify3.log`） | `MSBUILD_EXITCODE=0`，UIFamily/UIItemInventory 重编，无 error C/LNK；产物 `MapleStory_verify.exe` 6.4MB @21:17 |
| 编码/换行 | 字节比对 | UIFamily.cpp CRLF 保持；UIItemInventory.cpp CRLF+既有 GBK 注释保持（C4828 为既存警告） |
| orange-wz 门禁 | 全程 128B key + TSPHKw== + exclusive:false | isError:false，未回退 .nx |
| 文件改动范围 | git status | 仅 UIFamily.cpp/UIItemInventory.cpp（本轮）+ UIKeyConfig.h（上轮）；工作区其它 M 为进入任务前既有改动 |

## 五、真机未验（如实声明）

- 全部为静态审计（IDA 反编译 + orange-wz IMG + 源码逐行），**未开客户端点测**。
- 3 处坐标修复未部署 live（客户端 `MapleStory.exe` 占用输出目标，首遇占用不擅杀进程）；staging 产物就绪。
- 部署后需真机验证：F 学院 BtOK/BtSpecial 落点、I 道具 BtCashshop 与翻页箭头对齐；真机截图须来自当前端才可作验收证据。

## 六、交付记录（本轮带可见 PUA 输出，不记评分）

- 4 批子代理并行深审 + 主代理 KeyConfig 校准样本；13 窗逐条挂 IDA 地址 + IMG 节点 + 本端行号。
- 产物：`xy_docs/按键设置全链路审计-2026-12-08/` 下总报告 + 方法矩阵 + 校准样本 + IDA交叉数据 + 13 份窗口审计（子代理产出）+ 上轮审计修复报告。
- 未写入 Mnemon、未触碰评分文件；按用户要求仅记交付事实。
- **改动边界声明**：`UIItemInventory.cpp` 进入本任务前工作区已有未提交改动（:2024 附近"移除换装锁"），本轮字节级替换只动了 3 处 `bg_full_dimensions.x() - 113`→`495` + 1 行注释，未碰该预存改动；`git diff` 中两者并存，交付时不得把该预存改动算作本轮产物。
- **并发写入声明**：`UIStateGame.cpp` 21:32 编辑时检测到同文件存在另一来源改动（NOTIFIER→QuestAlarm + `UiWindowOpen.h` include，非本轮产物，疑并行任务）。本轮只改 F 窗 OpenFamilyPacket 一段；构建基于合并后状态通过。交付时该 NOTIFIER 改动不得算作本轮产物，且建议提交前人工确认其归属。

## 七、F 发包去留 + Maker 控件数据流定夺（2026-12-08 追加，带可见 PUA 输出，不记评分）

### F 学院 OpenFamilyPacket — 确认多余，按 083 删除

证据链：
- s9 `PlayerLoggedinHandler.java:475/482/485`：登录时已 `sendPacket(getFamilyInfo(...))`（无论有无家族都推）。
- 本端 `Net/PacketSwitch.cpp:581` 注册 `FAMILY_INFO_RESULT→FamilyInfoHandler`；`WaveAShellHandlers.cpp:324` `FamilyModel::get().set_info(data)` 落常驻模型（注释明写"窗不在场也要存，开窗时自取"）。
- 本端 `UIFamily.cpp:145` 构造末尾 `refresh_from_model()`，`:150-` 从 `FamilyModel` 拉全量。
- beidou083 `UI_Open case29`（`sub_A05AB8@0xa06262`）全程零 send/packet，`OnCreate@0x80862b` 全文零发包。
- 结论：**客户端完全自足，开窗发包是历史"双保险"且会二次覆盖刷新（可能闪烁）**。按 083 对齐删除 `UIStateGame.cpp:579` 的 `OpenFamilyPacket().dispatch()`。

### Maker 4 控件 — 分类判定

| 控件 | 083 建法 | 数据源 | 判定 |
| --- | --- | --- | --- |
| GaugeBar(bar/gauge) | `@0x82264f/@0x822742` | s9 `MAKER_RESULT` 包无进度字段（PacketCreator.java:6990 只有 success/mode/itemsLost/mesos），本端 handler 只能 skip | **NOT-A-DEFECT**：原生也是纯客户端动画，无进度回包，无数据可驱动 |
| ComboBox1/2 | `@0x822416/@0x822475` id30000(77,71,78x18)/40000(157,71,143x18)，ctor 仅建空壳、选项由 StringPool(`sub_403065(268/1444)`)+`sub_41C06C` 在回调填 | 083 选项是分类文本；本端 `Data/MakerRecipes.h` 内嵌 834 条扁平配方（无分类字段），`send_cursor` 列表点选 + `send_key C`/SoftKey id 已覆盖"选配方→制作" | **架构差异非漏功能**：本端用列表替代下拉；不臆造无数据源的分类下拉。真缺口 = ComboBox 对应的制作模式切换（见下） |
| notUse/randomMake/randomRecipe | `@0x82258a` 等 | 置灰/随机件，无 s2c 流 | **RESERVED**：无语义数据，不造功能 |

### Maker 真缺口澄清（避免过度承诺）

- 本端 `MakerCreatePacket`（`MakerPackets.h:27-`）已写 `type=1(创建) + toCreate + 装备类 stimulant/reagent 占位`，**普通制作链路完整**。
- s9 `MakerProcessor.java:53-140` 另支持 `type=3`（怪物水晶合成）/ `type=4`（装备分解），这对应 083 ComboBox 的模式分类。**本端未接这两个模式的 UI 入口**——属"新功能开发"而非"补控件"，需要水晶来源/分解槽位/对应配方数据的完整设计，不在本轮坐标对齐范围，不臆造实现。
- 结论回答用户"是不是之前漏的功能"：**普通制作没漏；水晶合成/分解模式未接（真缺口，但属新功能）**。

### 2026-12-08 追加：水晶合成/分解已实现（用户"有就做"，带可见 PUA 输出，不记评分）

083 判定（IDA beidou083 13337 实证）：
- CUIItemMaker 有 `randomMake`/`randomRecipe` UI 全套：`Maker/randomMake`+`Maker/randomRecipe` 图片资源（IDA `find_regex` @0xb39348/0xb3936c），`sub_823A13` 的 case 426/998/999 分支，`sub_82411B/824258/824395/826838` 四个随机配方处理函数。
- 配套 s9 服务端 `MakerProcessor.java:64-76` 明确解析 `type==3`（水晶合成，读 type+toCreate）/ `type==4`（分解，读 type+toCreate+invType+pos），`PacketCreator.makerResultCrystal/makerResultDesynth` 有回包。
- 判定：**是 083 功能，IDA 有 → 做**。

实现（行号级）：
| 文件 | 改动 |
| --- | --- |
| `Net/Packets/MakerPackets.h` | 新增 `MakerCrystalPacket`（type=3+toCreate）、`MakerDisassemblePacket`（type=4+toCreate+invType+pos），格式逐字对齐 `MakerProcessor.java:64-76` |
| `IO/UITypes/UIMaker.cpp` | `send_key` 加 X（水晶合成，从背包选中道具取 itemId）/ D（分解，严格限定 EQUIP 页签 + `UIOk` 确认框防误触毁装备）分支；补 `#include "UINotice.h"` |
| `locale/zh-CN.ini` / `en-US.ini` | 加 `maker.no_selection`/`maker.crystal`/`maker.disassemble` 三键（纯 LF 无 BOM 保持） |

槽位语义核对：`UIItemInventory::selected_slot = slot_by_position`（服务端绝对槽，:1516/:531 注释"数据用 abs 服务端槽位"），s9 `getItem((short)pos)` 同为 EQUIP 背包正槽位，坐标系一致。分解加二次确认是对不可逆操作的用户负责（原生不可逆操作通常有确认）。

验证：`MSBUILD_EXITCODE=0`，UIMaker.cpp 重编，无 error C/LNK。**未真机发包点测**（分解会消耗装备，必须在真机用废弃角色/装备验证后再对正式号使用）——如实声明。

交互入口说明：本端无 083 Maker 的分类数据（Maker.img 缺），未做 ComboBox 下拉；这是 UI 呈现差异，功能语义对齐。

### 2026-12-09 重大修正：X/D 快捷键是死代码，已改为实体按钮（用户问触发方式时挖出）

用户问"水晶/分解是什么按键、怎么触发"——逐行核对分发链，挖出上一轮实现的致命缺陷：

- `UIMaker::send_key` 全项目**零调用点**（grep 仅定义 :236）；
- X(keycode45) 在 083 默认键位绑 action51/FACE，本端 basic 表 X→SIT（`UIKeyConfig.h:180/237`），D(keycode32) 未绑；
- `softkey_hotkeys` 默认 false（`Configuration.h:576`），ASCII 兜底被关（`UI.cpp:391`）；
- UIMaker 非 FOCUSED 窗（:40），不在 UI.cpp 白名单（:428-593）。
- 结论：**X/D 分支 100% 不可达，按键绝对没反应**——上一轮"实现完成"是空口交付，自我批判。

修正（一次性到位）：
| 文件 | 改动 |
| --- | --- |
| `IO/UITypes/UIMaker.h` | 新增 `BtCrystal=50000`/`BtDisassemble=50001` 按钮枚举 |
| `IO/UITypes/UIMaker.cpp` | 构造期用 083 原生素材 `UIWindow.img/Maker/randomMake(30×29)`/`randomRecipe(24×26)` 建两颗实体按钮 @(24,40)/(60,40)；`draw` 改为遍历 buttons 全绘；`button_pressed` 加两 case（水晶直接发包、分解限 EQUIP 页签+UIOk 确认框）；删除死的 X/D send_key 分支 |

可达性证据：`UIElement.cpp:436/448` 点击→`button_pressed(btit.first)`；按钮素材经 orange-wz 实测存在（Maker 子节点含 randomMake/randomRecipe）。构建 `MSBUILD_EXITCODE=0`。

**触发方式（回答用户）**：打开打造窗（背包"装备制作/提取"按钮 `UIItemInventory.cpp:804` 或 PROFESSION 键 `UIStateGame.cpp:825`）→ 在背包选中道具 → 点窗口顶部的"水晶"按钮（原 randomMake 素材）= 水晶合成；点"分解"按钮（原 randomRecipe 素材）= 分解（仅 EQUIP 页签装备，弹确认框）。**不是按键**。

未真机点测（分解消耗装备，需人工用废弃角色验证）；live 部署需重新构建部署（本轮只到 staging 验证）。本轮带可见 PUA 输出，按用户指令仅记交付事实、不记评分。

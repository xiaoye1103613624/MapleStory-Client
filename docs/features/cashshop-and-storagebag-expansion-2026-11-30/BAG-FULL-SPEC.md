# 收纳背包 · 原始参考完整功能规格 + 本端差距（BAG-FULL-SPEC）

> 文档性质：**READ-ONLY 深挖产物**。本文只描述两份原始参考文档与其配套源码里的客观事实，不作任何想象性补齐。
> 生成时间：2026-12-02。用户已修 7 轮仍失败（"扩展背包前面的问题全存在，根本不具备一个背包完整功能，分类标签什么没有"），本文作为**彻底重做的唯一事实依据**。
> **真机未验声明**：本文所有结论均来自**源码/文档/贴图二进制的静态逐字取证**，未做任何真机点测、未发包验证。凡标"真机未验"处，禁止当作验收通过。
> PUA SKILL.md（`C:\Users\11036\.agents\skills\pua\SKILL.md`）探测结果 **NOT_FOUND**，按会话已注入的 PUA 核心（证据驱动/逐字读原文/禁臆造/穷尽）执行。

## 0. 证据清单（逐字读完，带行数）

| # | 文件 | 行数 | 逐字读完 | revision/备注 |
| - | - | - | - | - |
| E1 | `E:\MXD\扩展改动\收纳背包\README.md`（主版/per-account） | 628 | ✅ L1–628 | 8d6df52c… |
| E2 | `E:\MXD\扩展改动\收纳背包\StorageBag_Repair\README.md`（Repair/per-character） | 298 | ✅ L1–298 | 11d46b21… |
| E3 | `E:\MXD\扩展改动\收纳背包\client\storagebag.cpp` | 1290 | ✅ L1–1290 | 6221bd55… |
| E4 | `E:\MXD\扩展改动\收纳背包\server\BagWindowHandler.java` | 194 | ✅ L1–194 | 19f81b0f… |
| E5 | `E:\MXD\扩展改动\收纳背包\server\OreStorage.java` | 467 | ✅ L1–467 | 5044c067… |
| E6 | `E:\MXD\扩展改动\收纳背包\server\{Ore,Scroll,Chair,Cash}BagCommand.java` | 各 69 | ✅ 各 L1–69 | — |
| E7 | 7 个 tab PNG 二进制头（IHDR） | — | ✅ | 尺寸见 §3 |
| E8 | 本端 `IO\UITypes\UIBagWindow.h` | 256 | ✅ L1–256 | 8e59d0e9… |
| E9 | 本端 `IO\UITypes\UIBagWindow.cpp` | 915 | ✅ 关键段 L1–183、L355–434 + grep 全量定位 | 6ebf9e0c… |
| E10 | 本端 `Net\Handlers\BagWindowSync.h` | 78 | ✅ L1–78 | 4b60c4c5… |
| E11 | 本端 `Net\Packets\BagPackets.h` | 97 | ✅ grep 全文（action 0–7） | — |

**两套参考协议是不同产品形态，不可混用**：主版 = per-account（4 分类 Ore/Scroll/Chair/**Cash**，opcode 0x113/0x176，World 缓存）；Repair 版 = per-character（4 分类 Ore/Scroll/Chair/**Mount**，opcode 0x3724/0x3725，无 World 改动，含 128+ 条目 Organize 丢档修复）。本端（E8/E10/E11）采用的是 **0x3724/0x3725 + action 0–7**，即在协议栈上对齐 **Repair 版**，但分类却是 5 类（Equip/Use/Setup/Etc/Cash），与两套参考的 4 类都不一致。

---

## 1. 完整功能清单（逐条，参照 README）

### 1.1 主版 E1（per-account）功能

| 编号 | 功能 | 出处（行号） | 说明 |
| - | - | - | - |
| A01 | F9 热键 / 背包窗口 BAG 按钮打开 | E1:4-5, 587-590 | 单一窗口实例，F9 或 BAG 按钮 toggle |
| A02 | 四分类 tab：Ore/Scroll/Chair/Cash | E1:7-10, 264-265 | `bagKind` byte 0=ore 1=scroll 2=chair 3=cash |
| A03 | 每 tab 独立 per-account 背包，200 槽 | E1:12, 620-621 | 容量列 slots/scrollSlots/chairSlots/cashSlots 默认 200 |
| A04 | 拖拽存入（从角色背包拖入） | E1:14, 626-627 | 原生 drag manager |
| A05 | 拖拽取出 / 双击 / 右键取出 | E1:15 | 三种取出方式 |
| A06 | sort/merge 按钮（合并同类堆叠） | E1:16, 608 | 复用原生 `UIWindow.img/Item/BtSort` |
| A07 | 实时搜索框 + 原生 tooltip | E1:17, 601 | 搜索框烘焙在美术里，文字绘制其上 |
| A08 | 记住窗口位置 | E1:17 | 关闭后重开回到上次位置 |
| A09 | 自动收集（`@orebag on` 等） | E1:18, 322-323 | 拾取时自动入对应包 |
| A10 | 背包整理 sort-sweep（整理时顺带入包） | E1:18, 443-493 | `autoSendToBag` |
| A11 | 服务端权威 + 每次操作后全量快照 | E1:20-22, 67-70 | 客户端只发请求，服务端回 `bagWindowSnapshot` |
| A12 | 持久化到原生 `inventoryitems` 表 | E1:21-22, 541-545 | 无该表迁移；仅加 1 张 `orestorages` + 4 个 characters 列 |
| A13 | 等级 15 gate 仅原生 storage 路径有，自定义窗 1 级可用 | E1:624-625 | `sendStorage` 有 gate，窗口路径无 |
| A14 | 分类过滤器 `is*BagAllowed` | E1:170-200 | 见 §1.3 |
| A15 | 4 个 GM0 命令 @orebag/@scrollbag/@chairbag/@cashbag | E1:316-323, E6 | `[store|on|off]`，无参=打开 |
| A16 | ItemFactory 类型 10/11/12/13（account=true） | E1:117-130 | OREBAG/SCROLLBAG/CHAIRBAG/CASHBAG |
| A17 | 椅子分类覆盖 setup 301 全类 | E1:132-142 | `itemId/10000 == 301` |
| A18 | World.java 四个 per-account 缓存 | E1:202-268 | account{Ore,Scroll,Chair,Cash}Storages |
| A19 | `PacketCreator.bagWindowSnapshot` wire 格式 | E1:270-294 | 见 §4.2 |

### 1.2 Repair 版 E2（per-character）功能

| 编号 | 功能 | 出处（行号） | 说明 |
| - | - | - | - |
| B01 | 单一滚动窗口 + BAG 按钮打开 | E2:4 | — |
| B02 | 四分类（tab）：Ore/Scroll/Chair/**Mount** | E2:6-11 | Mount = `itemId/1000 == 1902 or 1912` (EQUIP) |
| B03 | 每包 200 槽，行为等同普通背包 | E2:13-14 | per-character 持久化（按 characterid） |
| B04 | 拖拽入/出 + 堆叠合并 | E2:13-16 | — |
| B05 | Auto-collect 开关（拾取自动入包） | E2:15 | `BtAuto` 四态按钮 |
| B06 | 实时名字搜索 | E2:15 | live name search |
| B07 | Organize（合并+紧凑）按钮 | E2:16 | 对应 `mergeStacks()` |
| B08 | 无 World.java 改动 / 无 per-account 缓存 | E2:18-20 | 登录时角色各自加载 4 个包 |
| B09 | 协议 0x3724 / 0x3725 | E2:92-93, 286-294 | action 0=OPEN 1=WITHDRAW 2=DEPOSIT 3=MERGE 4=SET_AUTO 5=MOVE（**注意：README 头与 §283 段 action 编号有差异，见 §4.1**） |
| B10 | ItemFactory 类型 10/11/12/13（account=false） | E2:76, 95 | 10=ore 11=scroll 12=chair 13=mount |
| B11 | `BtAuto` 四态 UI + `tabCash` 复用为第 4 个 MOUNT tab | E2:194-201 | tab 美术复用，改文案需重绘 |
| B12 | 右键存入（slotlock.cpp） | E2:142-156 | Ctrl+右键锁槽；普通右键在包打开时=存入 |
| B13 | **Organize 丢档修复**：`byte slotLimit` → `int`，200 槽 >127 时溢出 | E2:205-280 | `StorageInventory.java` 3 处 + `OreStorage.mergeStacks()` 空包保险 |
| B14 | 快照多一个 `byte autoFlag`（包尾） | E2:293 | `count×[short slot·itemInfo]·count×[short qty]·byte autoFlag` |
| B15 | `Bag` 节点必须位于 `UIWindow.img/Bag`，几何以 `backgrnd 207×248` 为准 | E2:167-182 | 只导 Bag 子属性 |

### 1.3 四分类定义（两套对照）

| 分类 | 主版 E1 规则 | Repair 版 E2 规则 | 冲突 |
| - | - | - | - |
| 0 Ore | `ItemConstants.makerItemIds` 集合（E1:150-167，约 100+ 个 400xxxx/401xxxx/402xxxx/425xxxx/426xxxx maker ID），`isOreBagAllowed` = 集合包含（E1:175-177） | 同 `makerItemIds` 集合（E2:8, 96） | 一致 |
| 1 Scroll | `itemId/10000==204` 或 白卷 `2340000`（E1:180-185） | 同（E2:9） | 一致 |
| 2 Chair | `itemId/10000==301` setup 全类（E1:138-142, 188-190） | 同（E2:10） | 一致 |
| 3 Cash / Mount | `ItemInformationProvider.isCash(itemId)`（type5 或 WZ cash flag）（E1:192-195） | **Mount**：`itemId/1000==1902 or 1912` EQUIP（E2:11） | **第 4 类语义不同**；E2:200 明说第 4 tab 复用 tabCash 美术 |
| 4 — | 无第 5 类 | 无第 5 类 | 本端多出第 5 类（见 §5） |

四类互斥（E1:198-200：椅子 type3 setup，cash 椅 type5 归 cash 包）。

---

## 2. UI 布局规格表（每个组件：贴图资源名 + 尺寸 + 相对坐标 + 间距 + 颜色）

几何权威来源：**E3 storagebag.cpp 常量段 L268–323**，背景美术权威 **E1:601 / E2:189（backgrnd 207×248）**。所有坐标为**窗口局部像素**，窗口左上 (0,0)。

### 2.1 窗口总体

| 组件 | 资源名（WZ 路径） | 尺寸 | 相对坐标 | 证据 |
| - | - | - | - | - |
| 窗口背景 | `UI/UIWindow.img/Bag/backgrnd`（本端导入为 `UI/Bag.img/Bag/backgrnd`） | 207×248 | (0,0)，含标题条、5×5 格井、红色分隔线、搜索框凹槽 | E1:601; E2:189; E3:278-279, 830; 本端 E9:80-87 |
| 窗口初始位置 | — | — | 水平居中 `(screenW-207)/2`，y=110；有记忆则回记忆位 | E3:755-765 |
| 标题条 | — | 高 20 | y=0..20，拖拽区；tab 紧接其下 | E3:280 |
| 窗口层级 | — | z=10 | `CWnd::CreateWnd(...,10,1,...)` | E3:783 |

### 2.2 物品网格

| 参数 | 值 | 证据 |
| - | - | - |
| 列数 | 5 | E3:272 |
| 可见行数 | 5 | E3:273 |
| 可见格数 | 25 | E3:274 |
| 总容量 | 200 槽 | E3:275, E1:620 |
| 总行数 | 40 | E3:276 |
| 格尺寸 | 31×31 | E3:283 |
| 列间距（pitch） | 36 | E3:284 |
| 行间距（pitch） | 34 | E3:285 |
| 网格左上 | (8, 50) | E3:286-287 |
| 图标偏移 | DX=0；按底对齐 bottom-baseline=cell-1=30 | E3:288-289, 848 |
| 第 v 格矩形 | `left=8+col*36, top=50+row*34, right=left+31, bottom=top+31` | E3:639-644 |
| 末行格底 | 50+4*34+31 = **217** | E3:296 |

### 2.3 tab 条（用户明确说"分类标签什么没有"，重点）

| 参数 | 值 | 证据 |
| - | - | - |
| tab 命中行 y 范围 | 22..40 | E3:314 |
| 4 个 tab 命中 x 范围 | {8–56, 56–104, 104–152, 152–200}（各 48 宽） | E3:315-316 |
| 白字标签 blit x | {24, 64, 116, 165} | E3:317 |
| 标签绘制 y | `kPillTop + (kPillH-5)/2 = 21+(19-5)/2 = 28`（5px 高标签居中于 19px pill） | E3:320-323 |
| pill（底板）顶 y | 21 | E3:320 |
| pill 高 | 19 | E3:321 |
| pill 内缩 | 2（左右各 2） | E3:322, 836 |
| pill 资源 | `UI/Basic.img/Tab2/{left,fill,right}{0,1}`；**`*1`=选中/粉，`*0`=未选/灰**，9-slice：左盖+横向拉伸 1px fill+右盖（左右盖宽实测取纹理 width） | E1:609-614; E3:425, 480-492, 500-505 |
| 标签白字资源 | `Bag/tabOre`, `Bag/tabScroll`, `Bag/tabChair`, `Bag/tabCash`（**仅 ON 态白字被加载**） | E3:495-498; E1:602 |
| OFF 态实现 | 主版 cpp **不加载 `tab*Off`**；未选 tab = 灰色 pill + **同一张白字贴图**（E3:834-838 对所有 k 一律 `BlitA(m_pTabOn[k],...)`）。Repair 版另提供 `tab{Ore,Scroll,Chair,Cash}Off` 4 张独立 OFF 字贴图 | E3:495-498, 834-838; E2:190-194 |
| 选中反馈 | 点击 tab → `SwitchTab(kind)`：切 `m_activeKind`、滚动归零、清搜索、隐藏 tooltip、`play_ui_sound(L"BtMouseClick")`、`SendBagReq_Open(kind)`、重绘 | E3:527-538; E3:928-930 |

### 2.4 搜索框

| 参数 | 值 | 证据 |
| - | - | - |
| 资源 | 背景凹槽烘焙在 `backgrnd` 内（美术自带），无独立贴图 | E3:299, 828-830 |
| 矩形 | L=8, R=199, Top=222, Bot=242（宽 191，高 20） | E3:300-303 |
| 文字起点 | (6, 227) | E3:304-305 |
| 最大字符 | 32 | E3:306 |
| 字体 | `Dotum 11`，颜色 `0xFF202020`（深灰），文字绘制用 `m_pFontDk` | E3:787-797, 899-906 |
| 提示文案 | 按 tab：`"Search ores..." / "Search scrolls..." / "Search chairs..." / "Search cash items..."` | E3:902-905 |
| 光标 | 聚焦且 `(GetTickCount()/500)&1==0` 时画 1×12、色 `0xFF202020`；x = 6 + len*6 | E3:908-912 |
| 结果计数 | 过滤时右侧 DrawText，x = 199 - 字数*6 - 6 | E3:913-918 |
| 输入规则 | 只接受 a-z/A-Z→小写、0-9、空格；Esc=清空并失焦、Enter=失焦、Backspace=删一字；中文搜索本端另用 UTF-8 字节子串（本端 E9:32-49） | E3:591-619 |

### 2.5 按钮

| 组件 | 资源名 | 尺寸 | 相对坐标 | 状态 | 证据 |
| - | - | - | - | - | - |
| sort/merge（标题条） | `UI/UIWindow.img/Item/BtSort/{normal,pressed,mouseOver}/0`（原生红色 12×12） | 12×12 | (173, 5) | pressed>hover>normal | E1:608; E3:309, 427, 508-511, 889-892 |
| close | `Bag/BtClose/normal/0`, `Bag/BtClose/mouseOver/0` | 12×12 | (187, 5) | normal/mouseOver | E1:603; E3:310, 426, 506-507, 894-895 |
| inventory BAG 开包按钮 | `Bag/BtOreBag/{normal,pressed,mouseOver,disabled}/0`（自定义 ~25×12，origin (19,6)） | ~25×12 | 角色背包窗局部 (97, 6)，在 BtFull(125,6) 左一格 | 4 态，CCtrlButton，id=0x8888，click code=0x64，hover=0x65 | E1:604, E3:1177-1183, 1238-1246 |
| Auto 按钮（Repair 版） | `Bag/BtAuto`（SubProperty 4 态） | 未给出 | 未给出 | 4 态 | E2:197 |

### 2.6 滚动条

| 参数 | 值 | 证据 |
| - | - | - |
| 资源 | `UI/Basic.img/VScr4/enabled/{prev0,next0,base,thumb0}`（原生蓝色） | E1:610; E3:513-516 |
| 宽 | 15 | E3:292 |
| x | 186（col5 结束 183 之后） | E3:291-293 |
| y 顶/底 | 50 / 217 | E3:295-296 |
| 箭头高 | 13 | E3:294 |
| thumb 最小高 | 20；源图 thumb 高 25，cap=6 三段拉伸 | E3:297, 874-885 |
| 轨道 | 从顶+13 到底-13 | E3:625-626, 870 |
| thumb 几何 | `thumbH = span*5/TotalRows`（下限 20，上限 span），`travel=span-thumbH`，`top = origin + travel*scroll/MaxScroll` | E3:623-638 |
| 拖拽/滚轮/箭头 | 头 13px=上滚，尾 13px=下滚，中段 thumb 可拖；滚轮每格 ±1；任何 item drag 期间锁滚动 | E3:937-943, 977-983, 1018-1022, 223-227 |

### 2.7 金币条

**原始主版 cpp 未绘制任何金币条 / meso UI**（`OreStorage.meso` 字段存在 E5:70, 123, 165-170, 438-440，但 `storagebag.cpp` 的 `Draw()` E3:820-920 全文未画金币）。Repair README 的功能清单也无金币条。**"金币条"不是参考扩展的功能**——若本端存在金币相关绘制，属本端自行扩展，重做时按"参考无此组件"处理。

### 2.8 字体/颜色汇总

| 用途 | 字体 | 颜色 | 证据 |
| - | - | - | - |
| 堆叠数量数字 | `UI/Basic.img/ItemNo/{0..9}`（白字黑描边，无底框），格底左对齐上移 | — | E3:430-431, 517-524, 849-858 |
| 搜索文字/包标签 | Dotum 11 | 0xFF202020 | E3:787-797 |
| 拖拽图标层 | 44×44，z=9999，color=0xFFFFFFFF | — | E3:145, 180-188 |

---

## 3. 分类 tab 贴图规格（尺寸与命名规律，权威=E7 二进制 + E2:188-201）

### 3.1 PNG 实测（读 PNG IHDR 大端，字节偏移 16–23）

| 文件 | 宽×高 | 字节数 | 命名规律 | 证据 |
| - | - | - | - | - |
| `tabOre.png` | 39×12 | 968 | `tab<Kind>` = 选中态白字 | E7 |
| `tabOreOff.png` | 39×12 | 942 | `tab<Kind>Off` = 未选态字 | E7 |
| `tabScroll.png` | 38×12 | 945 | 同上 | E7 |
| `tabScrollOff.png` | 38×12 | 908 | 同上 | E7 |
| `tabCash.png` | 42×12 | 991 | 同上 | E7 |
| `tabCashOff.png` | 42×12 | 975 | 同上 | E7 |
| `tabChair.png` | 38×12 | 921 | 同上 | E7 |
| **`tabChairOff.png`** | **参考目录中不存在** | — | 7 个 PNG 里缺此一个 | E7 目录清单 |

- Repair README E2:190-194 明确列出：`tabOre 39×12 / tabOreOff 39×12 / tabScroll 38×12 / tabScrollOff / tabChair 38×12 / tabChairOff / tabCash 42×12 / tabCashOff`——**文档声称 8 张，实际目录只有 7 张，缺 `tabChairOff.png`**（重做时须显式处理：补齐或复用）。
- 命名规律：`<贴图基名>`（选中）与 `<贴图基名>Off`（未选）成对；宽度按文字长度不同（Ore 39、Scroll 38、Chair 38、Cash 42），高度统一 12。
- **尺寸冲突（必须在重做时裁决）**：主版 E1:601-602 与 E3:495-498 只要求 4 张白字贴图（未标尺寸），Repair E2:190-194 与 E7 给出 39/38/38/42×12；而**本端** E8:9-11 注释称其 live `Bag.img` 的 `tabOre/tabScroll/tabChair/tabCash (+Off)` 实测仅 **17×5 / 33×5 / 25×5 / 23×5**，判定为"5px 高小图标，非底板，且只有 4 个语义不符"。两者测量对象可能不同（本端测的是导入 `Bag.img` 的极简节点；E7 测的是参考包独立 PNG）。**这是 7 轮反复失败的关键证据矛盾点**：重做前必须用 orange-wz MCP 逐节点核对 live `Bag.img/Bag/tab*` 的真实尺寸与节点内容，禁止凭任一单方声明开发。

### 3.2 tab 创建/切换/OFF-ON 契约（E3）

1. **加载**（`LoadSprites`, E3:493-525）：`m_pTabOn[0..3] = LoadSprite("UI/UIWindow.img/Bag/tab{Ore,Scroll,Chair,Cash}")`；**只加载 ON 态**；pill 6 张 `Basic.img/Tab2/{left,fill,right}{0,1}`；close 2 态；BtSort 3 态；VScr4 4 件；ItemNo 10 数字。
2. **绘制**（`Draw`, E3:832-838）：对每个 k：
   - `sel = (k==m_activeKind)`；
   - `DrawTabPill(dst, kTabHitLeft[k]+2, (kTabHitRight[k]-kTabHitLeft[k])-4, sel)` → 选粉(`*1`)/未选灰(`*0`)；
   - `BlitA(dst, m_pTabOn[k], kTabLabelX[k], kTabLabelY)` → **所有 tab 都画同一白字，无单独 OFF 字色**。
3. **切换**（`SwitchTab`, E3:527-538 + `OnMouseButton`, E3:928-930）：命中 `m_rcTab[k]`（x 见 §2.3、y 22..40）→ 若 `k!=m_activeKind`：更新 kind、滚动归零、清 last-click、清搜索、隐藏 tooltip、播放 `BtMouseClick`、发 `SendBagReq_Open(kind)`（action=0, bagKind=k）、重绘。
4. **Repair 版差异**：提供独立 `tab*Off` 贴图，语义上 OFF 态应有独立灰字贴图；具体切换绘制代码在 `StorageBag_Repair/client/storagebag.cpp`（本轮未逐字读，列为**待补证据**）。

---

## 4. 交互契约（每个包字段与状态机）

### 4.1 opcode / action 定义（两版对照）

| 版本 | C→S opcode | S→C opcode | action 定义 | 证据 |
| - | - | - | - | - |
| 主版 E1/E3 | `0x113` CP_BagWindow | `0x176` LP_BagWindow | cpp 常量只有 0=OPEN 1=WITHDRAW 2=DEPOSIT 3=MERGE（E3:262-263） | E1:44-53; E3:260-265 |
| Repair E2 README 头 | `0x3724` | `0x3725` | `0=OPEN 1=WITHDRAW 2=DEPOSIT 3=MERGE 4=SET_AUTO 5=MOVE`（E2:286-288） | E2:283-294 |
| 服务端 E4 实现（主版协议） | `BAG_WINDOW` | `BAG_WINDOW` | `REQ_OPEN=0, REQ_WITHDRAW=1, REQ_DEPOSIT=2, REQ_MERGE=3`（E4:40），**无 SET_AUTO/MOVE** | E4:40, 61-80 |
| 本端 E11 `BagPackets.h` | `0x3724` action | `0x3725` snapshot | 0=open, 1=withdraw, 2=deposit, 3=merge, 4=move, 5=auto_collect, 6=sort, 7=expand | E11:28-91 |

**重要冲突**：Repair README（E2:287-289）把 4=SET_AUTO、5=MOVE；本端 E11 把 4=MOVE、5=AUTO_COLLECT，且额外有 6=SORT、7=EXPAND。服务端 E4（主版）只认 0–3。**任何重做必须以服务端实际 handler 的 switch 分支为准，先解开这三层编号冲突。**

### 4.2 请求包（C→S）逐字段

| action | 字段序列（按发送顺序） | 证据 |
| - | - | - |
| 0 OPEN | `byte action=0` · `byte bagKind` | E3:366-370; E4:62-63 |
| 1 WITHDRAW | `byte action=1` · `byte bagKind` · `short srcSlot` | E3:371-377; E4:64-68 |
| 2 DEPOSIT | `byte action=2` · `byte bagKind` · `short srcInvType` · `short srcInvPos` | E3:378-384; E4:69-73 |
| 3 MERGE | `byte action=3` · `byte bagKind` | E3:386-391; E4:75-77 |
| （本端 4 MOVE） | `byte action=4` · `byte kind` · `short from` · `short to` | E11:61-67 |
| （本端 5 AUTO） | `byte action=5` · `byte kind` | E11:69-73 |
| （本端 6 SORT） | `byte action=6` · `byte kind` | E11:75-79 |
| （本端 7 EXPAND） | `byte action=7` · `byte kind` | E11:81-86 |

### 4.3 快照包（S→C）逐字段

| 版本 | 字段序列 | 证据 |
| - | - | - |
| 主版 E1/E4 | `byte respType=1(RESP_SNAPSHOT)` · `byte bagKind` · `short count` · `count×[short slot + addItemInfo(p,item,true)]` · `count×[short qty]` | E1:274-294; E4:86 |
| Repair E2 | `byte 1 · byte bagKind · short count · count×[short slot·itemInfo] · count×[short qty] · byte autoFlag` | E2:291-294 |
| 本端 E10 `BagWindowSnapshot` | `kind(int8) · slotLimit(int16) · items[](slot,itemId,quantity,cash) · atCapacity(bool 追加包尾)` | E10:22-37, 7-11 |

**注意**：主版 `addItemInfo(p,item,true)` 的 `zeroPosition=true` 省略 position 字段，客户端读前置的 `short slot` 当槽位（E1:275-278）；E3 解析器 `HandleBagSnapshot` 读 `kind`→`count`→逐项 `short slot` + `RawDecodeItem(pkt)`（共享包 offset）→尾部 `short qty[]`（老服务端无此块则 qty=0，前向兼容）（E3:1032-1076）。

### 4.4 交互状态机（客户端 E3）

| 交互 | 触发 | 行为 | 状态/守卫 | 证据 |
| - | - | - | - | - |
| 双击取出 | 同一格两次左键 ≤ `GetDoubleClickTime()` | `Withdraw(slot)` → action1 | `s_bAwaitingSnapshot=true` 冻结网格 | E3:944-955, 707-713 |
| 右键取出 | `WM_RBUTTONDOWN` 命中格 | `Withdraw(slot)` | 同上 | E3:958-960 |
| 拖拽取出 | 左键按下 armed（>16 px² 位移升级为引擎 drag）→ `BeginItemDrag`（44×44 图标，source type=2，slot 写 +0x1C）→ 释放时 `CDraggableItem::OnDropped` hook：源=本窗且落在窗外 → `Withdraw(srcSlot)` | `s_bItemDragging`、`ScrollLocked()` 期间锁滚动 | E3:675-705, 984-999, 1104-1133 |
| 拖拽存入 | 角色背包 item 拖到本窗（pTo=本窗 handler 或窗口）→ `OnDropped` hook 发 `SendBagReq_Deposit(kind, srcA=invType, srcB=invPos)` | 同上 | E3:1124-1130 |
| 存入校验（服务端） | action2 | invType 合法、pos 1..slotLimit、item 非空、`Character.bagAccepts(kind,itemId)`、未满 → lock→removeFromSlot→copy→toggleKarma→storeMerge；失败回滚 addFromDrop | E4:138-184 |
| 取出校验（服务端） | action1 | slot 范围内、唯一物品已持有检查、checkSpace → takeOut → toggleKarma → addFromDrop；失败 store 回滚 | E4:98-136 |
| 搜索 | 搜索框聚焦后逐字符 → `RebuildFilter`/`NarrowFilter` → `m_display[]` 紧凑表 → `DisplaySlot(g)` 映射；`TotalRows()` 按过滤数算 | `SearchChar` 仅 a-z/0-9/space | E3:540-584, 591-619 |
| sort/merge | 点 BtMerge → action3 → 服务端 `OreStorage.mergeStacks(c)`（StorageInventory mergeItems+sortItems+紧凑）→ 快照 | `s_bAwaitingSnapshot` | E3:931-933; E5:410-425 |
| tooltip | hover 格 → `GW_ItemSlotBase*`（快照解码缓存）→ `ShowItemToolTip` | `m_nTtKey` 去重，切 tab/拖拽时 HideTip | E3:658-665, 1005-1014 |
| F9 / BAG 按钮 | `CField::OnKey` hook 检测 VK_F9 下降沿 → `ToggleBags()`；BAG 按钮 `CUIItem::OnChildNotify` id=0x8888 code=0x64 → `ToggleBags()` | 单例 `ms_pInstance` | E3:1078-1100, 1264-1273 |
| 快照落地 | `CClientSocket::ProcessPacket` hook 匹配 0x176 → respType==1 → `HandleBagSnapshot` 填 `g_bag[kind]`、清 `s_bAwaitingSnapshot`、窗口不存在则按 kind 创建 | 尾部 qty 块可选 | E3:1135-1154, 1029-1076 |

---

## 5. 本端当前实现 vs 规格的差距表（逐条标"有/错/缺"）

对照：E3/E1/E2 参考 vs 本端 E8(`UIBagWindow.h`)/E9(`UIBagWindow.cpp`)/E10(`BagWindowSync.h`)/E11(`BagPackets.h`)。

| # | 规格项（参考） | 本端实现 | 判定 | 行号证据 |
| - | - | - | - | - |
| G01 | 4 分类（Ore/Scroll/Chair/Cash 或 Mount） | 5 分类 `KINDS=5`（Equip/Use/Setup/Etc/Cash） | **错** | 参考 E1:7-10/E2:6-11；本端 E8:71, E9:51-54 |
| G02 | 第 4 类 = Cash（主版）或 Mount（Repair） | 第 4 类 = Etc，第 5 类 = Cash | **错** | E9:51-54 |
| G03 | tab 贴图 = `Bag/tabOre|Scroll|Chair|Cash` + Off 态（39/38/38/42×12） | 不用参考 tab 贴图；改用 `UI/Item/New/Tab0|Tab1` 底板 + `Item/Tab/disabled|enabled` 文字烘焙贴图 | **错（资源体系完全不同）** | 参考 E3:495-498/E2:190-194；本端 E8:9-11, E9:107-127 |
| G04 | tab 位置：命中 x{8,56,104,152}/w48，y22..40；pill 顶21/高19/内缩2；标签 y28 | 底板 `tab_plate_pos(i)=(5+i*34,24)`，34×18；文字 plate+(3,1) | **错（坐标/尺寸/间距全不同）** | 参考 E3:314-323；本端 E9:66-71, 367-373 |
| G05 | 4 tab（每 48 宽，覆盖 8..200） | 5 tab（每 34 宽，覆盖 5..175），右侧 175..200 空 | **错** | 同上 |
| G06 | tab 选中态：粉色 pill(`Tab2*1`) + 白字；未选灰色 pill(`Tab2*0`) + 同白字 | TwoSpriteButton(New Tab0 灰/Tab1 粉) + enabled/disabled 文字（白/灰字） | **错（选中反馈机制/颜色语义不同）** | 参考 E3:425, 480-492, 834-838；本端 E9:116-131, 367-373 |
| G07 | tab 点击 → `SwitchTab` 发 action0 OPEN + 清搜索/tooltip + 播声 | `button_pressed` 的 BT_TAB0..4 分支切 kind 并重拉 | **有（机制）/错（5 类、无独立 OFF 贴图）** | 参考 E3:527-538；本端 E9:849-866 |
| G08 | 窗口 207×248 | 207×248 | **有** | 参考 E3:278-279；本端 E8:69-70 |
| G09 | 背景 `Bag/backgrnd` 207×248 | `nl::nx::UI["Bag.img"]["Bag"]["backgrnd"]`，缺失回退 Item/backgrnd 再退 ColorBox | **有（主路径）** | 参考 E1:601；本端 E9:80-98 |
| G10 | 网格 5×5、格 31、pitch 36/34、左上 (8,50) | COLS=5/ROWS=5/CELL=31/PITCH_X=36/PITCH_Y=34/GRID=(8,50) | **有** | 参考 E3:272-287；本端 E8:72-79 |
| G11 | 原生 VScr4 滚动条 x=186,y50..217，thumb 三段拉伸 | `Slider(4, Range(50,205), 188, 1, 1)`，theirs x=186→本端 x=188，底 217→205 | **错（x 偏 +2，上界收窄 12px）** | 参考 E3:291-297；本端 E9:153-176 |
| G12 | sort/merge = `Item/BtSort` 红钮 12×12 @(173,5) | 四操作按钮 AUTO/SORT/MERGE/EXPAND = 无贴图 AreaButton + 自绘文字 @x{91,115,139,163},y4,22×13 | **错（资源/位置/形态均不同）** | 参考 E3:309, 508-511；本端 E9:56-64, 132-141, 419-434 |
| G13 | close = `Bag/BtClose/normal,mouseOver` 12×12 @(187,5) | `MapleButton(Bag.img/Bag/BtClose, Point(WIN_W-16,3))` = @(191,3) | **错（x 偏 +4，y 偏 -2）** | 参考 E3:310, 506-507；本端 E9:143-151 |
| G14 | 搜索框矩形 (8,199,222,242)，文字 (6,227)，Dotum11 0xFF202020 | `Textfield(A11M, LEFT, BLACK)` @y≈222..242（E8:15, E9:182-183 构造） | **有（位置近似）/待核（字体/颜色与坐标细节）** | 参考 E3:299-306；本端 E8:15, E9:182-183 |
| G15 | 拖拽入/出原生引擎 drag（CDraggableItem source type=2） | `BagItemIcon : Icon::Type` + UIStateGame::drop_icon 路由 | **有（机制不同但功能方向存在）** | 参考 E3:675-705, 1104-1133；本端 E8:121-152 |
| G16 | 双击取出 | `doubleclick()` → WITHDRAW | **有** | 参考 E3:944-955；本端 E8:87-90 |
| G17 | 右键取出（Repair 版右键存入） | `rightclick()` → WITHDRAW（本端方向） | **有（方向差异已在 .h:96-99 明示）** | 参考 E3:958-960/E2:142-156；本端 E8:96-99 |
| G18 | 搜索过滤（名字+id，ASCII） | `fold_ascii` + 字节子串 + itemid 兜底，支持中文 | **有（超集）** | 参考 E3:540-559；本端 E9:30-49 |
| G19 | tooltip 原生 item tooltip | `show_slot_tooltip` 走 UI::show_item/show_equip | **有** | 参考 E3:658-665；本端 E8:180-185 |
| G20 | 服务端权威、每动作回全量快照 | `BagWindowSync` 队列 + `apply_snapshot` | **有** | 参考 E1:20-22；本端 E10:39-77, E8:110-111 |
| G21 | 快照字段 `kind/count/slot/itemInfo/qty` | 本端 `kind/slotLimit/items(slot,itemId,qty,cash)/atCapacity` | **错（字段体系不同）** | 参考 E1:274-294/E2:291-294；本端 E10:22-37 |
| G22 | action 0–3（服务端）/Repair 0–5 | 本端 0–7（多 MOVE/AUTO/SORT/EXPAND） | **错（服务端只认 0–3，4–7 无对应 handler）** | 参考 E4:40, 61-80/E2:286-288；本端 E11:28-91 |
| G23 | 记住窗口位置 | `UIDragElement<PosBAGWINDOW>` Setting 保存 | **有** | 参考 E3:343-347, 802-804；本端 E8:188-191 |
| G24 | 关闭按钮 12×12 两态 | MapleButton 四态 | **有（超集）/坐标错** | 同 G13 |
| G25 | 金币条 | 参考无此组件 | **缺（本端不应有）/不适用** | 参考 Draw E3:820-920 无金币绘制 |
| G26 | `tabChairOff.png` 存在 | 参考目录缺该文件 | **缺（参考资料本身缺）** | E7 目录清单 vs E2:192-194 |
| G27 | live `Bag.img/Bag/tab*` 尺寸 39/38/38/42×12 | 本端实测 17×5/33×5/25×5/23×5 | **错（尺寸证据冲突，须 orange-wz 复核）** | E7 vs 本端 E8:9-11 |
| G28 | 每包 200 槽 | 本端默认每类 5 格、扩 5 | **错（容量模型与服务端不一致）** | 参考 E1:620/E3:275；本端 E8:16-17, E9:400-405 |

### 差距根因（Owner 视角，一句话）

> **7 轮返工的根因不是"少画了一个 tab"，而是从第一轮起就把"参考扩展的 4 分类 + tab 贴图体系 + 207×248 原生几何"替换成了"主背包 5 分类 + Item/New Tab 体系 + 自造 action 4–7"——底层坐标系、资源体系、协议编号三层同时分叉，任何单点补丁都只会让差距漂移，不会收敛。**

---

## 6. 修复任务分解（有序，端到端闭环）

> 以下为**基于原始文档的彻底重做**顺序；每步先证据、后改动、再验证。禁止跳过证据核对直接编码。

### 阶段 A — 证据裁决（阻塞后续，必须先做）

1. **A1 分类裁决**：向用户确认本端要 4 分类（严格按参考）还是保留 5 分类（产品变更）。**推荐严格按参考 4 类**（用户明确"自定义扩展功能严格按原始文档开发"）。
2. **A2 协议裁决**：用 orange-wz/服务端源码确认本服务端 `BagWindowHandler.java` 实际 action 分支（0–3？还是含 4–7？）与 opcode（0x113/0x176 还是 0x3724/0x3725？）。统一 E2:287 vs E11 的 4=SET_AUTO/MOVE 冲突。
3. **A3 tab 贴图复核**：用 orange-wz MCP 逐节点核对 live `Bag.img/Bag/tabOre|Scroll|Chair|Cash(+Off)` 的真实尺寸/节点内容，裁决 E7(39/38/42×12) vs 本端 E8:9-11(17×5 等) 的冲突；确认 `tabChairOff` 是否需补。
4. **A4 服务端包样本**：抓一份真实 `bagWindowSnapshot` 字节（或读服务端 `PacketCreator` 实现），确认 wire 是否含 `qty[]`/`autoFlag`/`slotLimit`/`atCapacity`，避免客户端字段体系继续猜。

### 阶段 B — UI 资源（按 §2/§3 规格，原生几何）

5. **B1 切回 4 tab 资源体系**：`Bag/tab{Ore,Scroll,Chair,Cash}(+Off)` 白字贴图 + `Basic.img/Tab2` 粉/灰 pill，弃用 `Item/New/Tab0|Tab1` + `Item/Tab/disabled|enabled`（对应 G03/G04/G06）。
6. **B2 tab 布局对齐**：命中 {8,56,104,152}/w48、y22..40；pill 顶21/高19/内缩2；标签 y28、x{24,64,116,165}（G05/G04）。
7. **B3 滚动条对齐**：x 186→（本端 188 改 186）、上界 205→217（G11）。
8. **B4 按钮对齐**：sort/merge 用 `Item/BtSort` 13 态 @(173,5)；close 用 `Bag/BtClose` @(187,5)；AUTO/EXPAND 若产品确需，另定位置但不得占用标题条参考位（G12/G13）。
9. **B5 搜索框/字体对齐**：矩形 (8,199,222,242)、文字 (6,227)、Dotum11 0xFF202020（G14）。

### 阶段 C — 协议与交互（按 §4 状态机）

10. **C1 统一 action 编号**：客户端发包与服务端 handler 对齐（先解决 A2），删除无服务端分支的 4–7 或补齐服务端（G22）。
11. **C2 快照字段对齐**：按 A4 实测重写 `BagWindowSync.h` 解码与 `apply_snapshot`（G21）。
12. **C3 容量模型对齐**：每包 200 槽（参考）vs 本端每类 5 格——按 A1 结论统一（G28）。
13. **C4 交互回归**：双击/右键/拖拽入出/search/sort/merge/tooltip 逐项对照 §4.4 状态机验收（G15–G19）。

### 阶段 D — 验证与归档（红线：无证据不报完成）

14. **D1 静态验证**：改完跑客户端 build + 服务端 `mvn clean package`，贴输出。
15. **D2 真机验收**：F9/BAG 开包、4 tab 逐一切换（截图证明 tab 贴图/位置/选中态）、拖拽入出、搜索、sort/merge、close/重开位置记忆——**每项须真机截图 + 发包/收包日志**；未真机点测则逐项标"真机未验"，禁止宣称完成。
16. **D3 资料归档**：把 A1–A4 裁决结论、orange-wz 节点证据、真机截图写入本功能 `evidence/`，更新 `README.md`，防止第 8 轮再次失忆。

---

## 附录 · 本轮未逐字读的关联文件（诚实边界）

- `StorageBag_Repair/client/storagebag.cpp`：本轮只按任务指定的主版 `storagebag.cpp`（1290 行）逐字读；Repair 版 cpp 的 tab 切换绘制代码未逐字读（§3.2 第 4 点标为待补证据）。
- `db/storagebag.sql` / `StorageBag_Repair` 的 SQL 与 Java 全量：本轮未逐字读，功能清单以 README 描述为准。
- 本端服务端 `BagWindowHandler.java`（BeiDou-Server_s9 侧）：本轮未读，A2 需补。

**以上未读项不构成"已排除"，重做前必须补齐证据。**

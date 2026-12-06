# 融合外观 UIAnvilDialog 重写 + S→C 外观链 — 实现交付（2026-11-30）

> 任务：按 UI-AUDIT-2026-11-30 §2 全 9 项，一次性闭环。用户已拍板「借用相似窗资源重绘」。
> 证据：契约 `fusionanvil-contract.md`（357 行）+ 审计 `UI-AUDIT-2026-11-30.md:18-25` + orange-wz 实证。
> 结论：源码/配置证据完整，编译 EXITCODE=0；**真机点测/抓包未做**（如实声明）。

## 1. 资源实证（orange-wz MCP，GMS 128B key / IV TSPHKw==）

| 用途 | 节点 | 实测 |
|---|---|---|
| 窗背景 | UIWindow2.img/ItemProtector/backgrnd | 178×179 ARGB8888，origin(0,0) |
| OK 四态 | ItemProtector/BtOk | normal/pressed/disabled/mouseOver，各 40×18 |
| Cancel 四态 | ItemProtector/BtCancel | 同上，各 36×18 |
| Exit | UiAssetResolve::close_btn()（Basic.img/BtClose） | 12×12（ItemProtector 无 BtExit，等价实现） |
| 槽位底 | ColorBox 描边格 + ItemData::get_display_icon | ItemProtector 无独立槽底，等价实现 |

083 live 无原生 Synthesizing 资源（UIWindow.img/UIWindow2.img 均无该节点）——已在 .h 头注释写明，避免后来者误判。

## 2. 改动文件 + 关键行号

### 2.1 主窗（重写）
- `IO/UITypes/UIAnvilDialog.h:1-30` 资源口径/文档注释；`:61` ensure_open；`:66` 按钮枚举；`:72-73` 186×195；`:80-81` 槽矩形（契约:143-144）；`:89` SlotItem。
- `IO/UITypes/UIAnvilDialog.cpp:56` ensure_open；`:71` ctor（借资源加载）；`:158` validate（四类校验）；`:205` fill_from_selection（点选）；`:259` send_icon（拖放）；`:282` refresh_buttons（OK 点亮）；`:293` apply_packet（音效+发包+提示）；`:337` draw；`:374` update；`:384` send_cursor；`:394` send_key；`:409` button_pressed。

### 2.2 S→C 外观链（最小改动，全带默认值 0）
- `Character/Inventory/Equip.h:56` 构造末位 anvil_item_id；`:121` getter；`:147` 成员。
- `Character/Inventory/Equip.cpp:47` 构造初值；`:200` getter。
- `Character/Inventory/Inventory.h:79` add_equip 末位参数；`Inventory.cpp:147,152` 签名 + 透传。
- `Net/Handlers/Helpers/ItemParser.cpp:226-232` 按 `recv.length()>=4` 门控 read_int（**禁用 available()**），:232 透传。
- `Character/Player.cpp:326-357` change_equip：`visual_item_id = anvil ? anvil : item`（:336 定义，:350/:355 应用）。

### 2.3 双击入口
- `IO/UITypes/UIItemInventory.cpp:1016-1021` CASH 分支 `item_id==5900000` → `UIAnvilDialog::ensure_open(slot)`（该文件 GBK，用字节安全插入保持编码）。

### 2.4 包格式（未改）
- `Net/Packets/FusionAnvilPackets.h:15-22` short cashSlot | int 5900000 | short skin | short base（保持契约序）。

## 3. 审计 9 项逐条闭环

| 项 | 状态 | 落地方式 |
|---|---|---|
| 1 双槽窗 | ✅ | 借用 backgrnd + 两槽描边格 + get_display_icon 图标；槽矩形:80-81 按契约；send_icon:259 |
| 2 四态按钮 | ✅ | try_maple_btn 加载 ItemProtector BtOk/BtCancel 四态；OK 点击 UIElement.cpp:447 自动播 BUTTONCLICK（apply_packet:293 键盘路径补播）；Exit 走 close_btn |
| 3 装备选择/校验 | ✅ | 拖放 + 点选双入口；validate:158 四类校验全过才 set_state NORMAL（:282） |
| 4 结果展示 | ✅ | 原生 UIOk 成功/四类拒绝提示（apply_packet:293） |
| 5 发包 cashSlot | ✅ | 双击带 slot 入窗（UIItemInventory.cpp:1016），侧栏入口自动 find_item(CASH,5900000)，不再写死 0 |
| 6 S→C 外观链 | ✅ | Equip/Inventory/ItemParser/Player 四文件全链路，契约门控读 int |
| 7 双击入口 | ✅ | UIItemInventory CASH 分支精确 id 拦截（保留侧栏入口 FeatureRegistry.cpp:92） |
| 8 尺寸 186×195 | ✅ | .h:72-73；借用底板 178×179 拉伸，比例差 <5%，注释写明 |
| 9 资源注释 | ✅ | .h:1-30 写明「借用 ItemProtector，live 无原生 Synthesizing」 |

## 4. 编译验证

```
cd /e/project/MapleStory-Client && cmd.exe /c "build-eight-issues-20261129.bat"
EXITCODE=0  (_anvil_build3.log:4707)
```
- 我改的 8 文件零 error、零 warning；产物 `build-eight-issues-20261129/MapleStory.exe` 21:10 落盘。
- 首次跑曾遇 `UIWindowCashShop.cpp:492 GREY` 错误——并发代理热改中间态，重跑消失，非本任务文件。

## 5. 等价实现与剩余风险

- `anvil` 专用音效本端 UI.img 无 leaf → 复用 BUTTONCLICK（注释写明）。
- ItemProtector 无 BtExit/backgrnd1/SubTitle → Exit 走 Basic.img/BtClose，槽底用 ColorBox（注释写明）。
- 真机点测/抓包未做：按用户惯例如实区分源码证据与真机验收。建议真机验证：双击 5900000 开窗 → 拖同部位两件 → OK → 服务端扣 skin+现金道具 → base 外观变 skin → 换线/重登外观仍在。

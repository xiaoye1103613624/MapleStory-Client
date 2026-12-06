# 四 UI 全修交付（2026-11-30 21:24）

> 用户"全修"+追加七彩棱镜。四块并行审计→重写→统一集成。当前端截图为验收证据。全量为源码+编译证据，未真机点测。

## 已部署
统一全量 Rebuild EXITCODE=0（合并后），产物 `c6f0504c0e408bb8f132819bf1e2f27cf2feb90b904222b328fd72716c851940`，live SHA 实时核对 T+8s 一致，备份 `_backup_4uifull_20261130_212442\`。

## 四块落地摘要
### 1. 商城 UIWindowCashShop（WINDOW-AUDIT.md 7类）
- 一级类别：画 CSTab/Tab/N 508×78 贴图带作底板；二级 name/count 分行（GREY笔误已修DARKGREY）。
- 余额从左上(12,8)移到 footer y=466；商品格画 CSList/ItemIcon 72×72 白格 + CSList/Base 200×80 灰条、图标居中进白格、售价落灰条 y=62。
- **预览没背景真凶**：Range(0,182) 方向反（=右裁182剩30px），改 Range(0,0),Range(0,0)。
- 购物车文字保持格子区标题位（未强改）。

### 2. 美容院 UIBeautySalon（契约 1-6，beauty-impl）
- 占位图用 disableSlot/disableHM-FM-SM + 契约坐标(+30,+29)；6槽 std::array<CharLook,6> avatar 按 tab 覆写 hair/face/body + set_action("stand") + sp+(63,90)，外观 hash 变化重建。
- 槽位显式 SLOT_X={9,138,268}/SLOT_Y={47,204} + 第二行错位+16；String/Eqp.img 名字+自适应字号（Skin 跳过）。
- BtMain 单按钮 saved?Apply:Save 互斥 + 四态；Delete 仅 saved + 二次确认浮层；CASH find_item(5920000) 取 pos 传写解锁。
- 未做到：二段式按下/抬起（本端 Button 框架 UIElement.cpp:433-450 单点派发无 LBUTTONUP），已注释并用 button_pressed 等价触发。

### 3. 七彩棱镜 UIColorPrism（prism-impl）
- 补 enabled/prev0-2/next0-2 六帧：Texture[3] 三态 Button（复用 UIItemInventory HScrArrowButton 范式）+ 6 页签状态机 + 环绕翻页；locale tab0-5。
- 预览脚点 236→242 + draw_preview 独立快照正名；UIOk=UINotice 原生等价；track 保留 ColorBox 并固定引用 six-fixes:20。
- 边界：6页签"按目标发包"未实现——服务端 ColoringPrismHandler.confirm() 只收真实装备 itemId，不收 hair/face/skin/skill sentinel，强发会 reject；注释+README 双写，不臆造协议。

### 4. 融合外观 UIAnvilDialog（anvil-impl，用户拍板借资源）
- 借 ItemProtector backgrnd 178×179 + BtOk/BtCancel 四态，双槽（契约:143-144）、拖放+点选填槽、四类校验、OK 才点亮、UIOk 提示、cashSlot 从 CASH find_item(5900000) 取（不写死0）。
- S→C 外观链：Equip anvil_item_id 成员+getter、Inventory add_equip 默认参数透传、ItemParser.cpp:226-232 门控 read_int（recv.length()>=4）、Player change_equip 用 anvil?:item 视觉 id；全带默认值0旧服零回归。
- 双击入口 UIItemInventory.cpp:1016-1021（5900000→ensure_open，GBK字节安全）。
- 等价：anvil 专用音效→BUTTONCLICK；ItemProtector 无 BtExit→close_btn。文档 fusionanvil-implementation-2026-11-30.md。

## 诚实边界
- 全部源码+编译证据，**未真机点测/未抓包**。需用户当前端截图逐块复验：商城7类观感、美容院6槽角色/名字/按钮、棱镜翻页箭头、融合外观双槽+结果+服务端扣道具+换线重登。
- 两个降级如实保留：美容院二段式（框架限制）、棱镜多目标发包（服务端不支持）。
- 3个 subagent 各自单TU编译过 + 我统一集成 Rebuild EXITCODE=0；并发中间态笔误（ColorBox.h/EquipSlot.h/GREY）均已修。
- 未 git commit。

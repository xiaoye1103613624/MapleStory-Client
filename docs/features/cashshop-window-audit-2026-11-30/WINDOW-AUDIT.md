# 窗口商城（UIWindowCashShop）排版审计（2026-11-30，READ-ONLY）

> 用户提供当前端真机截图（当前端验收证据），列7类排版问题。审计对象=UIWindowCashShop（窗口商城方案C），不是 UICashShop（独立场景）——截图里的 "N items"/"购物车0/20" 文字**唯一来源**是 UIWindowCashShop.cpp。
> 全部为源码/配置证据；真机为截图证据；本轮未点测/未跑客户端。

## 顶层根因
UIWindowCashShop.h:94-117 一整组 constexpr（WND_W=760/CELL_X0=12/CELL_Y0=98/CART_X0=569/PREVIEW_X=562…），注释自认"来自参考包 cashshopwnd.cpp:585-906 实测坐标"，运行时零处读节点 origin。**关键澄清**：cashshop_img_nodes.tsv 1188行 origin 全 None、CashShop.img_runtime.json 主要节点无 origin——原生 v83 靠 CCtrlTab/CCtrlButton 立即数定位（r01-angel-native-cashshop-facts.md:52-58）。所以正确表述是"自定义常量值与自绘坐标错"，不是"漏读 WZ origin"。旧文档 LAYOUT-TOOLTIP-AUDIT.md:5-21 的✅自排除真机验收，与截图冲突，不作依据。

## 逐条问题 → 代码位置 → 差距 → 修复
| # | 截图问题 | 代码位置 | 原生/应有 | 修复 |
|---|---|---|---|---|
| 1 | 一级类别排版错 | UIWindowCashShop.cpp:438-457 自绘 Text chips 起点(12,26)，按字宽+12横排 | CSTab/Tab/1..9 508×78贴图带(TSV:1048-1056)+Selector(59,485) | 改用 CSTab/Tab/N 贴图按8等分定位，命中区对齐贴图亮块 |
| 2 | 二级类别+"N items"挤一坨 | cpp:459-477，`:471-473` cat_name+" "+count+" items"，字宽+8累加，y=62 | 服务端INDEX/TAXONOMY数据，无原生文本节点 | name/count分行或固定列宽+分隔，count独立右对齐 |
| 3 | 点券/抵用在左上 | cpp:532-541 balance 画在 position+(CELL_X0=12,8)=(12,8) | 底栏 CSStatus 区（UICashShop.cpp:481-483 在 y546/562/578） | 移到 footer band，三币种独立右对齐+图标 |
| 4 | 图标没在白格中 | cpp:480-529 格子(12,98)86×88，图标 scale+origin 算坐标，但**没画 ItemIcon/Base 白格底图** | CSList/ItemIcon 72×72(TSV:497)、CSList/Base 200×80 | 每格先画白格底图，图标按72×72 origin居中 |
| 5 | 售价不在灰矩形 | cpp:518-520 price画在 cell+(CELL_W/2,60)，未画底层灰条 | CSList/Base 200×80 含灰色价格条 | 先画 CSList/Base 打底，price 对齐灰条 y 带 |
| 6 | 购物车文字错位 | cpp:561-566 "购物车N/20"在(569,304)格子上方的上方；BtCart按钮在(665,469) | 文字应与 BtCart 同位 | 文字移到 BtCart 附近或购物车格标题位 |
| 7 | **预览没背景（真凶坐实）** | cpp:543-550 加载 Base/Preview/0..2(212×165)成功，但 draw 传 Range(0,0),(0,PREVIEW_W=182) | Texture.h:44 draw(args,vertical,horizontal) + GraphicsGL.cpp:925-928：Range 是"从两侧各裁掉多少"，Range(0,182)=右侧裁182只剩30px | 改 Range(0,0),Range(0,0) 全画后用 DrawArgument scale 缩放到182宽 |

## 待修复（后续动作）
- 用户已选"一次性改完"惯例；修复对象锁定 UIWindowCashShop.cpp/.h。
- 关键易错：第4/5项需从 WZ 读 CSList/ItemIcon、CSList/Base 贴图（orange-wz 已确认节点存在），不要自己画白格。
- 第7项是 Range 方向理解反了，改一行即可，但需真机复验。
- 真机未验：以上修复完成后需用户截图复验。

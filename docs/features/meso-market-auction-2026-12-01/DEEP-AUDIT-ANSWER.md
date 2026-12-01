# 金币市场三端逻辑 + 拍卖行缺口可补性（2026-12-01 深挖答复）

> 用户问：①282/197客户端有没有金币市场逻辑？197服务端有没有？②拍卖行5缺口能否补全？两路READ-ONLY审计，源码证据，真机未验。

## 一、金币市场：三端结论（坐实/转引分层）
| 端 | 结论 | 证据强度 |
|---|---|---|
| **197服务端** | **完全无逻辑**：server197/src 915个java，grep MesoMarket=0行、MESO_MARKET opcode=0、handling无相关handler；宽泛Meso命中全是普通货币/PlayerShop | 本轮直接grep（可靠） |
| **197客户端** | **只有资源无逻辑**：TMS280 WZ_JSON_TW/UI/UIMesoMarket.json(11KB)+UIGlobalMesoMarket.json(74KB)=纯UI dump(button id 1010/1011/ToolTip)，非逻辑；客户端唯一lua与金币市场无关 | 本轮直接读（可靠）。修正前序"197无客户端"口径：带wz资源dump但无逻辑 |
| **282客户端** | **有原生窗口资源，原生协议未接**：UIMesoMarket.img/UIGlobalMesoMarket.img节点完整；服务端MesoMarketService有order book但源码原文"native 282 meso-market window NOT wired (no 282 opcode; LP0341 layout differs from 265)"→前端走NPC脚本楓點交易所.py | 客户端资源本轮直接读；service/脚本细节转引STATUS-AUDIT.md:18（282.7z未完成无法解压） |

**一句话**：金币市场在高版本是"资源摆着、原生协议没接、脚本前端跑"的形态——**没有可照搬的原生窗口协议**。197完全没有。要移植得自己设计wire。

## 二、拍卖行5缺口：全部可补（含两处TODO说反的纠错）
### 纠错（TODO注释与197源码相反，移植前必须知道）
- 重新上架：TODO写"旧type=9+新type=0"，197实证相反——旧条目 type4→0 复活在售 + 新插 type9 历史快照（AuctionHandler.java:148-152）。
- 购买数量：TODO写"子条目type=-1"，197实证——原条目减量(售罄才-1) + 新插 type2 子条目（:273-280）。
- "需DB事务"是s9特有（197内存态定时全表DELETE+INSERT，无事务）。

### 五缺口定性/落点/工作量
| 模式 | 定性 | 服务端落点 | 客户端前置 | 估时 |
|---|---|---|---|---|
| 51 完成窗口 | 可补最易 | AuctionHandler.java:99 → completePacket(loadComplete)（组包已就绪） | 补1发包方法 | 0.5人日 P0 |
| 1 离开拍卖 | 可补(语义重定义) | 回成功包即可，不能照搬197跨进程迁移 | UI关闭已就绪，可选发包 | 0.5-1人时 P0 |
| 50 出售窗口 | 可补(服务端)/需前置(客户端) | case→sellPacket(loadSellingByAccount)，复用writeItemBrief | 发包+第4view+0x3752分流 | 0.75-1.25人日 P1 |
| 11 重新上架 | 需前置基建 | 新增事务方法relist()(旧4→0+插9)，注意type纠错 | 发包+按钮/入口 | 1-1.5人日 P1 |
| 21 购买数量 | 需前置基建(最重) | 新增buyCount()事务(条件UPDATE防超卖已有基础+插type2) | 发包+数量输入(可复用SoftKey) | 1.5人日 P1 |
| 回包装备字节 | 可补但受限 | 扩writeItemBrief/completePacket | 变长解析+渲染 | 2-3人日 P2非阻塞；瓶颈在数据层EquipSnapshot字段子集非197全量 |

建议排期：P0(51+1)→P1(50/11/21)→P2(回包)，一次性成型。全部静态证据未真机。

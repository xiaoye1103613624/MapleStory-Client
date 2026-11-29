# 083 商城视频还原 · 客户端逻辑与布局落地（2026-11-27）

> 个人学习/技术研究，单机离线。
> 参考端：083 正确客户端视频（`083商城.mov`），**仅作校准目标，不作本端验收证据**。
> 用户 2026-11-27 拍板：D1 原生商城 / D2 功能闭环 / D3 我构建部署+用户真机点测 / D4 保留 WIP 基线。

## 1. 用户诉求与回应
用户问「代码都实现了没有？先把客户端逻辑、布局都实现了」——即不要报告、要落地。

## 2. 逐行审计结论（改前）
通读 `UICashShop.cpp`（2098 行）全部 14 项特性后，判定 **13 项已实现**，另找出 **3 处与 083 视频冲突的真缺口**（不是"函数不存在"，是"实现语义错"）：

| # | 缺口 | 改前代码（行号） | 视频证据 |
|---|---|---|---|
| 1 | 「购买试穿」按钮实为弹 SN 直接发购买包，非试穿模式开关 | `UICashShop.cpp:830-837 BtBuyAvatar` | 视频三态按钮「购买试穿/我的现状/原型」是模式切换 |
| 2 | 点商品卡无条件试穿，4 模式 tab 形同虚设 | `UICashShop.cpp:1626 try_on_plate_at` | 视频仅试穿模式点卡才换装 |
| 3 | 价格缺多件装数量后缀 | `UICashShop.cpp:1885`（注释明确"无 count 尾巴"） | 视频消耗页「3,000点券(11个)」 |

（另有 WIP 已修的图标二次偏移 `:306-323`、open_window_gated、进店视口 ResolutionTiers，纳入基线不重复改。）

## 3. 本次实现（逐条，行号级）
| # | 改动 | 落点 |
|---|---|---|
| 1 | `BtBuyAvatar` 改为切试穿模式 `mode_tab=1` + 清 tooltip + INFO 日志；不再弹 SN 发包（购买仍走每格 BtBuy） | `IO/UITypes/UICashShop.cpp:830-842` |
| 2 | `try_on_plate_at` 加 `mode_tab==1` 守卫：仅试穿模式点卡才 `toggle_try_on_item`，其余模式只显示 tooltip | `IO/UITypes/UICashShop.cpp:1650-1656` |
| 3 | `update_items` 价格按 `item.count>1` 追加 `cashshop.count_suffix`（`({}个)`）；单件装保持原样 | `IO/UITypes/UICashShop.cpp:1885-1899` |
| 4 | locale 新增 `cashshop.count_suffix=({}个)` / `=({})` | `locale/zh-CN.ini:514`、`locale/en-US.ini:516` |

数据链：`Item::count` 来自 `Etc/Commodity.img`（`CashShopHandlers.cpp:165`，缺省 1），无需服务端改动。

## 4. 显式不做（已拍板/有证据）
- 账户ID行：`UICashShop.cpp:1212-1232` 保持显示职业+角色名；账户ID被服务端 `CashShopHandlers.cpp:211 skip(4)` 丢弃，改需动协议（Q1 拍板不改）。
- NPC 气泡「我要脸牌 兽迪埃尔」：活动专属文案，非通用商城能力，显式预留（Q2 拍板不做）。
- 扩栏五钮/搜索/购物车：无 s9 opcode，保留本地语义（既有约定，不发明包）。
- 热卖版 tab 顺序 `TAB_CATEGORY[9]`：沿用 11-21 拍板，不改帮助版。
- MTS/多分辨率：既有结论不做。

## 5. 构建与部署（铁律三证）
- 前置：touch 源 + 删 `x64/obj-Release/UICashShop.obj` 强制真重建。
- 首次 `build_smoke.bat` EXITCODE=1：编译过、**链接** `LNK1104 无法打开 E:\MXD\BeiDou-Client-xy\MapleStory.exe`（live exe 被进程占用）。
- 改临时 OutDir `build-cashshop-083-verify/` 完整链接：**EXITCODE=0**，产物 `MapleStory.exe` 5,984,256 B，locale 两文件已复制。
- 用户授权结束进程后覆盖：7 个 MapleStory.exe 为内核级僵死（Stop-Process 拒绝，MainWindowHandle=0），但**不锁文件**；`cp -f` 成功。
- **SHA 三处一致**：产物 = live(立即) = live(+8s) = `2ce7ccb29c73575d3c6e0c7cb8ec7412b5e930ab12bee4359b38c9bb629d1bd3`。
- 备份：`E:\MXD\BeiDou-Client-xy\MapleStory.exe.bak-083-<时间戳>`。
- DBG 残留：本次改动文件 0。

## 6. 诚实边界
- **未做真机点测**：进程僵死无法自抓截图，且我不虚报验收。以下须用户真机逐项确认。
- live exe SHA 在不同时间点出现过 `325b9131…`、`df5b0975…`（登录器/其它部署会替换），验收前务必实时重取比对。

## 7. 真机点测清单（本端截图为准）
1. 底部商城按钮进店：主窗 800×600，tab 首页/热卖/装备/消耗…正常。
2. 消耗 tab：多件装显示「3,000点券(11个)」；单件装「300点券」无尾巴。
3. 点「购买试穿」→ 进试穿模式；点商品卡立绘换装；点「我的现状/原型/热点推荐」→ 点卡只弹 tooltip 不换装。
4. 商品图标居中在白框内（WIP 二次偏移修复）。
5. 余额三币种千分位、热销榜 5 槽、页码 `<N>/[M]`。
6. 退出返回游戏不黑屏（WIP 视口恢复）。

# 组件定位审计 — P/G/R 好友·组员·家族（共用窗）— beidou083

- 基准：IDA 端口13337；构造对象壳 `@0x812fb4`（sub_812FB4，vtable `off_B38FA8`，全文无 CreateCtrl）；**真控件构造 OnCreate `@0x919b73`**（sub_919B73，1667 行，落 `_xy_test_temp/keyconfig083/PGR_OnCreate_919b73.c`，含 45 颗 `虚表+32` CreateButton 调用）；IMG `UIWindow.img/UserList`（orange-wz，128B key + TSPHKw==，exclusive:false，isError:false，9 个直接子节点）；本端 `IO/UITypes/UIUserList.cpp`。
- 证据产物：`_xy_test_temp/keyconfig083/PGR_userlist_ctor.c`、`PGR_OnCreate_919b73.c`、`wz_tree.json`、`wz_summary.py`。

## A. 组件素材定位（权威=OnCreate CreateButton 立即数 + IMG origin；≤1px 为 PASS）

| 维度 | 控件/字段 | 083 证据(id/坐标) | IMG(origin/尺寸/帧数) | 本端行号 | 判词 | dx/dy |
| --- | --- | --- | --- | --- | --- | --- |
| A 素材 | 三张互斥底 backgrnd/2/3 | ctor `sub_9DE4D2(734,526...)` 是壳默认非权威 | `backgrnd/2/3` 均 312x389 origin(0,0) | :82-93 取 `UserList["Main"]`+`backgrnd`，:97-102 注释按页签单张选画（`change_tab()`） | PASS（尺寸取 IMG 312x389，未用壳值；三底互斥防叠画） | 0/0 |
| A 素材 | 主窗关闭钮 BtClose | OnCreate id=2037 (287,80) / 2059(288,80) @`0x91aec6` | — | :105 `MapleButton(close,(288,4))`（close 来自通用 Basic.img，非 UserList 节点） | PASS（通用关闭件，本端按标题栏 (288,4) 落位） | 0/0 |
| A 素材 | 顶部五页签 Tab0-4 | OnCreate 单 CCtrlTab 吃 `UserList/Tab` 纯文字帧（:122-124 注释） | `Tab/enabled` 5帧 dims 26x14..52x16、`disabled` 5帧，origin(0,0) | :107-135 `TAB_POS[5]={(4,23),(35,22),(66,22),(96,23),(149,22)}`，`make_tab` 建 5 颗 TwoSpriteButton | PASS（本端用文字帧，无 Item/New 立体底板，与 12-04 撤销记录一致） | 0/0（相对锚点同构） |
| A 素材 | 好友 add/addgroup/showonline | OnCreate id=2010(5,81)、2011(72,81)、2013(232,81) @`0x919b73` 区 | `Friend/BtAddFriend/BtAddGroup/BtShowOnline` 各四态 65x18/48x18 等 origin(0,0) | :236-237 `try_btn_at(BT_FRIEND_ADD,(5,81))`、`(72,81)`；:1883-1886 `bind_btn(BT_FRIEND_SHOW_ONLINE,(232,81))` | PASS | 0/0 |
| A 素材 | 好友底栏 8 钮 | OnCreate id=2012(8,341)、2016(99,341)、2017(254,341)、2014(8,362)、2015(49,362)、2019(99,362)、2020(182,362)、2018(254,362) | `Friend/BtGroupWhisper/BtChat/BtWhisper/BtMod/BtDelete/BtParty/BtBlock/BtMessage` 四态各1帧 | :1892-1904 `friend_btns[]` 逐颗同坐标 bind_btn | PASS | 0/0 |
| A 素材 | 组员底栏 9 钮 | OnCreate 2200(13,355)、2208(72,345)、2206(131,345)、2202(190,344)、2204(249,345)、2201(72,365)、2207(131,365)、2203(190,364)、2205(249,365) | `Party/BtCreate/BtSearch/BtHP/BtKick/BtWhisper/BtInvite/BtChangeBoss/BtWithdraw/BtChat` 四态 | :1920-1933 `party_btns[]` 逐颗同坐标 bind_btn | PASS | 0/0 |
| A 素材 | 家族/联盟底栏 4×3 钮 | OnCreate 2030(9,316)、2032(80,316)、2035(159,316)、2036(238,316)；2033(9,336)、2034(80,336)、2031(159,336)、2038(238,336)；2041(80,363)、2040(159,363)、2039(238,363)；联盟 2050/2052/2051/2053/2054/2056/2057/2055 同网格 | `Guild/GuildInfo` BtInvite/BtWithdraw/BtUp/BtDown/BtKick/BtChat/BtGuildBBS/BtPartyInvite/BtInfo 四态；`GuildUnion` 同套 | :1854-1861 `guild_grid`: `xs={9,80,159,238}` `ys={316,336,363}`；:1960-1974 union_btns、:1983-1998 guild_btns 走 bind_grid | **PASS**（12-02 已从旧 6/77/156/226 修正为 IDA 权威；字符串计数 0 系坐标来自数组非字面 Point，非缺陷） | 0/0 |
| A 素材 | 黑名单 add/delete | OnCreate 2150(60,355)、2151(180,355) | `BlackList/BtAdd/BtDelete` 四态 68x17 等 | :1948-1949 `bind_btn(BT_BLACKLIST_ADD,(60,355))`、`(180,355)` | PASS | 0/0 |
| A 素材 | IMG 残留节点不建 | OnCreate 全文无 BtPlusFriend/BtMessenger/TapShowAll/TapShowOnline/BtMate/BtWhere/BtAdd 好友页节点调用 | `Friend` 有 BtAdd/BtWhere/BtMate 等 38 子节点 | :208-245、:1891 注释明确为 img 残留、原生不创建，一律 deactivate/不绑定 | NOT-A-DEFECT（方法文档 §纪律：IMG 有素材但 IDA 无 CreateCtrl=原生不建） | — |

## B. 内容定位（文案/字段/按钮 case）

| 维度 | 控件/字段 | 083 证据 | IMG | 本端行号 | 判词 | 说明 |
| --- | --- | --- | --- | --- | --- | --- |
| B 内容 | 五页签切换 case | OnCreate 建 5 页签 | `Tab/enabled` 5帧 | :969-982 `case BT_TAB_FRIEND/PARTY/GUILD/UNION/BLACKLIST → change_tab` | PASS | 与 IDA 五页同构 |
| B 内容 | 好友添加/分组 case | OnCreate 2010/2011 | — | :1014 `case BT_FRIEND_ADD`、:1033 `case BT_FRIEND_ADD_GROUP` | PASS | 发包语义落地 |
| B 内容 | 组队创建 case | OnCreate 2200(13,355) | `Party/BtCreate` | :1044 `case BT_PARTY_CREATE`、:1922 `BT_PARTY_CREATE2→BtCreate` | PASS | — |
| B 内容 | 文案 userlist.none/default_group/cur_location | 字符串池 SP_2145..2153（资源名/提示） | — | :148/215-225 `bind_text("userlist.none"/"userlist.default_group"/"userlist.cur_location")`；locale/zh-CN.ini:273-277 均有 key | PASS（字段/bindings 齐全） | 注：`userlist.none=none` 英文字面是历史文案值，非定位缺陷，不计 FAIL |
| B 内容 | 家族字段 guildinfo0/1/6/7 | OnCreate 家族页读 GuildInfo 子字段 | `Guild/GuildInfo` guildinfo0/1/6/7 各1帧 | :276-284 `guild_notice_bar=guildinfo6` 等 + `bind_text("guild.page_none")` | PASS | 公告/在线/离线/列头字段落地 |

## 判定

- **窗口 verdict：PASS**。A 类 9 项（含 1 项 NOT-A-DEFECT）、B 类 5 项全过；45 颗 IDA 按钮坐标与本端（含 guild_grid 数组）逐颗一致，零 FAIL。
- 反转假设留痕：曾因字面 `Point` 字符串计数为 0 疑似家族页 20 颗偏差，查 `guild_grid`（:1854-1861）证实为数组拼接且值与 IDA 完全相同，排除误判——未验证前不判 FAIL。
- 未真机验证：静态审计，未开客户端点测；结论限静态证据范围。

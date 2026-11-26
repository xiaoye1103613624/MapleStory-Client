# 五页签按钮权限对齐 + 数据联动刷新（2026-11-26）

> 来源：dsh 会话 `session-1627c726` turn 39–42 续作。用户拍板：保留 rank 灰显增强（"按钮对普通成员灰掉，结果不会错"），其余按钮限制全部对齐服务端，并检查组件布局定位。

## 0. 证据口径

| 层 | 证据 | 定位 |
|---|---|---|
| s9 组队 | `PartyOperationHandler.java:114/119`、`Party.java:425-464` expel 仅 leader | `E:/project/BeiDou-Server_s9` |
| s9 公会 | `GuildOperationHandler.java:110/188/199/213/247` rank 门槛 | 同上 |
| s9 联盟 | `AllianceOperationHandler.java:68/80/103/151/178` rank 门槛 | 同上 |
| 197 | `GuildHandler:87`、`AllianceHandler:94/119` rank<=2 佐证（高版本仅参照不移植） | `E:/project/BeiDou-Server_S10` |
| 客户端数据 | 抓包 GUILD(65) mode 0x1A ×16 全含玩家自身 → `GuildModel.find(self)->rank` 可靠 | `social-tabs-live-verify-2026-11-25/README.md §2` |
| 布局 | `bind_runtime_assets()` 各按钮 oracle 坐标（mae≈0），底图 312×389 | `UIUserList.cpp:1685-1899` |

## 1. 本轮修复清单（`UIUserList.cpp`）

| 页签 | 按钮 | 改前 | 改后（服务端依据） |
|---|---|---|---|
| 组队 | `BT_PARTY_WITHDRAW` | 恒亮 | 仅在队可点（s9 case 2 `party==null` 静默返回） |
| 组队 | `BT_PARTY_KICK` / `BT_PARTY_CHANGE_BOSS` | 对全体亮 | 仅队长 + 选中在队成员（s9 case 5 `Party.expelFromParty` 仅 leader；case 6 原生队长转让语义；`PartyModel.leader` 由 `PartyHandlers.cpp:167/225` 维护） |
| 联盟 | `BT_UNION_WITHDRAW` | 入盟即亮 | 自身公会会长 `guildRank==1`（s9 case 0x02:80） |
| 联盟 | `BT_UNION_KICK` / `BT_UNION_CHANGE` | `allianceRank<=2` | 仅盟主 `allianceRank==1`（s9 case 0x06:151 / 0x07:178） |
| 公会 | `BT_GUILD_RANKUP` / `RANKDOWN` | rank<=2 即可 | 副会长不得把目标升/降到 rank<=2（s9 case 0x0E:213 `newRank<=2 && self!=1` 拒绝） |

## 2. 联动刷新缺口

- `send_cursor()` 原仅好友/联盟/黑名单在行选中后重算按钮态，组队/公会缺失 → 选中成员后队长/升职前提不更新。已补 `update_party_button_states()` / `refresh_from_models()`。
- `GuildHandlers.cpp` 原无 `refresh_from_models`（ party/alliance/buddy 都有）→ 入会/退会/职位变更/上下线后家族页按钮停留在旧值。已补 `refresh_userlist()` 并在 7 处模型写入点调用。

## 3. 布局定位复核

底图 312×389（运行进 `UserList/Main/backgrnd`）。本轮核对 `bind_runtime_assets()` 全部按钮坐标：
- 好友底栏 y=337/358、组队 y=344/361、公会/联盟 grid 4×3（x=6/77/156/226、y=316/333/360）、拒绝 y=356、Btnotice(287,78)、五页签 TAB_POS —— 均为前序 oracle 逐像素校准（注释带 mae≈0/agree=1.000），最大右/下沿均在底图内，无越界或跨页签重叠。
- 结论：**无新增布局缺口**，本轮只改按钮态规则，不动任何坐标/资源。

## 4. 第二轮补齐：成员行显示 + 选中成员职位约束（用户"补齐五窗所有逻辑"）

### 4.1 成员行 UI 显示复核（均已在位，NO-FIX）
| 页签 | 行内容 | 位置 |
|---|---|---|
| 好友 | 名字 + [分组] + 频道/离线；选中蓝 | `draw_friend_tab:2263` |
| 组队 | 名字 + `*`队长标记 + Lv + 频道/离线 + 血条开关 | `draw_party_tab:2314` |
| 公会 | 名字/职业/等级/`rankTitles[rank-1]` 四列；选中橙红 | `draw_guild_tab:740` |
| 联盟 | 名字/职业/等级/`rank_titles[alliance_rank-1]` 四列 | `draw_union_tab:2436` |
| 拒绝 | 名字 + 序号 | `draw_blacklist_tab` |

### 4.2 选中不同职位成员后的约束（本轮新补，按钮态 + 点击层双校验）
| 操作 | 服务端权威 | 客户端补齐 |
|---|---|---|
| 公会踢人 | `Guild.expelMember`: `initiator.rank < target.rank`（只能踢更低职位）；不可踢自己 | 按钮态 + 点击层均校验 `my_rank < m.rank && m.id != self` |
| 公会升/降职 | `GuildOperationHandler:213`: newRank∈[2,5] 且 rank<=2 仅会长可设 | 按 `m.rank±1` 推导目标合法性，按钮态 + 点击层双校验 |
| 联盟踢公会 | `Alliance.removeGuildFromAlliance`: 盟主所在公会不可踢 | `sel->guild_id != 自身公会id && sel->id != self` 双校验 |
| 联盟转让盟主 | `Alliance.changeLeader`: 目标 allianceRank==2 且 guildRank==1 | 按钮态 + 点击层双校验 |
| 联盟升/降职 | `changePlayerAllianceRank`: newRank 限 3..5（盟主/副盟主不可动） | `alliance_rank∈[3,5] && sel->id != self` 双校验 |
| 组队踢人/换队长 | 队长专属 + 目标在队其他成员 | 点击层二次校验 `is_leader && target && target->id != self` |

### 4.3 服务端逻辑核对结论
- 三端（s9/S10/SoloMapling）`PartyOperationHandler case 6` 换队长**均无** leader 校验，属 OdinMS 系原生行为 —— 客户端按队长灰显即正确对齐，**不改服务端**（改则偏离服务端权威与三端一致性）。
- 公会 `expelMember`/`changeRank`、联盟 `changeLeader`/`removeGuildFromAlliance`/`changePlayerAllianceRank` 的服务端权限校验已完备，无需改动。

## 5. 验证

- `tools/build_smoke.bat`：EXITCODE=0，`GATE OK`，`UIUserList.cpp` / `GuildHandlers.cpp` 实际编译，无 error；部署 exe 时间戳刷新。
- 未跑：真机点验（用户自行验证；需服务端 8484 + 含公会/联盟数据的测试号）。**源码级服务端权威对齐 + 构建验证，不宣称真机闭环。**

## 6. 定性

延续 turn 38 结论：rank/队长灰显属"服务端权限对齐增强"，非 Angel v83 原样（Angel `CUIUserList::SetButton@0x91e073` 只按页签整组 enable）。用户已明确选择保留该增强（"结果不会错"）。

# 勋章UI + 搜索UI 补齐（2026-12-01）

承接 `medal-and-partysearch-ui-audit`，按 MinMS/资源证据补齐可无偏差实现的部分。**原则：不偏差不残缺——证据不足/需扩协议的不硬造。**

## 一、勋章UI（UIMedal）——3/5 增强已实现

| 项 | 状态 | 改动 |
|---|---|---|
| hover tooltip | ✅ | `UIMedal.h` 加 `hovered_item` + `hover_item()`；cpp send_cursor 里图标列(x7..29)命中→show_item(SHOP)，离开清 tip；close_detail 清 tip |
| 空态提示 | ✅ | cpp draw 空态绘制点从 `(0,160)` 改列表区中心 `(LIST_X+LIST_W/2, LIST_Y+40)`；refresh_view 非空分支清空提示 |
| 真 Slider | ✅ | `UIMedal.h` 加 `Slider slider`（include ../Components/Slider.h）；构造按 UIQuestLog 范本 `Slider::Type::DEFAULT_SILVER`；draw 用 slider.draw；send_cursor/send_scroll 走 slider；on_list_scroll 回调同步 scroll |
| 分组折叠 | ⚠️ 未做 | 需改 `view_rows` 结构（牵动 hit_row/open_detail/select_tab/send_scroll 索引语义），高风险且截图是"基本"页不分组；按"不偏差"暂缓 |
| NPC立绘 | ⚠️ 未做 | 当前端 nlnx **无 `nl::nx::npc` 根**（NPC 名走 String/Npc.img），MinMS 权威的 npc 动画根在本端不可加载；防御式跳过，不臆造资源路径 |

编译已通过。

## 二、搜索UI（UIPartySearch）——筛选面板已实现

| 控件 | 状态 | 改动 |
|---|---|---|
| 等级下限/上限输入 | ✅ | h 加 `lv_min_field/lv_max_field`（Textfield set_digits_only）；cpp 构造初始化 + draw + update + send_cursor 命中设焦点 + sync_fields 回写（max-min≤30 校验） |
| 组队人数输入 | ✅ | h 加 members_field（服务端忽略 members，UI 展示用） |
| 26 职业复选框树 | ✅ | h 加 `job_checked[26]`/`job_labels[26]`/`check_off`/`check_on`；cpp 加载 live PartySearch/check0|check1（回退 Basic.img/CheckBox）；draw 画 3列×9行；send_cursor 命中翻转 |
| jobs_mask 按勾选计算 | ✅ | `recompute_jobs_mask()` bit0..25 对齐服务端 PartySearchCoordinator.jobTable；全不选回退 bit0（服务端 log(0) 异常兜底） |
| 开始/停止/暂挂 | ✅ 原有 | start_search 发包前调 sync_fields + recompute_jobs_mask |
| 快捷键 S/X/P | ✅ | send_key 输入框聚焦时不把 S/X/P 当快捷键 |

**结果列表（截图无此项，未扩协议）**：当前端原生语义是"服务端匹配到→弹邀请框"（`partySearchInvite`→UIYesNo），服务端无 SEARCH_RESULT 回包。补列表=新增公共 opcode（skill 门禁需用户拍板值）。截图本身只有筛选面板、无结果列表，故本轮按原生邀请对齐，不扩协议。
**跨频道**：取证翻案——原生 PartySearch 是 world 级 Coordinator + 无 channel 过滤，已支持跨频道，无需改。

## 三、编译/部署
- 客户端 build EXITCODE=0（期间 UIShop.cpp 并行会话中间态错误，等其稳定后通过）。
- SHA `bedb767a` 已部署 live + 回滚源 build-eight-issues + build 三处统一。
- 服务端本轮无改动。

## 四、真机复验（未验，不宣称已修复）
1. 勋章：页签/滚动正常；hover 勋章图标出 tooltip；空态"该页签暂无勋章任务"出现在列表区中央；滚动条 thumb 随滚动移动
2. 搜索：等级30/60、人数、职业复选框可勾选；点开始→发 jobs_mask 正确（服务端日志）；S/X/P 在输入框聚焦时不误触
3. 邀请弹窗仍正常（结果走原生邀请）

## 五、诚实边界
- 全部源码/资源静态证据 + 编译 + 部署，**未真机点测**。
- 勋章分组折叠、NPC立绘未做：前者改 view_rows 结构高风险、后者当前端无资源根——按"不偏差不残缺"暂缓，非遗漏。若要补，需用户确认接受 view_rows 重构风险 / 提供 NPC 资源加载根。
- 搜索结果列表：需用户拍板新增 SEARCH_RESULT opcode 值才做。
- 登录器回滚只做三处统一缓解；重验前核对 live SHA=bedb767a。

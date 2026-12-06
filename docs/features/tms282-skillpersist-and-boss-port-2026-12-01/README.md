# V282「技能重登保持」与高版本 boss/地图/技能/特效移植评估（2026-12-01）

> 性质：只读分析 + 资源差集评估。真机未验的部分如实标注。
> 关联：`tms282-item-port-assessment-2026-12-01`（道具移植）、BeiDou-Server_s9 / BeiDou-Client-xy。

## 一、「技能重登保持」到底是什么

**不是"所有 buff 下线还在"**。官方 V282 技能改善（[公告](http://mp.weixin.qq.com/s?__biz=MzU0OTM0MjYzMA==&mid=2247544673&idx=1&sn=0cbc665fc1769fa8f2e4eb039ed1e524)、[韩服 inven](https://www.inven.co.kr/board/opinionbbs.php?come_idx=5974&l=7308463&iskin=maple)）明确：
- **武器锻炼 / 高级武器锻炼 / 装饰品强化 / 上级装饰品强化**：这几类**被动锻炼效果**改为角色重新登入时仍维持（以最高等级为基准）。
- **on/off 开关技能的激活/关闭状态**重新登录后保持（韩服 1.2.419 更新说明）。

本质是**服务端状态持久化**，不是资源、不是客户端 buff 时长逻辑。

## 二、当前端（BeiDou-Server_s9）是否已支持——证据

| 环节 | 状态 | 来源（代码行号） |
| --- | --- | --- |
| 登录时恢复 buff | ⚠️ 有半成品 | `PlayerLoggedinHandler.java:280-283`：`getPlayerBuffStorage().getBuffsFromStorage(cid)` → `silentGiveBuffs(timedBuffs)` |
| 下线时写入 buff storage | ❌ **无调用点** | `PlayerBuffStorage.java:44 addBuffsToStorage` 有定义，全服务端 grep 仅 `:53 getBuffsFromStorage` 一处读，无写入调用 |
| 角色 DB 存档含 buff 字段 | ❌ 无 | `Character.java` 存档路径无 buff 序列化；`CharacterService.java` 无 buff 列 |
| on/off 技能状态持久化 | ❌ 无 | grep `onOff/toggleSkill/skillToggle` 服务端 0 处 |
| 武器锻炼/装饰品强化 技能处理 | ❌ 无专属链路 | grep 中文技能名 0 处（仅 quest/21700.js、npc/1090000.js 间接） |

**判定**：当前端只有"登录时读 buff storage"的半截机制，且写入端无调用；V282 的被动锻炼/on-off 保持在这端**不是缺资源，是逻辑缺口**。

## 三、可移植性结论

- **搬 wz / img 没用**：这是服务端状态管理，不是资源。
- **要移植需改 Java**：① 下线时把目标 buff（武器锻炼/装饰品强化类 + on/off 技能状态）写入 storage 或 DB；② 登录时恢复；③ 可能需要 DB 加列（DDL/DML 需用户单独授权）。
- **客户端侧**：`Character/ActiveBuffs.cpp` / `PassiveBuffs.cpp` 已有 buff 容器，服务端下发后客户端能显示——客户端不是瓶颈。
- **风险**：被动锻炼技能在新旧版本技能 ID 可能不同（282 vs s9），需先确定目标技能 ID 再做状态映射；不能凭公告文字编 ID。

**一句话**：能移植，但属于服务端逻辑开发（有 DB 写入授权门槛），不是资源搬运；工作量中等，需 REA/源码确认目标技能 ID 后做。

## 四、高版本 boss / boss 地图 / 技能 / 特效（资源侧）

详见同目录 `resource-diff.md`。要点：
- **Boss**：主形态大多已在 live（露希妲 13/22、黑魔法师 31/35、咖凌 2/33、卡洛斯 9/47），缺的是**高版本变体**（混沌/困难/受選/監視者/翼龍）。
- **Boss 地图**：boss 标记图已有 383/559、缺 176（露希妲房間、绿水灵祭坛<混沌>等）。
- **技能**：282 有 15304 个技能 ID，live 仅 86 个 → 缺 15218；6 转技能以 `VI` 后缀（946 个），live 全缺；V282 共通 3 技精确 ID 未验证。
- **特效**：源 72 打包文件 vs live 26 img/1092 节点，口径不同未做节点级 diff。
- **可移植性**：纯数值/字符串节点可搬（经转 key）；单独搬 boss img 不带技能/canvas/地图/服务端脚本=死数据（"看得见打不动"）。

## 五、边界

- 真机未验：未在运行的 s9 服务端上下线角色实测 buff 是否保留。
- 技能 ID 未取证：武器锻炼/装饰品强化的具体技能 ID 未从 282/s9 解析，不能编。
- 服务端 DDL/DML 未授权：若补 DB 字段需用户单独同意。

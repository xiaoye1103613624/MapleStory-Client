# 开发详细文档：修复"查看所有角色"窗口不弹出

日期：2026-12-04

## 一、问题分类七问
1. **是不是问题**：是。真机点"查看所有角色"无反应。
2. **什么类型**：逻辑时序（窗口 emplace 判定条件错误），非资源/非发包。
3. **如何处理**：按 083 原生 `CLogin::OnViewAllCharResult@0x5facca`——收到概览即显示窗口，详情逐个填充。
4. **关联逻辑**：`UIStateLogin::post_add`/`update` 的失活恢复、`viewall_ready` 死变量。
5. **改动边界**：仅 LoginHandlers.cpp + UIViewAllChar.cpp/.h；不动发包/opcode/服务端。
6. **能否闭环**：能。
7. **相似历史**：`viewall-home-navigation-audit-2026-11-28.md` 已记录 B1（死变量/重复 emplace）隐患，本次一并处理。

## 二、业务流程（现状 vs 目标）
- **现状**：详情包(header 0)里 `viewall_worlds.size() >= viewall_expected_worlds(=totalWorlds=8)` 才 emplace。服务端只对有角色的世界发详情包（本次8个世界仅1个有角色 Admin）→ 1<8 → 永不 emplace → 点按钮无反应。
- **真机 packet 证据**：`[SEND] 0d 00`（发包正常）、`[RECV] 08 00 概览(totalWorlds=8) + 08 00 00 00 08 01 00 00 00 Admin...`（1个详情包）。
- **目标**：概览包即建空窗，每个详情包到达后刷新列表 → 立即显示、内容随数据补齐。

## 三、修改点
| # | 文件 | 定位 | 改法 |
|---|---|---|---|
| M1 | UIViewAllChar.h/.cpp | 构造函数 :32-82 | 抽出 `rebuild_entries()` public 方法，构造调用一次 |
| M2 | LoginHandlers.cpp | 概览分支 :584-592 | clear 缓冲后直接 `emplace<UIViewAllChar>()`（建空窗），设 ready |
| M3 | LoginHandlers.cpp | 详情分支 :560-582 | push 后若窗口已存在则 `get_element<UIViewAllChar>()->rebuild_entries()`；去掉 `size>=expected` 门闩（保留 expected 仅记录） |

## 四、验证门禁
- 构建 EXITCODE=0。
- 真机：登录→选角页点"查看所有角色"→窗口立即弹出且显示 Admin 角色；packet dump 有 SEND 0d + RECV 08。
- QA 钩子验证后清理，live SHA 核对。

## 五、风险与回滚
- 空窗先建后填：详情未到时窗口空白一瞬，符合原生。
- 重复 emplace：概览包只在切换时来一次；加 `if (!get_element<...>())` 守卫防重复。
- 回滚：单 commit。

## 六、执行台账
- [x] 需求/七问/解析
- [x] 真机 packet 证据
- [ ] M1/M2/M3 实现
- [ ] 构建
- [ ] 真机验证
- [ ] 归档/提交/部署

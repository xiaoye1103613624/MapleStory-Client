# 多会话并行构建防丢代码机制（2026-12-01）

> 触发：用户问"为什么已开发内容别的会话构建不进去"。根因是 git 多 worktree + 未提交改动 + 构建源不唯一。
> 本文给出可执行的防丢规范与两个现存 worktree 的安全同步方案。**本文只新增文档，未改任何 worktree/git 状态。**

## 1. 根因（已验证）

| 证据 | 结论 |
|---|---|
| 主仓 `E:/project/MapleStory-Client` HEAD=`669323c8`，战力提交 `40c43219` 经 `merge-base --is-ancestor` 确认在历史里 | 提交本身没丢 |
| 3 个 worktree：主仓 / `_bisect_5ffc`(detached `f810229f`, 2026-11-24 bisect 残留, 77 未提交) / `channel-20page-verify`(`5614564f`, 6 未提交) | 后两个 HEAD 早于战力提交；在其上构建必丢功能 |
| 主仓工作区 82 个未提交文件 | 别的会话切分支/checkout 会丢未提交 hunk |
| 大量 `build-*` 目录各自编译 | 无法保证每份 exe 都基于最新 HEAD |

## 2. 防丢规范（建议固化为团队约定）

### 2.1 构建源唯一化（最关键）
- **只允许在主仓 `E:/project/MapleStory-Client` 构建**，构建前必须先 `git rev-parse HEAD` 确认含目标功能提交（`git merge-base --is-ancestor <功能commit> HEAD`）。
- 禁止在 `channel-20page-verify` / `_bisect_*` / 任何 detached HEAD worktree 上构建交付产物；这些仅用于验证，产物不得作为交付 exe。
- 构建目录统一命名 `build-<功能>-<日期>`，并记录来源 HEAD 到 `build-<...>/BUILD_INFO.txt`（HEAD SHA + 时间 + 功能 commit）。

### 2.2 提交即闭环（防未提交丢失）
- 功能完成立即原子提交（单功能一 commit），不留"未提交即交付"。
- 跨会话协作时，任何会话开始前先 `git status --short`；看到别人未提交的工作**不切换分支、不 reset、不 stash 覆盖**。

### 2.3 构建前校验脚本（建议落为 `scripts/verify-build-source.sh`）
```
#!/usr/bin/env bash
set -e
cd /e/project/MapleStory-Client
WANT="${1:?usage: verify-build-source.sh <required-commit>}"
HEAD=$(git rev-parse HEAD)
git merge-base --is-ancestor "$WANT" HEAD || { echo "FAIL: HEAD $HEAD 不含目标提交 $WANT"; exit 1; }
DIRTY=$(git status --porcelain | wc -l)
echo "HEAD=$HEAD  目标=$WANT  未提交文件=$DIRTY"
[ "$DIRTY" -eq 0 ] || { echo "WARN: 工作区有 $DIRTY 个未提交文件，构建产物可能不含它们"; }
echo "PASS: 构建源校验通过"
```
用法：`bash scripts/verify-build-source.sh 40c43219`，失败则禁止构建。

### 2.4 worktree 生命周期
- 验证用 worktree 用完即删：`git worktree remove <path>`；bisect 结束必须删临时树。
- 长期保留的分支 worktree 每次使用前 `git fetch && git rebase origin/<branch>`（或 merge 主仓最新），保持 HEAD 不落后。

## 3. 两个现存 worktree 的安全同步方案（需用户拍板）

### 3.1 `_bisect_5ffc`（detached f810229f，77 未提交，2026-11-24 bisect 残留）
- **判定**：bisect 临时树，77 个改动是历史调试在制状态，不是当前功能。
- **建议**：确认无价值后整树删除 `git worktree remove --force /e/project/_bisect_5ffc`。若要保留其中改动，先 `git -C /e/project/_bisect_5ffc stash` 或 `git add -A && git commit` 固化再删。

### 3.2 `channel-20page-verify`（5614564f，6 未提交，channel 20 页签验证）
- **判定**：真实在制工作（289 增/121 删），4 个文件与主仓 DIFF，不能丢。
- **安全同步（零丢失）**：
  1. 先固化：`git -C <wt> stash push -u -m "channel-20page-verify-20261201"`（保存未提交）。
  2. 更新 HEAD：`git -C <wt> fetch && git -C <wt> checkout channel-20page-verify && git -C <wt> rebase 669323c8`（把分支基点移到最新；冲突则停下让用户解）。
  3. 恢复工作：`git -C <wt> stash pop`（冲突则人工解，保留双方）。
  4. 验证：`git -C <wt> rev-parse HEAD` 应为新 HEAD，`git status` 改动恢复。
- **注意**：rebase 若与 channel 自有改动冲突，必须停手让用户裁决，绝不 `--abort` 丢弃。

## 4. 边界
- 本文只做只读取证 + 新增文档，**未改任何 worktree/git 状态**。
- 3.1/3.2 的删除/stash/rebase 是写操作，需用户明确选 A（执行）/ B（只保留现状、仅靠构建源唯一化防丢）后我做。

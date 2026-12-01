#!/usr/bin/env bash
# 多会话并行防丢代码：构建源唯一化门禁（2026-12-01）
# 用法: bash scripts/verify-build-source.sh <required-commit> [more-commits...]
# 作用: 确认当前构建源是主仓 feature/dev_0.0.1 最新 HEAD，且含所有必需功能提交。
set -e

MAIN="/e/project/MapleStory-Client"
cd "$MAIN"

BRANCH=$(git rev-parse --abbrev-ref HEAD)
HEAD_SHA=$(git rev-parse HEAD)

if [ "$BRANCH" != "feature/dev_0.0.1" ]; then
  echo "FAIL: 当前分支 $BRANCH != feature/dev_0.0.1，禁止构建交付产物"
  exit 1
fi

if [ "$#" -eq 0 ]; then
  echo "FAIL: 未指定必需功能提交。用法: verify-build-source.sh <commit>..."
  exit 1
fi

MISSING=0
for want in "$@"; do
  if git merge-base --is-ancestor "$want" HEAD 2>/dev/null; then
    echo "  OK   $want 已在 HEAD"
  else
    echo "  FAIL $want 不在 HEAD（构建会丢该功能）"
    MISSING=1
  fi
done

DIRTY=$(git status --porcelain | wc -l)
echo "HEAD=$HEAD_SHA  branch=$BRANCH  未提交文件=$DIRTY"

if [ "$MISSING" -ne 0 ]; then
  echo "FAIL: 有必需功能提交不在 HEAD，禁止构建"
  exit 1
fi

if [ "$DIRTY" -gt 0 ]; then
  echo "WARN: 工作区有 $DIRTY 个未提交文件；若它们含功能改动，构建产物会缺失 —— 先提交再构建"
fi

echo "PASS: 构建源校验通过（可在主仓 HEAD $HEAD_SHA 构建）"

# orz_toolkit.py — orange-wz MCP 便捷工具（2026-12-07）

## 背景：汇总最近使用 orz 的真实痛点
1. 会话重复握手（每次脚本都要写 initialize/三段式）
2. 大 img 查询超时/JSON 爆炸（45MB 40001.img maxDepth=2 直接解析失败）
3. LIST 空壳误判（get_node_tree_json maxDepth=1 把有 type 的 LIST 误当空 → 曾误判 screen/控件"资源缺失"）
4. 跨 126 卷搜索慢/超时（逐卷 grep 卡死，曾因超时差点下错结论）
5. 移植流程 6 步繁琐（load→create→copy→save_as→转key→verify）
6. 复制 canvas 丢 origin/z/delay（12-06 screen 嫁接漏 origin → 右下角1/4 bug）
7. 字符串搜跨技能误匹配（regex 搜 screen 串到相邻技能、截断漏节点 → 多次翻案）
8. save_as 回写 loaded 根失败 / img 被 mmap 占用（恢复 40001.img 时 Invalid argument）

## 一次性优化（tools/orz_toolkit.py，纯标准库，基于 _orange_mcp.py 口径）
- 单例会话 + `--timeout` 可配 + 超时退避重试（痛点1/2/4：不因超时不追查）
- `probe`：明确 exists/type/尺寸/hasPng/children，节点不存在给路径层级提示（痛点3）
- `tree`：LIST_PROPERTY 标 LIST 而非 EMPTY，canvas 标尺寸（痛点3）
- `find`：batch_find_nodes 跨卷 + 结构化 matches + 进度输出 + path_contains 过滤（痛点4/7）
- `hash`：结构化 get_node_detail 取 png 算 SHA256，杜绝跨技能字符串误匹配（痛点7）
- `port`：一条龙 load→copy(默认复制父容器保元数据)→save_as 异路径→转key verify→落staging（痛点5/6/8）
- port 元数据校验智能区分动画帧(有 z/delay 需 origin) vs 纯图标(无 origin 正常)

## 实测（2026-12-07，全部跑通）
- probe canvas: icon → CANVAS 32x32 ARGB4444 hasPng=true ✓
- probe 不存在节点: 给 exists=false + 路径提示 ✓
- tree: action/common/effect 标 LIST_PROPERTY（不再误标 EMPTY）✓
- hash: 400011004/icon sha256=2261ce62… vs 400011003/icon=02adcccc…（同一工具区分不同节点）✓
- find: 跨126卷搜 5341500 → _Canvas_090.wz/534.img/skill/5341500，带进度 ✓
- port: 282→GMS 一条龙，转key verify=ok+verified fingerprint 9dfd29e0… ✓

## 用法
```
python tools/orz_toolkit.py probe <root> <node> [--latest]
python tools/orz_toolkit.py tree  <root> <node> [--depth N] [--latest]
python tools/orz_toolkit.py find  <keyword> --roots DIR [DIR...] [--volumes N] [--path-contains X] [--latest]
python tools/orz_toolkit.py hash  <root> <node1> <node2>... [--latest]
python tools/orz_toolkit.py port  <src> <node> --out DIR --name NAME [--src-latest] [--to TSPHKw==|AAAAAA==] [--leaf]
```

## 2026-12-07 补：diff 子命令（批量对比两版本同名节点 SHA）
用户要求："补一个批量对比两版本同名节点 SHA 差异的子命令（审计多次手工做过）"。
- `diff <rootA> <rootB> [--nodes N...] [--nodes-b N...] [--latest-a] [--latest-b]`
- `--nodes-b` 省略=同名对比（两版本同节点是否一致）；指定=可对比"不同技能的同名子节点"（如 004/screen vs 027/screen 是否共用同一份素材）。
- 复用 `_node_sha`（hash/diff 共用），结构化取 png 算 SHA，杜绝 regex 误匹配。
- 实测：004/icon vs 054/icon → DIFF(2261ce62… vs 2e3132ca…)；同名 → SAME。GBK 控制台把 ↔ 改 ASCII `<->`。
- 注意：orange-wz 不认 `.bak` 扩展名，对比备份文件需先复制成 `.img`（已知限制）。

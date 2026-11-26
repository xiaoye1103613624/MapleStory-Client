# orange-wz 只读解析证据：192 创角页资源（2026-11-25）

- 端点：`http://127.0.0.1:10012/mcp`（GET 400 / POST 可用；`tools/_orange_mcp.py` 握手）。
- 源：`E:\MXD\【2023.8.8江浩生日福利】怀旧岛192整合版\怀旧岛192客户端\冒险岛online192\Data\UI\UI_001.wz`。
- Key 规格（AGENTS.md §1-3）：`ivBase64=AAAAAA==`（192 零 IV），`userKeyBase64` = `tools/_gms_key_128.b64`（128B DEFAULT_KEY base64），`exclusive:false`，会话内 `load_files → query → unload_all`。
- 服务端错误文本为 GBK，回显路径中文乱码属正常，不影响节点结构判定。

## 查询 1：`search_node` UI_001.wz keyword=RaceSelect/NewChar

- `Login.img/RaceSelect_new`：命中，`type=LIST_PROPERTY`。
- `Login.img/NewChar`：命中，`type=LIST_PROPERTY`。
- `CreateChar`/`Class` 关键词无命中（192 无同名节点；创角 UI 在 RaceSelect_new + NewChar/NewChar* 下）。

## 查询 2：`query_nodes op=get_tree` `Login.img/RaceSelect_new`（maxDepth=2）

顶层 30 个节点：

```
order, bgm, newList, hotList, new, newLabel, hot, hotLabel, hotLabel2,
confirm, deny, deny_level, deny_shiningStar, notice_period, deny_account, deny_login,
make, leftArrow, rightArrow, Back, Back0, Back1, Back2, Back3, BackAni,
button, buttonDisabled, ToolTip, hotDesc, new2, newLabel2
```

- `order`：分组 `0`–`36`，另加 `178/183/186/190/192`（版本/活动分段），每组内为 INT 列表（例 `order/0/0..20` = 0,6,14,2,9,1,8,13,3,4,5,7,10,16,11,12,15,19,20,21,22）。
- `button`：槽位 `0`–`26`（27 个普通职业）＋ `1000/1001/1002/1003`（4 个特殊职业：JETT/HAYATO/KANNA/CHASE）＋ `pos`/`intervalX` 布局属性；另有 `buttonDisabled` 对应禁用态。
- `ToolTip`/`hotDesc`/`newLabel2`：书架模式说明与新/热门职业标注。

**结论**：192 创角页是「书架 + order 排序 + 新/热门列表 + 多状态按钮 + 禁用态 + ToolTip」的体系，槽位数 ≥ 30；当前本端 classic 五卡（`UIRaceSelect.cpp:60-65`）无 order/禁用/列表结构，无法靠"加图片"等价替换。

## 查询 3：`op=get_tree` `Login.img/NewChar`（maxDepth=2）

- `avatarSel/0..`（至少 6 个槽，每槽 `normal`/`disabled` 两张 CANVAS，160×17，origin (0,0)，ARGB4444）——与本端 `UICommonCreation.cpp:133-300` 的 `CustomizeChar` 板结构不同。
- 192 另有 `NewCharKnight`/`NewCharAran` 等分支（见 `create-char-classic-dual-path/README.md:40-48` 的映射表），本轮未逐一展开。

## 跨版本硬门禁提醒（AGENTS.md §3.1）

192 零 IV 源 → 本端 GMS IV 的包**必须**走 `batch_convert_key(target=TSPHKw==, verify:true)` 并本端 `--resource-probe`/短启验证；历史 StatusBar3 教训：省略转 key 的包 orange-wz 可解析但客户端 `0xC0000374` 堆损坏。本轮全部查询为只读，未做导出/改写。

# 隐藏传送门光柱排除逻辑 + 高版本对照（2026-12-10）

## 用户结论（已采信）
用户真机确认：正确 083 客户端里这些位置（隐藏传送门）**就是不显示光柱**。本端要多显示，属缺陷。

## 本端已有的排除机制（逐行号）
| 机制 | 代码 | 作用 |
|---|---|---|
| 无目标 WARP 过滤 | `MapPortals.cpp:52-53` `if (type==WARP && tm>=999999999) continue;` | 只挡 pt=6 + 无目标 |
| 隐藏门族判定 | `Portal.h:101-104 is_hide_family`：HIDDEN(10)/SCRIPTED_HIDDEN(11) | 这类走 ph/psh 三态，`Portal.cpp:102-108` 相位 NONE 不画 → 天然无光柱 |
| 常驻可见门集合 | `Portal.h:109-113 is_explicit_visible`：REGULAR(2)/TOUCH(3)/WARP(6)/SCRIPTED(7)/SCRIPTED_TOUCH(9) | 决定哪些画常驻 pv + 目的地名牌（`Portal.cpp:42,114`） |

## 缺陷根因
`in03` 门：**pt=7(SCRIPTED)、tm=999999999**（无目标）。
- 它不在 `:52-53` 的 WARP 过滤里（因为是 SCRIPTED，不是 WARP）；
- 它在 `is_explicit_visible`（SCRIPTED 在列）→ `MapPortals.cpp:64-68` 给它挂 `regular_anim`(pv) → **常驻画光柱**；
- 083 正确客户端不画。

即：`:52-53` 的"无目标门过滤"只覆盖了 WARP，漏了同样无目标的 SCRIPTED。

## 高版本对照（orange-wz 只读，4 个客户端）
对比 XY / V16.1 / V17.7 / S9 的 `104000000.img/portal`，`in03` 在**所有版本都是 pt=7 / tm=999999999**，与 XY 完全一致。即这不是本端数据篡改，而是**同一份数据在原生端不画、本端画** → 本端渲染规则偏离原生。

（数值摘录：in03 x=4188 y=-224；同图 pt=6/tp 装饰门 x=4748..4956/y=135..316。）

## 修法（一次性）
把 `MapPortals.cpp:52-53` 的过滤从"仅 WARP"扩到"任何 `tm>=999999999` 的常驻可见类型门"：

```
if (target_id >= 999999999 && Portal::is_explicit_visible(type))
    continue;
```

- 覆盖 pt=7/2/3/6/9 所有无目标门，与 083 一致（无目标=不显示）。
- HIDDEN/SCRIPTED_HIDDEN 本就走 ph/psh 不受影响。
- 影响面：全地图无目标门都不画常驻光柱/名牌；`find_warp_at` 里 `info.valid` 本就拒绝它们（`Portal.h:73`），所以**玩法零影响**，纯渲染。
- 待确认：`Portal.cpp:42` 的名牌也随之下线（这些门本就不该有目标名牌），符合预期。

## 真机/高版本逻辑声明
- 用户已真机确认正确 083 不显示（采信为验收基准）。
- IDA 静态反编译（`ida-evidence.md`）：`RestorePortal@0x71165A` LABEL_73 挂动画时未见对 tm 判断——但既然真机表现是"不显示"，说明 083 在别处（数据/条件）排除了它；本端以真机表现为准修渲染，不纠结静态分支。
- 未改代码，等用户确认后按上补丁（纯资源/纯渲染，改动 1 行）。

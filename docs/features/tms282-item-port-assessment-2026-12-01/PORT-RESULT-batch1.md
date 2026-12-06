# TMS 282.5 道具移植 · 批次1 实战结果（2026-12-01）

> 目标：小批 19 个联动/时装券（含 9 个芙莉莲联动角色套组）从 TMS282.5 移植到 live `E:\MXD\BeiDou-Client-xy`。
> 用户授权：B（结束进程）+ 小批 + 默认策略（译名差异保留 live、仅 Test/魔改按小册子修）。
> **状态：资源层闭环完成；游戏内图标/名称可见性未做真机点测（需用户开客户端肉眼确认）。**

## 1. 移植的 19 个 ID

2830053/2830946/2830957/2830993/2830974/2832535/2832334/2832335/2832950/2830642/2830644/2830645/2830646/2830649/2830653/2830655/2830656/2830657/2830658。
其中 2830642-2830658 为芙莉莲联动 9 角色时装套组券。名称全部繁→简（zhconv tw→cn）。

## 2. 落盘产物（live，SHA 实测）

| 文件 | 大小 | SHA256 | 内容 |
| --- | --- | --- | --- |
| `Data/Item/Consume/0283.img` | 6,931 | `73c57f6cf17630699c39330e1497c07e0cef70428d6fbad65c3e562eb18d499c` | 19 道具定义节点（info/icon outlink + spec.script/collabo） |
| `Data/Item/Consume/_Canvas/0283.img` | 38,924 | `be70484b0cc8c139ebbe1d3f313be842de9483232f4d362169ef77c2dd108107` | 17 图标 CANVAS 节点（outlink 目标） |
| `Data/String/Consume.img` | 3,148,786 | `e7ecdbd5a71ae73b7c78a2cb9baeec06dd843c84f0f21414d56934b5d6e4fc20` | 原 32,974 + 新 19 = 32,993 节点（简体名/desc） |

备份：`Data/String/Consume.img.bak-tms282-20261201`（3,145,148B，SHA `1681ab26...`）——事故回滚用，保留。

## 3. 流水线（AGENTS.md §3.1 全部走通）

1. 源端：`load_files` 零 IV `AAAAAA==` + 128B key 加载 `Consume_000.wz` / `_Canvas_001.wz` / `String_000.wz`。
2. 提取：`create_img_file` + `copy_paste_nodes` 复制 19 定义节点 + 17 图标节点 + 19 String 节点到 staging。
3. 简体化：`mutate_nodes set_value` 改 38 个 name/desc 字段（zhconv tw→cn），`ok=38`。
4. 转 key：`batch_convert_key(零IV→GMS TSPHKw==, verify:true)` → `success:3, failure:0, ok+verified`，指纹 532728d2/c4f1eb2d/a39a0998。
5. 写入：
   - 道具/Canvas 是 live **不存在的新文件**，直接 cp（无覆盖风险）。
   - String/Consume.img 是已有大文件，用 `create_child` 增量建 19 节点 → `save_as` 到 staging → 校验 32,993 节点 → 原子 cp 回 live。
6. 验证：GMS key 从 live 路径重新解析 → 19 / 17 / 32,993 节点全部解出；2830642 name=`芙莉莲时装套组`、desc 简体；`brokenLinks:[]`。
7. probe：`MapleStory.exe --resource-probe` → `result: NONE`、加载 971ms、`0xc0000374` 计数 0。

## 4. 关键发现 / 翻案（可复用经验）

- **282 道具节点是 8 位补零键**：`0283.img/02830642`（= ID 2830642 前补 0），不是 7 位。前几次查不到就是没补 0。
- **图标是双层 outlink**：基础层 `info/icon` 是 `_outlink` 指向 `Item/Consume/_Canvas/0283.img/...`；本端 `WzRuntime.cpp:331-374` **运行时解析 outlink**，所以必须把 `_Canvas` 层也转 key 写入 live 对应路径，否则图标空。live 原本无 `_Canvas` 目录，本次新建。
- **同名 root 冲突**：orange-wz 同会话 load 两个内部名都叫 `Consume.img` 的 img 时，节点路由串味（`get_node_tree_json` 只返回 19 节点）。修复 = 会话分离（先读源数据到内存 → unload_all → 只 load 目标）。
- **save_as 回写 loaded 根会丢数据**（P0 事故）：第一次直接对 live `String/Consume.img` 粘 19 节点后 `save_as` 回原路径，文件从 3,145,148B 塌成 4,185B（原 32,974 名全丢）。靠事前备份回滚恢复（SHA 复核一致）。**正确姿势：`save_as` 永远到 staging 新路径，verify 节点数后再原子 cp 回 live**——正是 AGENTS.md §3.1 的硬门禁。
- **save_dirty_roots 返回 saved:true 但未落盘**：SHA 未变，不能作为写入证据，只认最终文件 SHA + 节点数。

## 5. 未验证 / 边界

1. **真机点测未做**：未开客户端肉眼确认图标/名称在游戏内可见（probe 只验数据层加载，不验 UI 呈现）。
2. **服务端脚本未验**：这些券 `spec.script=consume_2830642`、`npc=9010000`、`collabo=1`；私服端是否有对应 NPC/脚本发放逻辑未查，若服务端无此脚本，券可能只能用不能领外观。
3. **外观本体未移**：本次移的是"券"本身；券领取后的角色外观部件（Character 节点）是另一批 ID，未纳入本批。
4. 客户端 9 个进程被结束（B 授权）后登录器自动重启至 9 个——写入的是新文件/已备份大文件，不受占用影响；SHA 已复核。

## 6. 下一步（放量前必做）

- 用户开客户端点测：商城/掉落/道具栏看 2830642 等是否有图标+简体名；确认无 `0xc0000374` 闪退。
- 确认服务端脚本链路（consume_2830642 是否有对应 handler）。
- 点测通过后再按同流水线放量剩余 12,063 项（分批，每批 save_as staging verify + SHA）。

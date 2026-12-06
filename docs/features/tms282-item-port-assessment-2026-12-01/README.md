# TMS 282.5 → BeiDou-Client-xy 装备/道具移植评估（2026-12-01）

> 性质：**只读侦察 + 方案评估**，未执行任何实际移植（未写 live、未转 key、未短启）。
> 目标端：live `E:\MXD\BeiDou-Client-xy`（`data.format=img`，见 `Configuration.h:423-426`）。
> 源端：`E:\download\TMS282.5\282`（客户端）+ `TMS282.5\TMS282.5`（服务端 282.5 登录基线）。
> 基线端：`E:\MXD\_eqp_probe\string095.wz`（095PLUS2 CMS 客户端 String.wz）。

## 0. 顶层结论（先看这个）

1. **没有任何整块能"完整移植"**：282.5 是 PKG1 双层 wz（基础层 + `_Canvas` 特效层），live 是加密散 img；跨端必须走 `orange-wz → save_as → batch_convert_key → 拆 img`，且装备还需补 String/Character/Effect 依赖链。
2. **真新增（282 有 / 095 无）共 61,328 个 ID**：Consume 23,414 / Cash 3,892 / Eqp 34,022。但注意其中混有"095 缺而 282 补的旧号"（如 `2000024` 系列），真正带版本标记的是高号段（28xxx 周年 / 56-58xxx 联动 / 294xxx 法宝 / 6 个 095 没有的 Eqp 子类）。
3. **IV 口径已实测翻案并写回 AGENTS.md**：282 = 零 IV `AAAAAA==`；095 = CMS IV `uX1j6Q==`；GMS `TSPHKw==` 对两者都返回乱码。**旧文档"一律 GMS IV"已证伪**（详见 §1、AGENTS.md §3 :26）。
4. 本次**未做真机点测**：所有可移植性判断均为源码/配置/资源格式证据，落地前必须按 §4 流水线 + `--resource-probe`/短启验收。

## 1. IV 与密钥规格（本次翻案，已写回 AGENTS.md:26）

| 端 | IV | base64 | 128B key | 证据 |
| --- | --- | --- | --- | --- |
| TMS 282.5 | `WZ_LATEST_IV` 全零 | `AAAAAA==` | DEFAULT_KEY（128B，`tools/_gms_key_128.b64`） | `WzAESConstant.java:4-10`；`Merge192DamageSkins.java:51-53`；实测 `TSPHKw==`/`uX1j6Q==` 均 `IMG 解析失败`，仅 `AAAAAA==` 成功 |
| 095PLUS2 基线 | `WZ_CMS_IV` = `B97D63E9` | `uX1j6Q==` | 同上 | 实测 GMS/LATEST 解析出乱码节点名（`~□\u0005□…`），CMS 出正常 `Cash.img`/`Consume.img`/`Eqp.img` |
| GMS（.nx 回退 / 部分老端） | `WZ_GMS_IV` = `4D23C72B` | `TSPHKw==` | .nx 路径用 65536B `key_gms` | `AGENTS.md §3`；NoLife `Keys.cpp` |

- 128B key 三个落盘文件逐字节一致：`tools/_gms_key_128.b64` = `_tms282_key128.b64` = `_key128_oneline.b64`（sha256 前缀 `ede724854b2fe0f1`）。
- `.nx` 回退路径仍用 GMS `TSPHKw==`，**不要**与 orange-wz 路径的 LATEST 混用（AGENTS.md:26 已注明）。
- 三套 IV 源码并存：`E:/project/orange-wz/.../WzAESConstant.java:4-10`。

## 2. 资源路径 / 格式差异（"高版本路径不同"的证据）

| 项 | 282.5 源端 | live 接收端 | 095 基线 |
| --- | --- | --- | --- |
| 装备容器 | `Data/Character/<类别>/<类别>.wz`（**PKG1**, version=0x13）+ 同目录 `_Canvas/_Canvas.wz`（**PKG1**, version=0x03，**双层**） | `Data/Character/00002000.img` 等 **8 位 ID 散 img**，加密头 `73 f8 6c 77…`，18 个文件 | `Character.wz`（1.64GB，未解析） |
| 道具容器 | `Data/Item/{Cash,Consume,Install,Etc,Pet,Special}/<Cat>_000.wz` | `Data/Item/` **空**（0 文件）；道具数据走 `catalog_Item.json`（1454 文件 / 38210 ID） | `Item.wz` |
| String 名表 | `String/String_000.wz`（Consume.img 27590 / Cash.img 4456 / Eqp 24 子类） | `Data/String/*.img` 散文件 26 个；`catalog_String.json` 70516 ID（`Eqp.img` 只有顶层 1 节点 `Eqp`，二级 19 类未展开） | `String.wz`（CMS IV） |
| 后端 | PKG1 wz | `data.format=img`（`Configuration.h:426`），`data.dir=Data`（:434） | wz |

**关键含义**：
- 282 装备是**基础 wz + `_Canvas` 特效层**两套 PKG1（版本号不同：基础 0x13 / Canvas 0x03），移植时必须两层都处理，不能只拷父目录 wz。
- live 装备用 8 位 ID 命名散 img（`00012000.img` = 皮肤 ID 12000），与 282 的 `<类别>/<ID>.img` 树结构完全不同——**没有直接复制路径**。
- `catalog_*.json` 是 live 端现成的 ID 索引，可作机器比对基线；但 `Eqp.img` 二级未展开，装备名差集仍需解析 `Data/String/Eqp.img` 或用 live 散 img 文件名集合。

## 3. 逐 ID 差集结果（282 − 095，全量集合运算）

解析方式：两侧 `get_node_tree_json(maxDepth=1)` 导出 children name 集合，同会话按 key name `TMS282`/`CMS095` 共存加载（rootCount=2），结束 `unload_all`。原始 GBK 乱码留证，临时响应 `.tmp/owz/` 已清理。

| 类别 | 282 全集 | 095 全集 | 新增（282−095） | 来源节点 |
| --- | --- | --- | --- | --- |
| Consume | 27,590 | 4,433 | **23,414** | `String_000.wz/Consume.img` vs `string095.wz/Consume.img` |
| Cash | 4,456 | 680 | **3,892** | 同上 `Cash.img` |
| Eqp（24 子类） | 61,531 | 30,287（18 子类） | **34,022** | `Eqp.img/Eqp/<子类>` 逐子类 |

**Eqp 新增按子类分布**：Hair 13,151 / Face 8,108 / Weapon 2,573 / Cap 1,986 / Longcoat 1,891 / Shoes 1,190 / Accessory 1,060 / Cape 880 / Ring 849 / PetEquip 756 / Bits 715 / Android 311 / Glove 256 / Coat 72 / Shield 52 / Taming 52 / Skin 49 / Pants 44 / AuthenticForce 8 / Skillskin 7 / ArcaneForce 7 / Dragon 4 / Jewel 1。
- **095 完全没有的 6 个子类**：Skin / Skillskin / Jewel / Bits / ArcaneForce / AuthenticForce（版本跃迁硬证据）。

**版本标记型新增（真"282 时代"新内容，非旧号补齐）**：

| 号段 | 类别 | 代表 ID → 名称 | live 存在性（`catalog_String.json` 实测） |
| --- | --- | --- | --- |
| 28xxxxx | Consume | `2833388 <21週年 楓之谷學院> 補充學分券`、`2832977 공룡이 되는 꿈... 라이딩(90일) 교환권` | ❌ 不存在（新增候选） |
| 294xxxx | Consume | `2945000 女媧的血輪眼`、`2943000 木神句芒的葉子` | ✅ 已存在（部分已移植） |
| 56xxxxx | Cash | `5681546 欣梅爾時裝套組交換券`、`5681547 芙莉蓮時裝套組交換券(睡衣)`、`5681548 尤貝爾時裝套組交換券` | ❌ 不存在（新增候选） |
| 58xxxxx | Cash | `5880000 MVP超級力量加持`、`5870007 休菲凱曼的巨大魔法帽：寵物第2季` | 5880000 ❌ / 5870007 ✅ |
| 1xxxx / Skin | Equip | `12000 奶油皮膚`…`12020 乳牛護膚` | `00012000.img` ✅ / `00012021.img` ❌（部分落地） |

**注意**：Consume 前 20（`2000024 十字獵人體力藥水` 等）是"095 缺、282 补的旧号"，不是 282 新时代新增；Cash `5002048/49/50` 名称为 `aa`，疑似占位/测试条目（未验证）。

## 4. 装备/道具移植流水线（可执行，未执行）

遵循 AGENTS.md §3.1 硬门禁（禁止裸拷 .img / 禁止只 `change_key` 不过 `batch_convert_key`）：

```text
① 选资源：从 §3 高号段候选挑目标 ID（如 5681546 芙莉莲时装券、2833388 周年券）
② 源端加载：orange-wz load_files(282 wz, key=零IV AAAAAA== + 128B key, exclusive:false)
   - 装备外观必须同时取 <类别>/<ID>.img（基础层）与 <类别>/_Canvas/_Canvas.wz（特效层）
③ 依赖链补全（skill 门禁 6）：Item 图标 → String/<ID> 名称 desc → Character 部件 → Effect/Sound（按类型）
④ 导出 staging：save_as 到异于 loaded 根的路径（禁止回写源根）
⑤ 转 key：batch_convert_key(目标=GMS TSPHKw== + 对应 key, verify:true) 独立输出目录
   - change_key 单独不可作过关证据（AGENTS.md §3.1 本轮教训）
⑥ 拆成 live 格式：按 live 8 位 ID 命名规则落 Data/Character/000<ID>.img；
   String 名并入 Data/String/{Cash,Consume,Eqp}.img（经 MCP mutate，禁手工二进制）
⑦ unload_all → 原子替换进 live（客户端必须关闭）→ --resource-probe / 短启验收
⑧ 验收信号：目标 ID 出现在 catalog / UI 可见图标与名称 / 进程不 0xc0000374（堆损坏）
```

**外观道具特别注意**（skill 门禁）：仅有图标不够——时装/武器外观要 Character 部件齐全，否则角色身上缺图；不确定时先问用户"完整同步 vs 仅图标预留"。

## 5. 其他功能评估（不移植，仅结论）

| 功能 | 判断 | 依据 |
| --- | --- | --- |
| 6 转共通 3 技 / 起源技能机制 / 伤害调整 | ❌ 不可独立移植 | 服务端逻辑，客户端无独立资源锚点 |
| 赫卡忒 SKIN 皮肤系统 | ⚠️ 皮肤 img 可移（Eqp/Skin 子类），SKIN 分页 UI 不可移 | 分页需 handler + 服务端字段 |
| 露希妲梦幻装备 / 变身燃烧 | ❌ 整套活动系统 | 专属职业数据 + 独立装备体系 + 服务端开关 |
| 各类新 UI（Hexa/Familiar/Arcane/myHome/Soul/Cube） | ❌ 搬了是死界面 | `server.properties:15-30` 全 false + v83 无 handler + 282 专属协议 |
| 协议层（file-report-2825.bin/preauth/MS950） | ❌ | `server.properties:9-12`，依赖服务端 |

## 6. 未验证 / 需用户拍板

1. **全量 61,328 ID 清单未落盘**：本轮遵守"不写用户/项目临时文件"约束，只交付统计 + 样本；需用户指定输出路径（如本 `evidence/`）授权后重导为 csv/txt。
2. **095 `Character.wz`（1.64GB）美术差集未做**：Eqp 基线取自 String 名表，非美术本体；如需"美术资源"差集需解析该大包或改用 live 散 img 文件名集合（62539 个，未系统比对）。
3. **正式 BeiDou live 差集未做**：只做了 3 个样本存在性抽查 + 计数；未把 282 全量与 live `catalog_*.json` 做正式差集。
4. **低号段补齐混淆**：Consume 前 20 是 095 缺号补齐，非 282 新增；判定"282 时代新增"须看高号段（§3 表）。
5. **`feature=false` 语义**：`server.properties` 30 个 false 是"本基线关闭"还是"代码未实现"未区分（未 REA 服务端 149MB 混淆 jar）。
6. **真机未验**：§4 流水线全程未执行；§5 评估均为静态证据。

## 7. 本轮实际改动

- `AGENTS.md:26`：IV 口径从"两条路径都用 GMS `TSPHKw==`"改为按客户端版本选 IV（282/192=零 IV、095=CMS、.nx 回退=GMS），附源码与实测依据。**仅此一处文档改动，未碰任何业务代码 / live 资源**。
- 当前分支 `feature/dev_0.0.1` 有 40+ 个会话前既存未提交修改，本轮**未触碰**（改动前已记录 git status）。

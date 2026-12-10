# 传送门光柱 — 083 门绘制 IDA 取证结论（2026-12-10）

## 取证环境
- IDA MCP：`http://127.0.0.1:13337/mcp`（在线）
- IDB：`E:\project\_ida_beidou\BeiDou.exe.i64`（模块 BeiDou.exe，imagebase 0x400000，hexrays ready）
- 函数未命名（`sub_` 前缀），按已知地址 + xref 导航。只读，未改任何字节。

## 已证实（逐地址）

### 1. RestorePortal @ 0x71165A（CPortalList::RestorePortal，size 0xCB9）
083 加载地图时按 portal 子节点的 `pt`（字段 `v177+8`）**分派动画**，反编译关键分支：

| 源码行（反编译） | pt 值 | 挂载动作 |
|---|---|---|
| `0x711f0a if (*(v177+8)==6)` | **6 (WARP)** | 走 `sub_52B922`（独立特殊路径），**不挂常规 pv 动画** |
| `0x711f9c if (v105==7 \|\| (v106=v105-2)==0)` | **7 (SCRIPTED)** / **2 (REGULAR)** | `goto LABEL_73`（0x711fac）→ `sub_712313` 构造并挂载常驻动画 |
| `0x712147 if (v105<=11)` | **10/11 (HIDDEN/SCRIPTED_HIDDEN)** | 挂 `sub_467BF5(v177+48, ...)` 指向的动画（三态 ph/psh 系） |
| `0x712138 if (v105==9)`、`0x71214c if (v105<=13)` | **9 (SCRIPTED_TOUCH)** / 12/13 | `LABEL_104`（no-op，不挂常驻动画） |
| `0x711fa6 if (v107==1)` | 4 | `goto LABEL_73` |

- `sub_52B922`（0x52B922）反编译：仅 `sub_5395B0(-1)` 建对象写两个字段后返回，**无动画挂载**。
- 加载的 WZ 动画属性名是全局字符串 ID（1707/1708/1709/1710/1712/4385 等连续号，对应 `MapHelper.img/portal/game` 下 pv/ph/psh 节点）。
- `v6 = *(v177+40)==0`（0x711dbb）参与的是 checksum 计算（`v3[16] ^= ...`），**不是** portal 有效性判断。

### 2. 门交互函数 xref
- `FindPortal @0x712AB1`（按键通道）调用点：`0x94E036`(sub_94DF9B)、`0x969CEA`(sub_969BF9)。
- `FindPortal_Collision @0x712B61`（碰触通道）调用点：`0x94C57F`(sub_94C4F8)、`0x94DAF8`(sub_94DAC6 = CheckPortal_Collision)、`0x96D9F8`(sub_96D95E)。
- `CheckPortal_Collision @0x94DAC6` 唯一调用点：`0x94B9C4`（sub_94A144，size 0x1CE0）。
- `RestorePortal @0x71165A` 唯一调用点：`0x529CCC`（sub_529BB4）。

## 与本端代码对照

| 结论 | 083（IDA） | 本端（源码） | 是否一致 |
|---|---|---|---|
| pt=6 无常规动画 | 走独立路径不挂 pv（`0x711f0a`） | `MapPortals.cpp:52-53` 过滤 tm≥999999999 的 WARP | 方向一致（都排除 pt=6 装饰门） |
| pt=7/2 挂常驻动画 | 都走 LABEL_73 挂 pv | `MapPortals.cpp:64-68` 把 SCRIPTED/REGULAR 都给 regular_anim(pv) | **一致** |
| pt=10/11 挂三态 | 独立 ph/psh 系 | `MapPortals.cpp:59-63` hide={ph,psh} | 一致 |

## 关键结论与证据边界（诚实）

1. **"隐藏门用 ph/psh、可见门用 pv"这条得到 IDA 支持**：pt=10/11 与 pt=2/7 走完全不同的动画加载分支。
2. **"083 对这个 pt=7 门（in03, tm=999999999）不显示光柱"未获静态反编译支持**：RestorePortal 在 LABEL_73 挂动画时**没有对 tm 做有效性判断**，pt=7 与 pt=2 同路径。也就是说，083 原生**理论上会给这个门挂常驻 pv 动画**。上一轮"本端漏过滤 SCRIPTED"的推测，从 IDA 看不足以定性为 bug——083 可能本就显示。
   - 若要坐实，需：动态真机对照（同图正确 083 客户端该位置是否真有光柱）或继续解析 1712/4385 等字符串 ID 对应的确切节点名。
3. **"爬绳到顶进图"的 climbing 门禁**：IDA 侧确认碰撞检测在 `CheckPortal_Collision` 里按 pt 分派（0x94dd65 `if (v6[7]==999999999) return` 确认无目标门被拒）；但**是否在 climbing 状态下屏蔽 portal，本次未在 IDA 侧定论**。本端 `Stage.cpp:456` 的 `!is_climbing()` 门禁是否偏离 083，仍需动态取证。

## 下一步（未执行）
- A：真机对照——在正确 083 客户端看该位置是否显示光柱；若也不显示，则本端光柱另有来源（如 weather/door 装饰）。
- B：深挖 IDA 字符串 ID 1712/4385 对应节点名，确认 LABEL_73 挂的究竟是不是 pv。
- C：IDA 追 sub_94A144 在 climbing 态是否调用 CheckPortal_Collision。

## 声明
以上全部为静态 IDA 反编译 + xref 证据，未动态调试、未真机点测、未改任何代码。

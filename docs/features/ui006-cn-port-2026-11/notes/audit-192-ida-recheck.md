# 192 客户端 IDA MCP 复核：魔女森林(CN_50100) / 突破石(CN_Limitbreakthrough)

- 任务：只读复核 192 客户端 IDB 中是否存在两个 UI 的原生逻辑/协议证据，对照已移植实现。**唯一写文件 = 本文档**；未改任何业务文件、未对 IDB 执行写操作（两个会话均 `idb_close(save=false)`）。
- 执行：子 agent `audit-192-ida-recheck`；时间 2026-11-25（Asia/Shanghai）。
- 结论摘要（先给结果）：**旧结论成立，已独立复核并补强**。IDB 可正常打开（`prefer_headless`，2–4 秒）；`server_health` 显示 3 函数 / 10 字符串 / `hexrays_ready=true` / `strings_cache_size=10`。**全部目标关键词 0 命中**（IDA 缓存 + 反汇编 listing + find_bytes ASCII/GBK/UTF-8 + 53MB 原始 exe 全文扫描，四条独立路径均 0）。`run_auto_analysis=true` 重开后函数数仍为 3、`is_analyzing=false`。加壳实证明确：段熵 7.88–7.99、随机段名、`zytsjlrd` 段 0xED3400 字节高熵数据、`llbfkknc` 段仅 3 个解密存根函数。**192 静态不可取证；两个 opcode（0x3719/0x371B 等）及字段结构均为移植侧自定义值，无法从该二进制证实或证伪，只能靠运行期抓包。**

---

## 1. IDB 打开与 server_health（任务 1）

| 项 | 值（本次实测） |
| --- | --- |
| IDA MCP 端点 | `http://127.0.0.1:13340/mcp`，`ida-pro-mcp` v1.0.0，66 工具 |
| 打开前 `idb_list` | 3 个 GUI 会话（v095 / `Angel.i64` / `MapleStoryT.i64`），**无 192 会话** |
| `idb_open` #1 | `input_path=E:\MXD\【2023.8.8江浩生日福利】怀旧岛192整合版\怀旧岛192客户端\冒险岛online192\MapleStory.exe.i64`, `mode=prefer_headless`, `run_auto_analysis=false`, `build_caches=true`, `init_hexrays=true`, `idle_ttl_sec=3600` → **成功**，session `e2ba5540`，耗时 2.4s |
| server_health #1 | `input_path` = 上述 `.exe.i64` 对应 `MapleStory.exe`（路径正确）；`module=MapleStory.exe`; `imagebase=0x140000000`; `auto_analysis_ready=true`; `hexrays_ready=true`; `strings_cache_ready=true`; **`strings_cache_size=10`** |
| 关闭/重开 #2 | `idb_close(e2ba5540, save=false)` → `idb_open(run_auto_analysis=true)` → **成功**，session `01327e2b`，耗时 3.3s；`strings_cache_size=10` 不变 |
| 自动分析结果 | 4 次轮询（间隔 12s）：`is_analyzing=false` 始终；`survey_binary.statistics.total_functions` 始终 = **3** |
| 最终收口 | `idb_close(01327e2b, save=false)` → `success:true, saved:null`（未写 IDB） |

`survey_binary.statistics`（两种打开方式一致，逐字引用）：

```json
{"total_functions":3,"named_functions":1,"library_functions":0,"unnamed_functions":2,
 "total_strings":10,"total_segments":8}
```

> 说明：任务书提到的 `tools/_ida_probe.py` 在磁盘上实际是一个**目录**（内含 chatgroup.py/schema.py），不是文件；`tools/_ida_idb.py` 会因读取它而失败。本次直接用 `_ida_192_recon.py` 中自带的 `post()` 实现同样的 initialize → tools/call JSON-RPC 流程，绕过该缺失文件。此为工具脚本层面的小问题，与 IDB 本身无关。

## 2. 关键词搜索证据（任务 2）

所有调用均针对 session `e2ba5540`（无自动分析）与 `01327e2b`（自动分析）之一；下表为逐条原始返回。

### 2.1 IDA 字符串缓存 `find_regex` — 全部 0 命中

| pattern | 返回 |
| --- | --- |
| `CN_50100` | `{"n":0,"matches":[],"cursor":{"done":true}}` |
| `Limitbreakthrough` / `LimitBreakthrough` / `limitbreak` / `breakthrough` / `[Ll]imit[Bb]reak` | 同上，`n:0` |
| `WitchForest` / `witch_forest` / `[Ww]itch` | 同上，`n:0` |
| `UIWindowCN` / `50100` / `CN_` / `UI/` / `\.img` / `[Bb]utton` | 同上，`n:0` |

### 2.2 反汇编 listing `search_text`（`code_only=false, include=all`）

| 搜索词 | 返回 |
| --- | --- |
| `CN_50100` | `{"n":0,"hits":[]}` |
| `Limitbreakthrough` | `{"n":0,"hits":[]}` |
| `WitchForest` | `{"n":0,"hits":[]}` |
| `UIWindowCN` | `{"n":0,"hits":[]}` |
| `魔女森林` | `{"n":0,"hits":[]}` |
| `50100` | `n:30`，但**全部是 `___` 段 64-bit 常量里的数字子串巧合**，非字面量。例：`___:0000000140150100 dq 58986A52418B3AD4h, 82726EFE9DEC98A9h, 201590E346A8C856h`。下方 §2.4 的 `find_bytes` 对 ASCII `35 30 31 30 30` = 0 命中，可反证这不是目标字符串。 |

### 2.3 `find_bytes`（IDA 内，ASCII + GBK + UTF-8）

| 目标 | 字节 | 命中 |
| --- | --- | --- |
| `CN_50100` | `43 4E 5F 35 30 31 30 30` | **0** |
| `Limitbreakthrough` / `LimitBreakthrough` | `4C 69 6D 69 74 ...` | **0** / **0** |
| `WitchForest` | `57 69 74 63 68 46 6F 72 65 73 74` | **0** |
| `UIWindowCN` | `55 49 57 69 6E 64 6F 77 43 4E` | **0** |
| `50100` | `35 30 31 30 30` | **0** |
| `魔女森林` GBK `C4 A7 C5 AE C9 AD C1 D6` / UTF-8 | — | **0** / **0** |
| `突破石` GBK `CD BB C6 C6 CA AF` / UTF-8 | — | **0** / **0** |
| `魔女` GBK/UTF-8、`突破` GBK/UTF-8 | — | **0** 全部 |
| `0x3719` / `14201` ASCII | — | **0** / **0** |
| `CN_`（4 处） | — | `0x141811eda`, `0x141819a6b`, `0x1419e9af3`, `0x1419f7d74`；上下文均为高熵乱码，如 `43 4E 5F CE 40 1E 68...`、`43 4E 5F 57 64 63 32 68 46 3E...`（`CN_Wdc2hF`），系密文中随机巧合，**非有效 CUI 类名** |
| `CUI`（1 处） | — | `0x148f4f92f`，上下文 `... 0x48 0xa0 0x43 0x55 0x49 0x71 0x44 0x51 ...` = "CUIqDQ" 落在随机字节流中，**不是 CUI 类字符串** |

### 2.4 对 53MB 原始 exe 的独立全文扫描（绕过 IDA 缓存，只读）

文件大小 53,164,624 B；`0` 命中：`CN_50100`、`Limitbreakthrough`、`LimitBreakthrough`、`limitbreak`、`breakthrough`、`WitchForest`、`witch_forest`、`UIWindowCN`、`50100`、`Cube_InGame1`、`魔女森林/突破石/魔女/突破`（GBK 与 UTF-8）、大小写不敏感的 `cn_50100/limitbreak/breakthrough/uiwindowcn/cube_ingame/witch/50200/50100`。

可见 ASCII 串共 17,851 条（≥8 字符）。与业务相关的：`CN_` 2 条（均随机乱码）、`UI/` 11 条（均乱码）、`CUI` 在可见串中 **0** 条；`http` 34 条全为 DigiCert 证书链 URL。业务字符串完全不存在。

### 2.5 函数/导入兜底

- `func_query(name_regex=UI|Cube|Limit|Break|Witch|CUI|CWnd|Send|Net|CN|50100)` → 每次均 `{"data":[],"next_offset":null}`（11 个模式全 0）。
- `imports`：`kernel32!lstrcpy @ 0x14749b047`，唯一一条；`survey_binary.imports_by_category` 中 crypto/network/file_io/process/registry 全空。
- `entity_query(strings)` 全部 10 条：`F<PF<ZF<dF<rY`、`lstrcpy`、`ImmSetConversionStatus`、`kernel32.dll`、`IMM32.dll`、`MapleStory.exe`、`ZtlTaskMemAllocImp/FreeImp/ReallocImp`、嵌入式 manifest XML。无一条与 UI/协议相关。
- `entity_query(names)` 全部 21 条：TLS 桩、导入名、上述字符串地址名、`start`、`ExceptionDir`。无一条业务符号。

### 2.6 opcode 常量核实（任务 2/4 关键）

| 查询 | 结果 |
| --- | --- |
| `find(type=immediate, targets=[0x3719/14105])` | `{"matches":[],"count":0}` |
| `find(type=immediate, targets=[14201])` | `{"matches":[],"count":0}` |
| `find(type=immediate, targets=[50100])` | `{"matches":[],"count":0}` |
| `find(type=data_ref|code_ref, targets=[0x3719/14201/50100])` | 6 种组合全部 `matches:[]` |
| 原始 EXE 小端字节 | `19 37`(0x3719) 出现 514 次、`79 37`(14201) 414 次、`b4 c3`(50100) 511 次——均为高熵密文里的随机 2 字节巧合；作为 32-bit 立即数 `19 37 00 00` / `79 37 00 00` / `b4 c3 00 00` 全文 **0** 次。 |

**明确回答：192 客户端里魔女森林/突破石的协议 opcode 找不到。** 不论在 IDA 字符串/函数/立即数/引用缓存，还是在密文字节与可见 ASCII 串中，均无 `0x3719`/`0x371A`/`0x371B`/`0x371C`/`0x371F` 或任何等价 CUI 类名的证据。**不编造 opcode。**

## 3. UI 打开/发包函数、decompile、xrefs（任务 3）

**无对象可 decompile**：全库仅 3 个函数，均为加壳存根，已逐字反编译：

```c
// 0x149c88000 start  (size 0x9)
void __noreturn start(){ sub_149C88009(); __debugbreak(); }

// 0x149c88009  (size 0x43) —— 自检 0xCC 后调用解密存根
__int64 __fastcall sub_149C88009(__int64 a1, __int64 a2, __int64 a3, __int64 a4){
  v4 = v6 - 15548424;
  if ( *v6 == 0xCC ) { *v6 = 0; v4 = sub_149C8804C(a1,a2,a3,a4); }
  return v7;
}

// 0x149c8804c  (size 0x30) —— 32-bit XOR+ADD 滚动解密存根
__int64 __fastcall sub_149C8804C(/* 8 args */){
  for ( i = v13 >> 2; i != 0; --i ) { *v8 ^= v14; *v8++ += v15; }
  return v11;
}
```

`xrefs_to`：`start` 0 引用；`sub_149C88009` 仅被 `start+3` 引用；`sub_149C8804C` 仅被 `sub_149C88009+0x3b` 引用。调用链只有 `start → 自检 → 解密存根`，**没有 UI 打开函数、没有 Send/发包函数、没有资源路径拼接、没有按钮分支、没有动画状态机**。因此任务 3 的 opcode 常量/资源路径拼接/按钮分支/动画状态机证据在本 IDB 中**全部不存在**，不作推断。

## 4. 加壳实证（任务 4）

PE 头（原始 exe）：`machine=0x8664`, `nsec=7`, `timestamp=0x63116b59`, `imagebase=0x140000000`, `entryRVA=0x9c88000`（落在 `llbfkknc` 段）。

| 段名 | VA | VSize | RawOff | RawSize | Shannon 熵 | 零字节占比 |
| --- | --- | --- | --- | --- | --- | --- |
| （空/空格名） | 0x1000 | 0x0741e000 | 0x1000 | 0x020f0200 | **7.884** | 0.4% |
| `.rsrc` | 0x741f000 | 0x7bbc0 | 0x20f1200 | 0x1a600 | **7.987** | 1.2% |
| `.idata` | 0x749b000 | 0x1000 | 0x210b800 | 0x200 | 1.205 | 86.3% |
| （空名） | 0x749c000 | 0x01918000 | 0x210ba00 | 0x200 | 0.272 | **97.3%** |
| `zytsjlrd` | 0x8db4000 | 0x00ed4000 | 0x210bc00 | 0x00ed3400 | **7.963** | 0.9% |
| `llbfkknc` | 0x9c88000 | 0x1000 | 0x2fdf000 | 0x200 | 4.223 | 51.2% |
| `.pdata` | 0x9c89000 | 0x002d1000 | 0x2fdf200 | 0x002d0800 | 7.198 | 6.9% |

实证要点：

1. 首段虚拟大小 0x741e000（约 121MB）而物理仅 0x20f0200（约 33MB），且熵 7.884 —— 典型加壳/压缩布局（旧记录「熵 7.90」与此一致，四舍五入口径不同）。
2. 随机段名 `zytsjlrd` / `llbfkknc`（无语义），后者正好容纳入口和 3 个函数。
3. `zytsjlrd` 段 0xED3400 字节高熵 7.963，是加密的游戏主体；`.rsrc` 7.987（其中含 DigiCert 证书链）。
4. 解密 stub 地址：`0x149c8804c`（XOR+ADD 滚动掩码），由 `0x149c88009` 在检测到 0xCC 断点字节时调用（自修改/反调试触发解压）。
5. 全部分辨率路径：`find_regex` / `find_bytes` / `search_text` / 原始 exe 扫描 / `func_query` / `imports` / `entity_query`，全部无业务字符串与函数。

**结论：192 静态不可取证；交互形态只能靠资源（WZ/IMG）+ 参考视频推断。** 这不是"没找到"，而是"加壳后静态分析对象不存在"——运行期内存里可能有逻辑，但本 IDB/本 exe 无法证明，本次也未做动态附加/抓包（在线客户端含 BlackCipher/Xigncode，本次未做动态取证）。

## 5. 资源侧旁证（来自仓库既有 orange-wz 导出，非本次 IDA 成果）

`docs/features/ui006-cn-port-2026-11/evidence/uicn_full_tree.json`，根 `UIWindowCN.img`，`rootPath=192客户端\Data\UI\UI_006.wz`：

- `CN_Limitbreakthrough`（7 子节点）：`backgrnd`, `backgrnd2`, `backgrnd3`, `backgrnd4`, `Effect`, `BtOk`, `BtOnemore`。
- `CN_50100`（28 子节点）：`backgrnd`, `button:Help`, `button:Close`, `Number`, `Timer`, `layer:reward50Bg0..4`, `layer:reward100Bg0..4`, `layer:miracleTime`, `button:50`, `button:50X10`, `button:100`, `button:100X10`, `Grade`, `Type`, `specialRewardCover0/1`, `popUp`, `Result`, `button:Notice`, `Notice`。

这些节点名只能推断按钮/动画/数据字段的**资源层语义**，不是协议证据。

## 6. 与已移植实现对照（结论）

仓库 `docs/features/ui006-cn-port-2026-11` 的已移植实现：

- `README.md:42` 魔女森林 C→S `0x3719`(14105)，`AUDIT-FIX-2026-11-24.md:45` 双端 `0x3719/0x371B`/`0x371A/0x371C`，`COMPLETE-2026-11-24.md:32` 广播 `0x371F`。
- `notes/audit-197-vs-port.md` 已核实 197 服务端源码同样 0 命中，并声明这些 opcode 是移植侧自定义。

本次 192 IDA 复核结论与之**完全一致**：

| 对照项 | 192 静态证据（本次） | 判定 |
| --- | --- | --- |
| `0x3719` / `0x371A` / `0x371B` / `0x371C` / `0x371F` | immediate/data_ref/code_ref 全 0；小端 2 字节偶合无协议意义 | **无法证实也无法证伪**；自定义值，不能宣称与 192 原生协议一致 |
| Send 包结构 `[byte action][byte drawType]` / `[byte action][int itemId]` | 无函数、无字符串、无 xref 可提取 | **无来源可核**；仅与资源按钮名语义相容 |
| `CN_50100` / `CN_Limitbreakthrough` UI 逻辑 | 无原生入口 | 移植走「资源 + 自建 UI + 自建协议」是当前唯一现实路径，且必须标注"未经 192 运行期抓包验证" |
| "只移植资源 + 自建 UI、无协议" | 192 侧静态证据支持其必要性 | 与旧结论一致，仍成立 |

**不声称真机验收**：本次为纯静态/离线字节取证，未做进游戏点测、发包或抓包。

## 7. 复现方式与只读声明

本次新建的临时脚本直接通过 heredoc 传给 `python -`（exec 于内存中），**未落盘任何工具脚本**；仅写了本文档。使用的 MCP 工具均为查询类：`server_health`, `idb_list`, `idb_open`, `idb_close(save=false)`, `survey_binary`, `list_funcs`, `func_query`, `entity_query`, `find_regex`, `search_text`, `find_bytes`, `find`, `decompile`, `xrefs_to`, `get_bytes`, `tools/list`；未调用任何 `patch`/`rename`/`define_func`/`idb_save` 等写操作。两个 192 会话关闭返回 `saved:null`。其它会话（v095/Angel/T）未触碰。

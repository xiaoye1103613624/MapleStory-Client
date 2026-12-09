# beidou083 IDA 对照证据摘要（2026-12-09）

来源：`tools/_ida_mcp_beidou.py` → beidou083 IDB `E:\project\_ida_beidou\BeiDou.exe.i64`
（server_health ok，hexrays ready，imagebase 0x400000）。IDB 无符号名，均按地址。只读，未改任何文件/IDB。

## 1. 每次对话初始化清滚动偏移（本次 P0 的原生依据）
- `sub_9AC552`(NPC 对话内容初始化)：
  - `*(_DWORD*)(this+144)=0` @0x9ac5aa
  - `*(_DWORD*)(this+140)=0` @0x9ac5a4
  - `*(_DWORD*)(this+136)=0` @0x9ac59e
  - `this[124]=a2`(dtype)、`this[160]=a3`、`this[168]=a6`
  - 构造 slider 参数：`v9[3]=unitrows(sub_9A3DF6)`、`v9[4]=rowmax基准(sub_9A3D07)`
  - 调 `sub_99DD54` 解析文本 → `this[136]=结果高度`；`if(dtype==4) this[136]+=24`
- `sub_746DFF`(OnAskNumber)：`v19=0 @0x746e82`，尾段清 offset 类字段。
- 结论：原生每次新对话把滚动状态归零；当前端旧实现不清 `offset` → P0 根因。

## 2. 可视带/命中统一用行框顶 + offset
- 绘制裁剪 `sub_9A3E9F`：
  - `v7 = elem[28] - *(this+144)` @0x9a3f72（+144 = +0x90 = 滚动 offset）
  - `if (v7 < -48 || v7 >= *(this+140)+24) continue` @0x9a3f8c
- 命中 `sub_9ABEBD`（入口 0x9abebd，0x9ABF46 是其中一条指令）：
  - `v6 = elem[28] - *(this+36)` @0x9abf0d（+36 = +0x90，同一 offset）
  - `if (v6 >= -48 && v6 < *(this+35)+24)` @0x9abf23
  - X：`v8=*(this+32); if(v8+elem[24] < a2 && a2 < v8+elem[24]+elem[32]+8)` @0x9abf46 → **右界 +8**
  - Y：`if(*(this+33)+v6 < a3 && a3 < elem[28]+*(this+33)+elem[36]-*(this+36))` @0x9abf67 → **高度=elem[36]（行框）**
- `elem[28]/elem[36]` 由 `sub_9A2D95` 定义：`result[7]=累加Y+(选项缩进10)-elem[36]`、`result[11]=elem[36]+1` → elem[28]=行框顶，elem[28]+elem[36]=行框底。
- `sub_9A2D01` 把跨行标签合成单逻辑项（汇总 min/max 行号、最大行高）。
- 结论：原生 draw/hit 同一坐标系（行框顶−offset），当前端旧实现 draw 用 ls、hit 用 hit_h 分叉 → P1-A；单一 box 无法覆盖折行第二行 → P1-B。

## 3. 滑块 thumb→offset
- `sub_9AC4BE`：`if(a2==1001 && a3∈[0x12C,0x130]){ *(this+36)=8*a4; ... }` @0x9ac4eb → **offset = 8 × thumb_row**（8px/行）。
- `sub_9AC3B4`：点击/拖动每 8px 移一行，回发 `WM_COMMAND(1001, 300/301, row)`。
- `sub_9A3DF6`：unitrows=8（talk 类）/2（其他）。
- 结论：原生也是「行×行高」离散步进，当前端 `offset += unitrows`、`scroll_step=18px` 同构；「thumb 像素步≠18px」不是 bug。

## 4. speaker&4（撤销先前疑点）
- `sub_7467AB`：
  - `if((a5&4)!=0) a3 = sub_406629(a4)` @0x7467c4 → &4 读 override npc id
  - `v13=(a5&6)==0` @0x746872；`v12[441]=!v13` @0x746884
  - `sub_9AC552(0, a3, ...)` @0x74685f → override id 传入对话初始化
- 当前端 `change_text` `(speakerbyte&6)==0`（UINpcTalk.cpp:1405）同构，**不改**。

## 5. 令牌解析（备用，未改动）
- 切词 `sub_9A264F`；分类 `sub_9A2DE0`（kind 0–17，'E'→2/#L→1/?→17 等）；主循环 `sub_99DD54` switch；大小写分叉展开器（大写多走 `sub_98CF56` 资源表，小写走 `sub_5CF63E/sub_A2858C/sub_4AC308`）；闭合#吞噬 `sub_9A283B`（按字符分叉，部分分支吞下一个 #）。
- 当前端 `format_text` 采用统一 `find('#',begin+2)`，文案占位符结果与原生对齐；闭合#吞噬策略不同但未发现当前脚本触发的显示差异。本轮未改解析主体。

## 局限
纯静态 IDA，无运行时验证；IDB 无符号名；sub_99DD54 的 COM VARIANT 展开只还原 kind 映射与关键串，未逐字还原每个 #X 业务语义。

# 083 (BeiDou.exe) BossHP 血条 — IDA 只读取证

- IDB: `E:\project\_ida_beidou\BeiDou.exe.i64`, module BeiDou.exe, imagebase 0x400000, Hex-Rays ready
- 工具: `tools/_boss_probe.py`（raw JSON-RPC → 127.0.0.1:13337/mcp），只读工具集
- 时间: 2026-12-07

## 字符串锚点
- 0xaf4fbc `UI/UIWindow.img/DualMobGauge/Mob/9700036`
- 0xaf4fe8 `UI/UIWindow.img/DualMobGauge/gauge`
- 0xaf500c `UI/UIWindow.img/DualMobGauge/text`
- 0xaf5030 `UI/UIWindow.img/DualMobGauge/backgrd`
- 0xaf4e98 `UI/UIWindow.img/PartyRace/Stage/number2` / 0xaf4dd8 `PartyRace/Stage/backgrd`

## 函数簇（0x56b000-0x56e000，共65个）与三条 vtable

### A. DualMobGauge（双怪血条）— vtable `off_AF4F84` @ 0xaf4f84
| vtable 项 | 地址 | 函数 | 作用 |
|---|---|---|---|
| +4 | 0xaf4f88 | **sub_56C9B7** (0x866) | 构造：加载 backgrd/text/gauge/Mob/9700036 + PartyRace number2(条件 dword_BF14EC) + backgrd |
| +28 | 0xaf4fa4 | **sub_56D274** (0x46e) | **draw/主状态机**：血条像素 + 双 hp 切换 + clamp |
| +40 | 0xaf4fac | sub_56D6E2 (0x212) | setter：atoi(String) 写入 slot，检查 this+513/+516 |
| +48 | 0xaf4fb4 | sub_56D21D (0x57) | 布局：fontTime/backgrnd，a1[7]=26,a1[8]=50,a1[9]=110,a1[10]=140,*a2=304,*a3=5 |
| +24 | 0xaf4fa0 | sub_56C89A (0x4) | 返回 26（type id） |

### B. MobGage（单体血条）— vtable `off_AF4F30` @ 0xaf4f30
| 地址 | 函数 | 作用 |
|---|---|---|
| 0x56C835 (0x65) | 构造 | this+506..516 清零，写 vtable `off_AF4F84/38/34/30` |
| 0x56C8C2 (0xf5) | 析构 | COM 引用释放 (this+509/510/511/513) |
| **0x56C59C (0xbe)** | **update 状态机** | 读全局 `dword_BE7918`+14520/14524/14528，比较缓存 this+515/+516/+517，差异时 vtable+108 设动画帧 `23*val+332` / `23*val+336` |
| 0x56C6B1 (0x184) | 重绘辅助 | this+2036 存在时刷 sprite |
| 0x56C89E | type | — |

### C. PartyRace Result（同簇无关）— vtable `off_AF50AC`：sub_56D8F4/56D9E9/56DCA4/56D93E(type=27)

## sub_56D274 draw 核心（反编译逐行）
- 0x56d297-0x56d318：`sub_406455(&v40,5479)` + `sub_474334` + `sub_406455(&v38,5480)` 双 bool 开关判定（COM 对象引用比较）；任一失败 → LABEL_60（早退）
- 0x56d360：`*(this+506)=atoi(String)`（怪物1 hp%）；0x56d3aa：`*(this+507)=atoi(String)`（怪物2 hp%）
- 0x56d3b5：`v10=sub_67CD28(&loc_9402C5)`；0x56d3ce `v11=sub_416563(v10+124, [v10+132])/2`
  - `sub_416563` = 校验解包（`v3^_rotl(v2,5)`，校验 `v2+_rotr(v3^0xBAADF00D,5)==a2`，失败抛 `AVZException`）——反篡改数据完整性校验
- 0x56d3dd-0x56d3f5：`if (v11-hp<=0) v=0 else v=v11-hp`（**clamp 下限**）
- 0x56d402/0x56d414：`v39=322*v12/v11`，`v38=322*v13/v11`（**322px 血条宽度换算**）
- 0x56d41c/0x56d42b：`if (v12>0 && v39==0) v39=1`；`if (v13>0 && 322*v13/v11==0) v38=1`（**clamp 上限：有血至少1px**）
- 0x56d43a：`if (*(this+508)!=0)` 启用判定；0x56d44d `sub_402FAB(0,3)` 设色
- 0x56d4f9：vtable+140 画 322 宽背景（0xFFFFFF）
- 0x56d562-0x56d622：两段 `do...while` 逐格画填充：`322-v39` 与 `322-v38`，x 从 54/16 步进、`v24=53` 递减（**左右双向填充**）
- 0x56d64c：vtable 画 `(0,7)`；0x56d694：画 `(382,9)`（text/label 位置）
- 0x56d4ac/0x56d4c1/0x56d6cc：COM 引用计数释放 `sub_428D13`，`String!=nullptr` 判空

## sub_56C9B7 构造 sprite 加载顺序（全部 HRESULT 检查 `sub_A5FDE4`）
1. 0x56ca0c backgrd → 0x56ca19 sub_406472 → 0x56ca27 sub_403A93
2. 0x56cad4 text
3. 0x56cb9c gauge
4. 0x56cc64 Mob/9700036（boss 头像 sprite）
5. 0x56ceb1 PartyRace/Stage/number2（**条件** `dword_BF14EC != 0`）
6. 0x56cfd0 PartyRace/Stage/backgrd
- 对象槽 this+2032/+2052；末尾 `dword_BF14EC`/`this+514` 判空才继续

## 结论
083 原生是 **两个独立 CUI 类**：MobGage（单体，tag 值驱动动画帧）+ DualMobGauge（双怪，322px 血条 + 双向 clamp + 校验解包）。两者均通过全局 `dword_BE7918`/`dword_BF14EC` 取上下文与开关。

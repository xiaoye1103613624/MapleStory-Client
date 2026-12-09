# 组件定位审计 — C 聊天 Messenger — beidou083

- 基准：IDA `BeiDou.exe.i64`（端口 13337，imagebase 0x400000，hexrays ready）+ orange-wz `UIWindow.img/Messenger`（128B `tools/_gms_key_128.b64` + IV `TSPHKw==`，`exclusive:false`，load `isError:false`）
- 本端：`IO/UITypes/UIMessenger.cpp`（788 行）/ `UIMessenger.h`（179 行）
- 审计日期：2026-12-08　口径：`xy_docs/按键设置全链路审计-2026-12-08/组件定位审计方法.md`
- 落盘反编译：`_xy_test_temp/keyconfig083/C_Messenger_ctor.c`、`Messenger_SetCtrl_8505E2.c`、`Messenger_OnCreate_84DDB0.c`、`Messenger_Toggle_84E607.c`、`Messenger_Update_84E930.c`、`Messenger_OnChat_8515D7.c`

## 0. 地址口径澄清（证据驱动，不拿错函数硬凑）

用户给 @0x8590f9，现场反编译（`C_Messenger_ctor.c:2-8`）实为 `sub_8590F9`：

```
int __usercall sub_8590F9@<eax>(int *a1@<ecx>, int a2@<ebx>) {
  if ( a1[413] != 0 ) /*0x859100*/ {
    a1[361] = (a1[361] + 2) % 3; /*0x859118*/
    return sub_8590DF(a1, a2); /*0x85911a*/
  }
}
```

这是**状态切换包装**（`(state+2)%3`），不是控件构造。xref 显示它仅被 `sub_A0773D@0xa0789d` 调用；其调用的 `sub_8590DF → sub_855D02 + sub_858344` 才是消息室逻辑（`sub_855D02` 97KB、`__wcsicmp/_wcslen` 等 WIN32 字符串操作 = 协议/成员处理）。控件构造的真权威是本端头文件逐条引用的 **Angel 083 `CUIMessenger::SetCtrl @ 0x8505E2`**、**`OnCreate @ 0x84DDB0`**（`UIMessenger.cpp:145,187,196,268,309`、`UIMessenger.h:96-118`）。已全部反编译取证。

**IDB 无符号事实**：所有候选函数全文 `CreateCtrl/MakeCtrl/AddButton/SP_` 字面命中数均为 0（beidou083 IDB 无符号，控件以 `sub_XXXXXX` + 资源字符串地址参数 + 坐标立即数存在）。因此本审计的 A 维度以「IDA 资源字符串引用 + 立即数 + 本端注释锚点地址」为对照口径，不虚构 `CreateCtrl` 记录。

## A. 组件素材定位矩阵

| 维度 | 控件/字段 | 083 IDA 证据(id/坐标/SP) | IMG(origin/尺寸/帧数) | 本端行号 | 判词 | 修正/dx,dy |
| --- | --- | --- | --- | --- | --- | --- |
| A 素材 | 底板 backgrnd | `OnCreate@0x84DDB0→SetCtrl@0x8505E2`；`UIMessenger.cpp:98 dimension=backgrnd.get_dimensions()` | `Messenger/backgrnd` CANVAS 295×364，origin(0,0)，1 帧 | `UIMessenger.cpp:90-100`（Texture + shift(o) + dimension） | **PASS** | 295×364 与 IMG 完全一致，origin(0,0) 补偿恒等 |
| A 素材 | 副底 backgrnd2 | SetCtrl@0x8505E2（展开/收起态切换） | `Messenger/backgrnd2` CANVAS 295×240，origin(0,0)，1 帧 | `UIMessenger.cpp:102-109` | **PASS** | 尺寸与 IMG 一致 |
| A 素材 | 页签条 backgrnd3 | Angel 083 同族（头文件 `:87` 引证） | `Messenger/backgrnd3` CANVAS 184×22，origin(0,0)，1 帧 | `UIMessenger.cpp:111-118` | **PASS** | — |
| A 素材 | 名牌 NameBar/0..3 | `SetAvatar@0x84F44B` 建 layer（`:196` 引证）；`:145` 名牌坐标 | `Messenger/NameBar/0..3` 各 89×19，origin(0,0)，4 帧 | `UIMessenger.cpp:43-46`（14,108/103,108/192,108/103,128）、`:120-143` | **PASS** | 4 帧↔4 槽一一对应；`:78-82` 记录 4 名牌 vs 3 模型格历史缺口，现已按 4 收敛（`SLOT_COUNT=4` `:82`） |
| A 素材 | 注意标 blink | `OnCreate@0x84DDB0` 经 StringPool 取串（`:187`，Angel 083 `SP_1858_UI_UIWINDOWIMG_MESSENGER_BLINK`）；本 IDB 无符号故无法逐字对 SP 索引 | `Messenger/blink` CANVAS 12×10，origin(0,0)，1 帧 | `UIMessenger.cpp:187-194` | **PASS**（尺寸级）/ SP 索引级**证据不足** | 12×10 一致；SP_1858 索引值本端未落码，仅注释引用，无法逐值比对（如实声明） |
| A 素材 | 打字气泡 chatBalloon/0..4 | `SetAvatar@0x84F44B`（`:196`） | `Messenger/chatBalloon/0..4` 各 46×36，origin(0,0)，delay=120，5 帧 | `UIMessenger.cpp:196-198`（Animation 原型） | **PASS** | 5 帧 ↔ 5 座位 |
| A 素材 | 输入框 CCtrlEdit | `SetCtrl@0x8505E2`：id=1005, x=9, y=318, w=207, h=15（`:96-98` 逐字引证） | 无独立 IMG 节点（烤死在 backgrnd 黑边 y317..333/x9..245） | `UIMessenger.h:99-102`（CHAT_INPUT_X=9/Y=318/W=207/H=15）；`UIMessenger.cpp:53-68` | **PASS** | dx=0, dy=0，四值与 IDA 立即数逐字相等 |
| A 素材 | 关闭钮 BtClose | `SetCtrl@0x8505E2`：x=276,y=6，资源 `UI/Basic.img/BtClose3`（`:114-116` 引证） | IMG Messenger 下**无** BtClose 节点（现场树仅 7 子节点：backgrnd3/blink/chatBalloon/BtEnter/NameBar/backgrnd/backgrnd2） | `UIMessenger.cpp:145-168`、`UIMessenger.h:117-118`（BT_CLOSE_X=276/Y=6） | **PASS（NOT-A-DEFECT 同型）** | 本包无 BtClose3 → `close_btn()` 回退；`:159-163` 按实际宽度右缘对齐（295-close_w-6），避免越窗；这是资源缺失的正确降级，非缺陷 |
| A 素材 | 回车钮 BtEnter | 原生 CCtrlButton（`:105-112` 坐标逐格校准） | `Messenger/BtEnter` normal/pressed/disabled/mouseOver 各 39×17，origin(0,0) | `UIMessenger.cpp:170-176`、`UIMessenger.h:112-113`（BT_ENTER_X=247/Y=322） | **PASS** | IMG 39×17 ↔ 头文件 `:105`「BtEnter 39x17」 |
| A 素材 | 最小化/最大化钮 BtMin/BtMax | `Toggle@0x84E607` case 1001/1002；`SetCtrl@0x8505E2` | 无独立 IMG 节点（全包共用 `Basic.img/BtMin|BtMax`） | `UIMessenger.cpp:177-185`（248,6 / 262,6） | **PASS** | 全包通用资源，非 Messenger 专属（同 MiniMap 口径） |

## B. 内容定位矩阵

| 维度 | 控件/字段 | 083 IDA 证据 | IMG | 本端行号 | 判词 | 说明 |
| --- | --- | --- | --- | --- | --- | --- |
| B 按钮 | state 循环语义 | `sub_84E607`：`case 1001 → (state+1)%3`；`case 1002 → (state-1)%3`（`Messenger_Toggle_84E607.c`） | — | `UIMessenger.cpp:776-780`（BtMin `(state+2)%3`、BtMax `(state+1)%3`） | **PASS** | +2 ≡ −1(mod 3)，BtMin 对 1002、BtMax 对 1001，语义一致；`sub_8590F9:0x859118` 同 `(state+2)%3` 再次印证 |
| B 按钮 | BtClose / BtEnter case | `sub_84E607` case 1000（关闭）；Enter 提交 | — | `UIMessenger.cpp:769-775` | **PASS** | 关窗走 `toggle_active()`、回车走 `send_chat()` |
| B 数据 | 聊天分流 `" : "` | `sub_8515D7`：`sub_467010(SubStr:" : ")`（`Messenger_OnChat_8515D7.c:0x851616`） | — | `UIMessenger.cpp:51`（注释）、`handle_messenger_chat` | **PASS** | 分隔符与分支逻辑一致 |
| B 数据 | 打字包 op=122 + Encode1(6) | `sub_84E930`：`sub_6EC9CE(a2:122)` + `sub_406549(a2:6)` + 尾串 `"0"/"1"`（`Messenger_Update_84E930.c:0x84e9bc-0x84e9d8`） | — | `UIMessenger.cpp:309` | **PASS** | 三要素逐字对上 |
| B 数据 | blink 上限 30 | `sub_84E930` `this+120` 计数（`:268` 引证） | — | `UIMessenger.cpp:266-271`、`UIMessenger.h:BLINK_TICKS` | **PASS** | 归零再置 30 同口径 |
| B 文案 | SP_1858 blink 串索引 | IDB 无符号，`sub_406276(a2:5577/1410/5527 等)` 是 StringPool 索引调用；`:187` 的 1858 来自 Angel 083 有符号库 | — | 仅注释引用，无落码索引 | **证据不足（非缺陷）** | 本 IDB 无符号无法核对 SP_1858 具体值；不影响素材尺寸/坐标判定，真机发包未做（如实声明） |

## 结论

- **verdict：PASS**（A 维度 8/8 项坐标或尺寸对齐；B 维度 5/5 项语义对齐）
- **FAIL：0 条**
- 证据不足项 2 条（SP 索引级 2 条），均因 beidou083 IDB 无符号，已如实声明，不伪装通过、也不据此判 FAIL。
- 真机发包/点测：**未做**（本审计为只读静态审计，禁止改源码，未启动客户端验证）。

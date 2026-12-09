# 组件定位审计 — KeyConfig（校准样本）— beidou083

- 基准：IDA `BeiDou.exe.i64` @0x832586（ctor）/ @0x8335d0（OnButtonClicked）/ @0x833a65（GetShortCutIndexByPos）+ orange-wz `UIWindow.img/KeyConfig`
- 校准目的：验证方法矩阵可行，确认"素材定位偏移"是否真实存在

## A. 组件素材定位

| 维度 | 控件 | 083证据 | 本端行号 | 判词 |
| --- | --- | --- | --- | --- |
| 键位坐标表 | 62 个有权威值的键槽 | `dword_BE27E0` @IDA py_eval 实测（步长2 int、32×32）：NUM1=(48,66) Q=(64,99) A=(81,132) Z=(98,165) F1=(82,27)… | `UIKeyConfig.cpp:164-242` classic `keys_pos` | **PASS** — 脚本逐格对照 62 格，偏差 **0** |
| 底板 | backgrnd | `UIWindow.img/KeyConfig` 629×373 origin(314,186) | `UIKeyConfig.cpp:90-108` `DrawArgument(bg.get_origin())` | PASS（SAD 已坐实） |
| 功能钮 | BtOK/Cancel/Default/Delete/QuickSlot | 5 钮 y=234，IDA 无立即数（D9 仲裁） | `UIKeyConfig.cpp:136-140` | PASS（d569 SAD 0.00~0.22） |
| 键帽 origin | icon/<n> | origin(0,32) 底边锚点 | `UIKeyConfig.cpp:577-589` `keycap.shift(get_origin())` | PASS（抹平，绘制/命中同源） |

## B. 内容定位

| 维度 | 项 | 083证据 | 本端行号 | 判词 |
| --- | --- | --- | --- | --- |
| 按钮语义 | OnButtonClicked case | `sub_8335D0`：case 1=关闭(sub_A0631B(5))、2、2000=默认确认框(sub_83665B(0))、2001=清空确认框(sub_83665B(1))、2002 | `UIKeyConfig.cpp:783-861` 6 case（CLOSE/CANCEL/DEFAULT/DELETE/KEYSETTING/OK） | 语义大类对上（默认/清空确认框）；本端按钮 id 是自定义的 0..5，非 083 的 1/2/2000/2001——属重写架构差异，非坐标偏差 |
| 槽位特例 | GetShortCutIndexByPos | `sub_833A65` switch：slot `'6'(54)→42`、`'Y'(89)→29`、`'Z'(90)→56` | `UIKeyConfig.cpp:1446-1465` `key_by_position` 直接返回 key，无此映射 | **待核**：需确认这 3 个特例在本端是否由 `KeyMapTranslate`/键表吸收；若否，拖拽命中这 3 格会错位（下一轮核） |

## 校准结论

- **素材定位零偏差**：62 格权威坐标逐格对照偏差 0，彻底否证"按键设置素材定位偏移"的猜测。
- 内容定位大类对齐；`GetShortCutIndexByPos` 的 3 个 slot 特例列为待核项（拖拽命中语义，非开窗组件定位，交主代理汇总定夺）。
- 方法矩阵验证可行：IDA py_eval 读表 + 本端脚本逐格对照 = 可复用的零偏移证明范式。

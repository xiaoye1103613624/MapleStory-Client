# 083 创角第二页 4 问题修复证据（2026-11-27）

> 证据口径：当前端（xy live，083 skin / classic）真机自截图（进程内 glReadPixels）+ 源码行号。
> 本轮不做键盘注入（UIPI 阻挡），用临时 QA 钩子直接给输入框塞文字 / 进外观页取帧，验证后钩子全部删除。
> commit `2cb4278a`。

## 用户报的 4 个问题与修复（逐条）
| 症状 | 根因（行号） | 修复 |
|---|---|---|
| 名称输入不在输入框 | `UICommonCreation.cpp` `classic_name_shift=(0,15)` 基线过低，文字掉出木槽下缘 | 改 `(0,3)`，真机自截图确认文字落入木槽 |
| 属性框没有属性信息 | `statTb`（65×77）位图只烘焙「力量/敏捷/智力/运气」4 标签，代码从未画数值（`:1229-1230` 只 draw 底图） | 新增 `classic_stat_values[4]` 动态数值：力量12/敏捷5/智力4/运气4（权威 197 `MapleCharacter.java:781-784`），按职业主属性微调 |
| 没有更新按钮 | 原生 `NewChar/BtCheck`（50×24「重复检测」）资产存在但被当假按钮移除 | 重建 `BtCheckDuplicate`，仅外观页激活，点击=重新随机外观 |
| 属性木框偏 | `statTb` 落点 `(225,60)` + `charSet=(323,150)` 均为低置信度推导（缺陷 D05/D06） | `stat_origin` 统一坐标，数值右对齐标签区；真机自截图确认对齐 |

## 真机自截图（当前端，已归档，PNG 被 .gitignore 忽略）
- `01-naming-with-text.png` sha256 `5517fc2342c36e6ac941b164af49d99355a760f6a4518968ebde5e6c55fb80c3`（命名页，测试文字"测试名字"在木槽内）
- `02-step4-stat-and-checkbutton.png` sha256 `5c854e387a6645a4eab579a97047a02c1c528e81f551d0943cc9eaeca9d60fa4`（外观页，属性数值 + 重复检测按钮均在位）

## 现场状态（实时核对）
- live exe SHA `5030acb1e9a54ee1145ae741c605cc1b05c292b64b8908083152d38188b3f029`（干净构建，0 QA token，原子替换部署，settle 后复核 MATCH）。
- 配置 `login_skin: 083` / `create_char: classic` / `auto: false` / `admin`。
- 临时 QA 钩子（DS_QA_CREATE / DS_QA_NAME / DS_QA_LOOK / DS_QA_SHOT）全部删除，源码 grep 零命中。

## 诚实边界
- 真机"输入真实中文 + 点确定发包建角"未做（无法注入键盘）；名称显示用测试字符串自截图验证，字形清晰度受客户端字体影响。
- 属性数值是**展示用初始值**（权威 v83 基础值），不随装备/等级实时变化（创建页本就无装备）。
- 重复检测=重新随机外观（原生语义近似）；原生精确算法因 083 exe 强壳无法 REA。

## 2026-11-28 三职业 step4 原生校准（IMG + 截图）
- 07-look-adventurer-native.png sha256:9b0b525ca629502447395bbb47c7eb963e8ced5679facff51b6695e075695e9c
- 08-look-knight-native.png     sha256:a24c7d03cad31324e6c28278feb6510c567f0965bfa65dcfc6c9595f7e95882b
- 09-look-aran-native.png       sha256:e93a1165da4ac71da38e9a90e13e290aa01d52658dfd9237f1215ec75cbd0e8f
- 量测：三职业外观牌标题带顶部 y=183/180/188，与名称牌参考 y=183/180/188 差 0px。
- IMG：charSet 冒险家225x377/骑士团227x377/战神270x272空白羊皮纸；avatarSel 三职业同 200x17 带烘焙标签。
- REA：无独立骰子属性页；statTb 四维 + dice 随机外观同属 step4（native-evidence.md §3/§5）。

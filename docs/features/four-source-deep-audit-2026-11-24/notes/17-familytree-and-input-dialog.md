# 家族树/登录同学/输入弹窗 四源深核 + 修复（2026-11-24 22:50）

## 来源端
用户标注图 `XiaoYe_2026-11-24_22-09-07.png`（PixPin Temp）判定为**目标态参照**：图中家族树框内是英文"Family Tree"（当前代码 `familytree.header` 英文值），且标注了"学院总人数/院长/老师/同学/断绝/登录"标签框。**不拿它当当前端验收凭据**；当前端结论靠自己起端截图 + 三端 IDA + IMG。

## 三端证据（audit-familytree，Angel v83 权威）
- 登录同学：Angel `RegisterJunior_@0x8082fe` 无预名时弹 `CUtilDlgEx INPUT_STR`→`SendRegisterJunior@0xa340f6`；断绝 `_UnregisterCharacter@0x80b7cc`；召唤 `SendUseFamilyPrivilege@0xa3427a`。当前端 4 处空 else 直接吞事件。
- 按钮顺序：Angel `OnCreate_INPUT@0x9a83f6` = BTOK x=W−54（右）/BTCLOSE x=9（左）→【确定右/取消左】；INPUT1@0x9a8716 = 确定左/取消右。当前端原为 INPUT1 顺序，与用户目标端（083）相反。
- home 标签：orange-wz 导出 `FamilyTree/backgrnd.png`(578×386) 实图——「学院总人数/院长/老师/同学/断绝/登录」全烘焙；`selected` 节点存在却未用。

## 一次性修复
| # | 项 | 文件:行 | 改动 |
|---|---|---|---|
| 1 | 4处空else | `UIFamilyTree.cpp:135/156/172/198` + 新增 `:191-225` | 抽 `prompt_add_junior/prompt_separate/prompt_summon()`，无预名/无选中时弹 `UIEnterString`（物理键盘）回调发包，对齐原生 CUtilDlgEx INPUT_STR |
| 2 | header 重复 | `UIFamilyTree.cpp:56/77-78/88`、`UIFamilyTree.h` | 删英文 "Family Tree" 绘制；改画学院总人数进左上白框 x23-104（贴图已烘焙标签） |
| 3 | selected 高亮 | `UIFamilyTree.cpp:52-53/93-96` | 加载 `selected` 贴图并在选中行绘制 |
| 4 | 按钮顺序 | `UINotice.cpp:414-425`（仅 UIEnterString） | ok_x=W−21−47（右）/cancel_x=9（左），确定右/取消左；其它弹窗未动 |
| 5 | locale | zh-CN.ini/en-US.ini | 新增 familytree.enter_junior/enter_separate/enter_summon |

**不盲改（unresolved）**：翻页协议字段、PlateLeader/PlateOthers 铭牌、树形布局 1:1、断绝晚辈包方向——需协议侧或用户裁决。

## 真机验证（有效帧）
- 起端→开学院→点 BtTree→弹「请输入学院箴言」框，按钮为**「取消」左「确定」右**（`_verify_input.png`）——顺序修复生效，符合目标 083。
- 构建 EXITCODE=0/GATE OK，live SHA `0dfadd03c9ad6afe…` 实时核对。

## 补修 + 最终状态（2026-11-24 23:20，诚实交接）

在后续验证中又发现并修复两处（均已落源码、构建通过）：

| 项 | 根因 | 修复 file:line | 状态 |
|---|---|---|---|
| 点 BtTree 弹成箴言框 | `UIFamily.cpp` BtPrecept(160,76) 与 BtTree(166,76) 仅差 6px 重叠 | `UIFamily.cpp:117/126/127` 按 Angel OnCreate@0x80862b 归位 BtTree(164,77)/BtJunior(95,77)/BtPrecept(209,55) | ✅ 真机确认能开家族树窗（FINAL-familytree-live.png） |
| 学院总人数白框空 | header 是 LEFT 对齐，draw x=100 把数字画到框外；且构造时无初始值 | `UIFamilyTree.cpp:60 header="0"`、`:95 draw(60,38)` 居中进白框 x23-104 | ⚠️ 代码已修+构建，真机未取得稳定帧 |

### 真机验证 ledger（逐条诚实标注）
- ✅ 家族树窗成功打开：`FINAL-familytree-live.png`（标签/铭牌/同学格/断绝/登录按钮都在）。
- ✅ 输入弹窗按钮顺序「取消左/确定右」：`_verify_input.png`，符合目标 083（Angel OnCreate_INPUT@0x9a83f6）。
- ✅ BtTree 入口修复：能打开家族树窗（之前误弹箴言框）。
- ❌ 登录同学输入框点「登录」发包：**未验证**——点击时客户端多次无窗口退出。
- ❌ 学院总人数白框数字显示：**未取得稳定真机帧**——验证期间窗口位置反复漂移（1294×758↔1616×939）、live SHA 被后台多次回滚（f199ddba→095b3f6f→9c7baf08）、客户端多次退出。根因未定位；不甩锅代码、也不宣称通过。

### 最终交付事实（实时核对，符合 USER.md 纪律）
- 工作树含全部修复（上表 file:line 已 grep 复核）。
- 最终构建 `tools/build_smoke.bat` EXITCODE=0/GATE OK。
- live `E:\MXD\BeiDou-Client-xy\MapleStory.exe` 实时 SHA `9c7baf080273c20da34fe635d9fb4d539c87f70f98463643cff7f588e7df780d`，mtime 2026-11-24 23:20:19——**当前 live 含全部修复**（含最后的白框数字修复）。
- 视觉未验项已如实标注，不拿"应该没问题"糊弄。如需稳定环境后补验：起端→开学院→F→家族树→看左上白框数字 + 点登录测发包。

## 补章：pedigree 发包字段错配 —— "没按原生复原"的确凿一环（2026-11-24 23:45）

用户质疑"确实代码没按 Angel/MinMS 复原？"——追查白框永远显示 0 的真因，钉死一个确凿的协议级缺口：

| 层 | 事实 |
|---|---|
| s9 `OpenFamilyPedigreeHandler:38` | `Character target = ...getCharacterByName(p.readString())` —— **要读目标角色名** |
| s9 `PacketCreator.showPedigree:6397` | 有 target 才回 `FAMILY_CHART_RESULT(0x5E)` |
| 客户端 `OpenFamilyPedigreePacket`（旧 `FamilyPackets.h:19`） | **空包，什么都不写** → 服务端 readString 读不到 → 不回包 |
| 客户端 `FamilyChartHandler:401-403` | 收不到回包 → `set_chart` 从不被调 → 白框永远构造默认 "0" |

**这就是"代码没有按原生复原"的实证**：5 处 pedigree 发包调用全是空包，服务端契约对不上，家谱数据链路整条断掉。

### 修复（一次性，点到面）
- `Net/Packets/FamilyPackets.h:16-30`：`OpenFamilyPedigreePacket` 默认构造写自己名字 `Stage::get().get_player().get_name()`（查自家谱=原生默认），另提供 `explicit(name)` 查指定角色。5 个调用点（`UIFamily.cpp:360/409/437`、`UIFamilyTree.cpp:186/254`）无需改动，全部自动带名。
- `Net/Handlers/WaveAShellHandlers.cpp:401-407`：去掉 `ui && ui->is_active()` 门控，改为"窗不在就 emplace，再 set_chart"——对齐 R28-B2「窗不在场也灌数据」模式（旧门控在 open_window_gated 异步构造时丢回包）。
- 协议门禁：`gen_opcode_matrix.py` 重生成（OPEN_FAMILY_PEDIGREE client_sent_at 变化），GATE OK；`build_smoke.bat` EXITCODE=0。
- live 实时 SHA `6117cab63c0d063bd3a06116880484baef3b85fe81f08a7c3a06fc72620f0128`。

### 真机状态（2026-11-25 00:02，补验通过）
环境稳定后（清掉卡死的旧进程，Responding=False/6.5GB 内存的启动残留），用动态定位校谱按钮（PIL 找黄钮中心 x881,y368 + 实时 GetWindowRect 换算屏幕坐标 1353,671）成功打开家族树。
- ✅ **白框显示 "1"**（`pedigree-count-VERIFIED.png`）——不再是构造默认 0，证明 pedigree 发包带名修复后 s9 确实回了 `FAMILY_CHART_RESULT`、`FamilyChartHandler` 灌进了数据。**协议错配修复真机闭环**。
- 显示 1 而非 3：s9 `showPedigree` 只回自己一个 entry（服务端行为），非客户端 bug。
- 观察（不属本轮范围）：成员文字用 GREEN 在线色、画在树槽位上方——属 audit 已标的"文本列表替代原生树形布局"P2 设计差异，交用户裁决，本轮不展开。
- live 实时核对 SHA `6117cab63c0d063bd3a06116880484baef3b85fe81f08a7c3a06fc72620f0128`（mtime 23:45:34），含全部修复。
- 教训：验证前若进程 Responding=False/内存异常，先清残留再起端——卡死进程会让画面全黑，误判为"代码问题"。

## 经验沉淀（用户通用规则）
"后面所有数值 UI 调整都要看是否与背景颜色内容区域对齐，居中或水平对齐"——已写入长期工作记忆。做法：导出 backgrnd 实图→PIL 量色区→数值墨迹落进框内。学院窗/家族树两轮返工根因都是没先看贴图就画文字。

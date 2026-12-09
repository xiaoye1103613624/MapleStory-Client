# 宠物系统回归 083 原生 + 服务端防作弊（2026-12-09）

## 用户决策
1A 拾取回归原生 + 决策2全修 + 3A保持原生亲密 + #5 OWNER_SPEED 改回 + #7 服务端安全项做。

## 七问
1. 是不是问题：是——宠物整套 loot_target/走过去拾取偏离 083 原生，flip 语义冲突，无寻路，服务端 MOVE_PET 无校验可被利用隔空吸物。
2. 类型：逻辑（移动/拾取）+ 交互（朝向）+ 安全（服务端校验）。
3. 处理：回归原生纯跟随+半径内发包；修 flip/LEASH/cap/OWNER_SPEED；服务端 MOVE_PET 位移校验。
4. 关联：PetLook/Stage/MapDrops/Pet.h/Char.cpp/ItemParser + 服务端 MovePetHandler。
5. 边界：不改服务端 PetLootHandler 距离阈值/(0,0)放行（会误伤原生场景）；不改亲密度（原生已完整）；SoftKey #6 拆分另议。
6. 闭环：#1-#5+#7-A 闭环；#6 阻塞待用户定义物理按键数据契约；真机未点测。
7. 历史：见审计报告 `xy_docs/pet-system-full-audit-2026-12-09/审计报告.md`。

## 修改点（逐行号）
| # | 文件 | 改法 |
| --- | --- | --- |
| 1 | PetLook.cpp/h | 删 loot_target 全链路（set/clear/has/reached + 字段 + 引导分支）；update STAND/MOVE 回归 MinMS:378-431 纯跟随 |
| 2 | PetLook.cpp:156+249 | 双重 move_object 随 loot 分支删除自动消除（回单次 :249） |
| 3 | PetLook.cpp:145/152/180/185 | flip 统一 flip=true=朝左：向右跑(hspeed>0/dx>0)设 false，向左设 true；FLY 分支同改 |
| 4 | PetLook.cpp LEASH | outside_leash 改为 `abs(dx)>80 || abs(dy)>80`（修旧只看 X 轴） |
| 5 | PetLook.cpp cap/OWNER_SPEED | follows_owner_speed()&&char_hspeed!=0 → 1:1 跟速；否则 cap=owner*0.45 限速；attribute 数据链本已通(Char.cpp:534→PetLook:35) |
| 7A | 服务端 MovePetHandler.java | 加 MAX_PET_STEP=600 位移校验：末个绝对坐标与服务端旧位差>600 则丢包+enableActions，挡 MOVE_PET 瞬移→隔空吸物作弊链 |

## 未做（如实）
- **#7-B lastTryPickUp 3s 去重**：审计列为缺口，但它是 per-pet 字段，接线会导致同一宠物 3s 只捡一件（正是前几天"捡一两个就卡"病根）。原生 s9 不用它。判定为「不该存在的死代码」，保持不接线。
- **#7-C (0,0)放行/距离阈值**：(0,0) 是刚召唤合法窗口；800x600 阈值是传送门兼容设计。堵掉会误伤，保持原生。
- **#6 SoftKey R/N/C/E/P**：用户要求"全物理按键、无软键盘 UI"，但 R改名/E排除/P补血/C命令(0-9) 都需要数据输入源，物理键本身无法提供 → 阻塞待用户定义契约。T(聊天)已接线、M已接线。

## 验证
- 客户端构建 build-pet-native-20261209 → EXITCODE=0，零编译错误。
- 服务端 mvn -pl gms-server -am package -DskipTests → PKG_EXIT=0，jar SHA 9821a4cd…（09:58）。
- 说明：openidea MCP 当时打开的是 maplegd 项目、BeiDou 未在其 IDE 中，故用命令行 mvn+java 编译启动（非 MCP），如实声明。
- 服务端启动 8484 PID 41816，日志无异常。
- 客户端部署 live SHA `341a9049358d518fbaf353e6c62c9559fe65eb6a4f94bf02c5184bfa72b4912b` 逐字一致；备份 `.bak-pet-native-20261209`（部署前 `392e84da…`）。

## 待用户真机
1. 宠物纯跟随主人、超距(>280)才瞬移、不再主动走向掉落物。
2. 朝向正确（向右跑朝右、向左跑朝左）、不再倒着走。
3. 半径内(30/100/200)自动拾取，动画飞向人物（原生）。
4. 有 OWNER_SPEED 的宠物跟主人速度。

## 声明
全部源码静态 + 构建/部署证据，未真机发包验收。live exe 曾被其他流程覆盖（部署前 SHA `392e84da…` 非我方），本轮已重新部署并核对。

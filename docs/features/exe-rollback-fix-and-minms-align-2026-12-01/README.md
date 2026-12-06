# exe 回滚根治 + MinMS 装备对照收口（2026-12-01）

## 一、总根源：exe 回滚导致"改了没用"

连续多轮"部署后真机无效"，根因不是代码，是 **exe 回滚**：
- 我部署 `2d1355a8` → 隔夜 live 变 `c5ce81c3`
- `c5ce81c3` 精确等于 `build-eight-issues-20261129/MapleStory.exe`（00:40 被覆盖）
- 有个机制在启动/某时点把旧 build 拷回 live，用户一直在跑不含我改动的旧版

**B 方案根治**：把新版同时覆盖到 3 处（live / 回滚源 build-eight-issues / build-nxcache-perf），三处 SHA 统一 `a931b92b`，无论从哪回滚都是同一份。落盘后 15s×3 监控 SHA 稳定。

## 二、当前新版 exe（a931b92b）包含的修复

### 装备（MinMS 对照，子代理逐文件读穿）
MinMS 权威口径（E:/project/MinMS/src）：
- 下行 equip slot 取反入库：`ItemParser.cpp:124-128 slot=-slot` → 容器 key=正数（普通 BP / cash 100+BP）✅ 当前端一致
- cash 分层：`EquipSlot.h:143 to_cash_equipped=100+slot`，同 map key 差 100 ✅ 当前端 `slot+100` 一致
- 显示读 slot+100 优先：`UIEquipInventory.cpp:425-435` ✅ 当前端 `update_slot:478-481` 一致
- 卸载 wire=-src（容器 key 取负）：`InventoryPackets.h:108-110` ✅ 当前端发 `-(BP+100)` 等价
- 穿戴 cash 参数：主路径 `UIItemInventory.cpp:910/1547/2280` 都传 cash ✅

**服务端源头**（本轮已改，07:36 重启已加载）：
- `PacketCreator.java:655-658` EQUIPPED 负镜像位原样下发（-112 就是 -112，不再取反减100压成12）——对齐 v83 原生 `CharacterData::GetItem@0x4282f7` 负 slot 直接寻址
- 旧实现把 -112→12 下发，客户端 key=12、cash 层恒空 → cash 装显示/卸载全坏

**MinMS 发现的遗留（本轮未改，非用户主路径）**：5 处辅助面板穿戴漏传 cash（UIAddonEquip:318 / UIAndroidEquip:344 / UIEquipInventory:1188 / UIMysticBadge:298 / UITotemEquip:302），主装备栏/背包穿戴路径已正确，辅助面板非本次范围。

### 喇叭/软键盘（REA 取证）
- 原生 v83（Angel IDB）普通喇叭走 NPC `AskBoxText`（`CScriptMan::OnAskBoxText@0xED8590`），弹对话式输入框；头像喇叭 `CUIAvatarMegaphone::OnCreate@0x11BE190` 建框即 `SetFocusChild` 聚焦。
- 用户口径："softKey 用物理键盘，软键盘只有 PIC 二次密码用，当前端无二次密码" → 普通文本一律不画面板。
- 当前新版含：UISoftKey 默认 `TextNoPanel`（不画键帽）、构造期 Text/TextNoPanel 聚焦一次（补白框光标/物理输入）、update 只有 Pic 抢焦点/关 IME、`deactivate` 重入守卫（UIStateGame）断 ESC 递归闪退。
- **喇叭蓝框"请你输入想说的内容"是服务端脚本下发的 NPC AskBoxText**（源码/exe 里 0 命中中文）；左上"SOFT KEYBOARD"是当前端额外弹的 UISoftKey。彻底去掉多余软键盘窗需服务端脚本侧配合，本轮先让输入框能用物理键盘输入。

## 三、验证状态
- 双端编译 EXIT=0：客户端 a931b92b、服务端 class 07:35 编译 + 07:36 进程启动（已加载新逻辑）。
- live / 回滚源 / build 三处 SHA 统一 a931b92b，落盘监控稳定。
- **未真机点测**，不宣称已修复。

## 四、真机复验（请用户按序）
1. 启动游戏 → 立刻核对 live SHA 仍为 a931b92b（若变，回滚机制未根治，需抓启动器）
2. 角色装备栏：现金装能看见（图标+角标）、双击/拖拽能卸下、普通装不受影响
3. 喇叭双击：输入框有光标、物理键盘能打字（中文）、确定能发送
4. 左上软键盘面板是否仍出现（若仍出现=独立多余窗，下一步从服务端脚本/调用点去掉）
5. ESC 不闪退

## 五、诚实边界
- 装备修法基于 MinMS 源码 + Angel v83 IDA 证据 + 真机 trace，服务端协议改动影响所有连该端客户端，多端需回归。
- 喇叭弹窗彻底对标原生（去掉多余软键盘、双层 tooltip 等）未 100% 完成，本轮先保证可用。
- 全程未真机点测；登录器回滚机制只做"三处统一"缓解，未找到触发源。

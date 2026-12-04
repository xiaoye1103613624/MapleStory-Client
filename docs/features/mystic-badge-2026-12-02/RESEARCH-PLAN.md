# 神秘徽章宝珠装备栏 · 取证与开发文档（2026-12-02）

> 用户截图（当前端）：神秘徽章装备栏 2×3=6格，问前置/等级逻辑是否闭环。取证结论：用户判断成立——半空壳。真机未验。

## 一、证据（三路交叉，非想象）
### 当前实现（file:line）
- UIMysticBadge.h:13-14 明示"无官方解锁协议证据前不画锁、不弹限制提示"；:53-70 六槽MYSTIC1..6无锁/等级字段。
- UIMysticBadge.cpp:22-52 构造无等级门；:77-103 update_slot只判空无等级/前置检查；:290-306/:191-236 走通用EquipItemPacket/UnequipItemPacket无专属协议校验。
- UIEquipInventory.cpp:292-293/458-461 BT_MYSTIC_SHOW toggle无等级判定。
- EquipSlot.cpp:215 仅Mb→MYSTIC1，MYSTIC2-6无islot绑定（靠号段兜底）。
- Net/ grep 13处全是ForcePackets，无神秘徽章专属协议。

### 文档证据（历史"窗体先闭环"决定）
- docs/features/mystic_badge/README.md:9,21,37-39 明确"无200级解锁、6槽默认空、不绘锁、已去除文字"。
- docs/features/equip-bottom-tabs-2026-11-26/README.md:56 沿用不画锁。
- docs/features/native-engine-full-parity-2026-11/README.md:41-42 s9 EquipSlot.java加MYSTIC Mb -70..-75，未做DDL。
- **docs/features/setindent-compare-mystic-2026-11-25/README.md:33-36 未闭环定性**：缺box/disablebox/base/base2/guage/addLine/升级按钮四态+ani；ArcaneForceService.java:20-25 DB load/save TODO、地图门槛未接、真机未做。
- gap-matrix.md:21 "窗体先闭环，实际赋能在有道具时再绑"。

### 高版本权威（orange-wz + IDA）
- 192全UI分片search MysticBadge=0；String搜Mystic/Badge/Soul Orb全0；IDA 13339符号串0命中→**官方无"神秘徽章宝珠"系统**。
- 官方对应=UIArcaneForce.img/ArcEquip(奥术之力)+UIAuthenticForce.img/AutEquip(神秘之力)：含box(48×84)/disablebox(锁槽)/guage(解锁进度)/button:enchant(升级)/ani/addLine/slotPos/effect。
- 参考图 `E:\MXD\扩展改动\扩展装备栏\神秘徽章装备栏.png`(187×340)：标题+深蓝区"200级可解锁"+6格每格灰锁——**本端明确去掉了锁与文案**。

## 二、完整功能应有逻辑（对照官方ArcEquip+参考图）
1. 200级门槛；2. 槽位锁定/解锁(disablebox)；3. 解锁进度(guage/addLine)；4. 升级/解锁发包(button:enchant+专属协议，当前复用通用包);5. 服务端持久化(ArcaneForceService DB load/save TODO+地图门槛+DDL);6. islot全覆盖(MYSTIC2-6)。

## 三、修复方向（待用户拍板）
- 方向A（按参考图）：本端补锁+200级文案+锁定槽渲染+等级门槛（客户端层，服务端持久化另案）。
- 方向B（对照官方ArcEquip）：移植官方奥术/神秘之力装备栏全套（box/disablebox/guage/enchant+协议），工作量大且需服务端DDL/DB写授权。
- 方向C（现状冻结）：维持"窗体先闭环"，只补islot绑定+文档标注限制，不做门槛。

## 四、任务分解（确认方向后执行）
1. 资源：从官方ArcEquip/AutEquip或参考图取box/disablebox/guage/lock素材，orange-wz跨key导入。
2. 代码：UIMysticBadge等级门+锁槽渲染+拦截+islot补全；服务端持久化需DDL授权。
3. 编译+真机截图验收。

## 五、诚实边界
- 官方192/TMS无神秘徽章系统，只有奥术/神秘之力——本功能是本端扩展，无高版本原生逻辑可照搬，门槛规则只能按参考图(200级)+官方ArcEquip机制设计。
- 服务端实际运行仓库未确认(E:\MXD\BeiDou-Client_S9是Data包非源码)，落地前须定位真实服务端。

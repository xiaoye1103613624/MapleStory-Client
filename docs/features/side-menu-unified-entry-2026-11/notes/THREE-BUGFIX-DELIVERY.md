# 三 bug 修复交付（2026-11-30 23:45）

> 用户三张当前端截图证实三个 bug，全部行号级定位并修复。源码+编译证据，未真机点测。

## 已部署
- 客户端：统一 Rebuild EXITCODE=0，产物 `7a7f3d467ec9c619c4e07b13242c78c6faebc8e208464a68160d30241e6de0d8`，live SHA T+8s 一致，备份 `_backup_3bugfix_20261130_234549\`。
- 服务端：mvn compile + package EXITCODE=0，jar `gms-server/target/BeiDou.jar` SHA `7e5c104b…`（23:36）——**需用户重启服务才生效**。

## 三 bug
### 1. 扩展背包 BOLSA 按钮不显示
- 根因：`IO/UITypes/UIItemInventory.cpp:333/345` 路径 `nl::nx::UI["Bag.img"]["BtOreBag"]` 少一层 `Bag`；probe 实证 `Bag/BtOreBag/normal/0`=PNG、`BtOreBag/normal/0`=MISS。
- 修复：两处改 `["Bag.img"]["Bag"]["BtOreBag"]`。字节安全（CRLF 2315 不变、size +14）。

### 2. 美容院点脸型 tab 闪退
- 根因：`UIBeautySalon.cpp:206 set_face(s.id)` 在 try 外；s.id>0 但 Face.img 无该节点 → `Face.cpp:71-72` 空 node → `:93 .get_string()` 空解引用 → 0xc0000005。
- 修复：set_face 前用 `nl::nx::Character["Face"]["000"+id+".img"]` 判空（与 Face.cpp:71 逐字对齐），无效 LOG_WARN + continue 跳过该槽。现落点 :204-233。

### 3. 五转"该职业的V技能数据暂未配置"
- 根因：`BeiDou-Server_s9/.../SkillFactory.java:96` `if (topDir.getName().length() <= 8)` 过滤——5转技能 img 名 `40000.img`~`40005.img` 是 9 字符被跳过 → skills map 无 400011004 → getSkill 返回 null → granted=0。
- 修复：过滤放宽到 `<= 9`（只多加载6个V技能分卷；长度>9 的 MobSkill/ItemSkill/MCSkill/BFSkill/MCGuardian 仍排除）。服务端 WZ `Skill.wz/40001.img.xml` 实测含 400011004。

## 诚实边界
- 未真机点测：BOLSA 按钮显示/脸型tab不闪退/五转技能赋予需用户当前端验收。
- 服务端 jar 已打包但**运行中服务未重启**——五转修复必须重启后生效。
- 真机验收时实时核 live SHA（并发会话可能覆盖）。

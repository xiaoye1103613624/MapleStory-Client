# 机器人官方形态 + 神秘徽章ArcEquip 交付（2026-12-02 01:06）

> 用户新准则（IDA/资料证据→详细文档→实现）全程遵守。两个功能均有取证文档+详细开发文档+实现+验证。真机未验。

## 已部署
- 客户端：SHA `ea929f54660d2bb35ff3658d8175b396c2c6274d6770abfdd527feb1b976fd39`，live T+8s一致，备份 `_backup_android_mystic_20261202_010527`。
- 服务端：重启完成（端口8484 OPEN），Flyway V1.11.41 arcane force level success=1，character_force新增5字段(arcaneLevel/authenticLevel/mysticUnlockMask/mysticProgress/mysticLevelGate=200)。

## 一、机器人官方形态（用户拍板，否决私服F8）
取证：IDA 192 `CAndroidTab::InitEquipItem@0x1202cb9` 遍历bodypart1200..1206从玩家角色数据取值=装备栏tab；TMS282每角色单例Android extends Life；官方无独立多开机器人。→ 不做BotManager。
- 根因：UIAndroidEquip.cpp:96-97 `if(dim<=1) continue` 跳过6个1×1 inlink锚点槽，只有1206真画布被画→6槽无底框。
- 修复：cpp:63-135构造期读_inlink resolve到真40×39画布(Slots/1,9,2,5,6,7)，:146-196 draw按锚点origin定位+1201的41px补偿+缺失灰框兜底；h:93-101加anchor_origin/resolved_frame。orange-wz probe 6条inlink真值+Slots/1..12真画布齐全(资源无需导入)。编译过。

## 二、神秘徽章ArcEquip全套
取证：官方192无神秘徽章系统(自定义扩展)，权威对应ArcEquip(box/disablebox/guage/enchant四态真像素)，资源UIArcaneForce.img已在本端live、协议0x3780/0x3781两端已实现缺DB。
- 客户端：UIMysticBadge增载ArcEquip节点、draw锁槽disablebox/解锁box/200级文案/guage/四态enchant按钮、send_icon锁槽拒穿、BtEnchant解锁发包；EquipSlot.cpp:215补Mb2..6；UIEquipInventory.cpp:458加200级门；ForcePackets/UIForceState/ForceHandlers协议扩6int兼容旧4int。
- 服务端：新ArcaneForceDAO、ArcaneForceService接load/save+200级门+6槽解锁(二次校验)、ForceHandler扩mode3查询/4..9解锁、ArcaneForceProvider地图门槛、PlayerLoggedinHandler登录load。
- DDL：V1.11.41__arcane_force_level.sql(原1.11.40与guildskills冲突已改)，Flyway成功应用。

## 诚实边界
- 真机未验：机器人7槽底框/41px补偿、神秘徽章200级门/锁槽/解锁/DB持久化均需当前端截图验收。
- 机器人只做7+心脏(192口径)，未做14槽越界扩展；私服F8窗/BotManager作废。
- 神秘徽章无高版本原生，门槛按参考图200级+官方ArcEquip机制设计。
- 并发会话覆盖live exe，验收实时核SHA(本次ea929f54)。未git commit。

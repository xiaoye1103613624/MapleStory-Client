-- ============================================================
-- 角色1 强化测试数据的“模拟强化成功”脚本（197 option id 语义）
-- 用法：在 DBX / MySQL 客户端对本库（beidou）执行本文件。
-- 关键：按 itemid + 角色id 动态匹配 inventoryitemid，不写死实例号
--       —— 因为 s9 保存装备时是 DELETE+INSERT 重建实例，号会一直变。
-- 运行时机：客户端离线、且“登录时自动重建装备”的动作不会发生之后再执行；
--           执行后第一次登录，服务端会把这些值读进内存。
-- 注意：如果登录后仍有“一键装备/自动发装”逻辑重建这批装备，数据会被冲掉——
--       那种情况需先定位重建源，脚本本身无能为力。
-- 文案：所有 option id 在 live locale/zh-CN.ini 有 equip.potline.<id> 条目。
-- ============================================================

-- 1) 武器 1432095：潜能 攻击力+6(11)/攻击力+3%(306)/BOSS伤害+3%(601)
--    附加(B) 爆击率+5%(301)/无视防御+3%(401)/所有属性+3%(13)
--    品级 SS(4)/附加 B(17)；火花14(BOSS伤害+30%)；宝珠2(灵魂爆发)；星之力12；19维火花属性
UPDATE inventoryequipment e
JOIN inventoryitems i ON e.inventoryitemid = i.inventoryitemid
SET e.potential1=11, e.potential2=306, e.potential3=601,
    e.bonusPotential1=301, e.bonusPotential2=401, e.bonusPotential3=13,
    e.potState=4, e.addState=17,
    e.spark=14, e.soul=2, e.starForce=12,
    e.nstr=8, e.nhp=100, e.nwatk=6, e.nbossDamage=3, e.nignorePDR=3, e.nallStat=2
WHERE i.characterid=1 AND i.inventorytype=-1 AND i.itemid=1432095;

-- 2) 戒指 1113339：攻击力+3%/无视防御/爆击率 + 附加(B) + 火花17 + 宝珠5 + 星15
UPDATE inventoryequipment e
JOIN inventoryitems i ON e.inventoryitemid = i.inventoryitemid
SET e.potential1=306, e.potential2=401, e.potential3=301,
    e.bonusPotential1=24, e.bonusPotential2=12, e.bonusPotential3=0,
    e.potState=4, e.addState=20,
    e.spark=17, e.soul=5, e.starForce=15,
    e.nstr=6, e.nwatk=6, e.nignorePDR=5, e.ntotalDamage=5, e.nallStat=3
WHERE i.characterid=1 AND i.inventorytype=-1 AND i.itemid=1113339;

-- 3) 戒指 1113341：BOSS伤害/攻击力+3%/攻击力+6 + 附加(B) + 火花12 + 宝珠5 + 星15
UPDATE inventoryequipment e
JOIN inventoryitems i ON e.inventoryitemid = i.inventoryitemid
SET e.potential1=601, e.potential2=306, e.potential3=11,
    e.bonusPotential1=301, e.bonusPotential2=0, e.bonusPotential3=0,
    e.potState=4, e.addState=17,
    e.spark=12, e.soul=5, e.starForce=15,
    e.nstr=8, e.nwatk=5, e.nbossDamage=3
WHERE i.characterid=1 AND i.inventorytype=-1 AND i.itemid=1113341;

-- 4) 帽子 1102294：力量+6/敏捷+3/攻击力+6 + 火花9 + 星10
UPDATE inventoryequipment e
JOIN inventoryitems i ON e.inventoryitemid = i.inventoryitemid
SET e.potential1=1, e.potential2=2, e.potential3=11,
    e.bonusPotential1=301, e.bonusPotential2=0, e.bonusPotential3=0,
    e.potState=3, e.addState=0,
    e.spark=9, e.soul=0, e.starForce=10,
    e.nstr=4, e.nhp=50, e.nwatk=3
WHERE i.characterid=1 AND i.inventorytype=-1 AND i.itemid=1102294;

-- 5) 上衣 1082314：攻击力+3%×2 + 附加(B)爆击率 + 火花12 + 星8
UPDATE inventoryequipment e
JOIN inventoryitems i ON e.inventoryitemid = i.inventoryitemid
SET e.potential1=306, e.potential2=306, e.potential3=0,
    e.bonusPotential1=301, e.bonusPotential2=0, e.bonusPotential3=0,
    e.potState=2, e.addState=0,
    e.spark=12, e.soul=0, e.starForce=8,
    e.nwatk=4, e.nbossDamage=3
WHERE i.characterid=1 AND i.inventorytype=-1 AND i.itemid=1082314;

-- 核对：执行后应看到 5 行，强化字段非 0
SELECT i.itemid, i.position, e.potential1, e.potential2, e.potential3,
       e.bonusPotential1, e.potState, e.addState, e.spark, e.soul, e.starForce
FROM inventoryequipment e
JOIN inventoryitems i ON e.inventoryitemid = i.inventoryitemid
WHERE i.characterid=1 AND i.inventorytype=-1
  AND i.itemid IN (1432095,1113339,1113341,1102294,1082314)
ORDER BY i.position;

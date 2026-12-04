# 大地图怪物爆物列表取证（2026-12-02）

> 用户问：选大地图点位后部分怪物"没有爆物列表"，是不是都走服务端？服务端没配能否用客户端掉落表兜底？三路READ-ONLY审计，真机未验。

## 一、来源链路：纯服务端下发，客户端零本地表
- C2S `WORLD_MAP_DROP_REQUEST(0x116)`：客户端 UIMapInfoPanel.cpp:279 set_mob发{mobid,mapid,includeGlobal}(MiscOutPackets.h:58-68)。
- 服务端 handler：RecvOpcode.java:212 / PacketProcessor.java:360 / WorldMapDropRequestHandler.java:31，读请求:39-41。
- 数据源：DB表 `drop_data`(DropDataDO.java:24,23404行/1035怪) + `drop_data_global`(6行)，内存缓存 MonsterInformationProvider.java:65,174-195(SELECT drop_data WHERE dropperid=?)。非WZ。
- S2C `WORLD_MAP_DROP_RESULT(0x179)`：SendOpcode.java:382，回包{int version,mobId,count}+count×{int itemId,byte isGlobal,int weight,int min,int max,int questid}(handler:58-63,85-92)，chanceWeight=rawChance×掉率上限999999(handler:77-83)。
- 客户端回包：Net/PacketSwitch.cpp:432-433/926-927 → WorldMapHandlers.h:14-43 MobDropData::load(:42)。

## 二、为什么部分怪没有爆物列表
- 客户端空态：`Data/MobDropData.cpp:12-17` 构造即 valid=false/entries空，注释"This build ships with no drop tables"；唯一填充=服务端0x179(WorldMapHandlers.h:42)。
- 空态触发：UIMapInfoPanel.cpp:413-420 drop_cells.size()==0 画 `mappanel.no_drop_data`(locale zh-CN.ini:265="没有掉落数据")。
- **根因**：服务端 drop_data 覆盖1035/11070怪（约9%），未配置怪 retrieveDrop():177-194 返回空list → count=0 → 正常发包但空 → 客户端如实显示空。**不是bug，是这些怪没配掉落表**。
- 未配置怪 vs 未回包：两者客户端表现都是空，客户端源码层无法区分，需抓包0x179确认count值（真机未验）。

## 三、客户端掉落表兜底：不可行，且无高版本先例
- 本端：Data/22文件无drop资源(img/wz/json)，MonsterBook.h:25-38无drop字段，MobDropData.cpp:14注释"no drop table source in this client build"——**无现成数据**。
- 高版本：197 MapleMonsterInformationProvider.java:24-27 drops在服务端DB；282 DropData.java从mob_drops.json读(服务端)；IDA 192/282客户端搜不到DropInfo/DropTable符号。
- **关键澄清**：TMS280 `ms/data/MobReward/*.json`(1699个)看似客户端资源，实为**服务端数据**——与WSL ELF服务端(ms/bin/game)同目录，客户端MapleStoryT.exe IDA无MobReward字符串。
- 服务端协议无"本地WZ回退许可"字段;客户端若自兜底,展示chance/角色掉率与服务端权威不一致。
- 结论：兜底路线**偏离高版本原生做法，属自创，需产品确认**;若要做,数据来源应是服务端侧现成的192 MobReward json(1699个,chance/1e6与本端口径一致)或282 mob_drops.json(3MB,字段mobId/itemId/chance/min/max),不是客户端img。

## 四、四问直接答案
1.都走服务端? **是**,信息栏列表完全由服务端drop_data生成,与真实掉落同源。
2.服务端没配? **是**,未配置怪count=0,空列表正常。
3.客户端兜底? **不可行**(无数据+偏离原生+概率不一致);现成数据在服务端侧。
4.能治本? **补服务端drop_data**(给这些怪配掉落),或做服务端数据→客户端JSON兜底(自创需确认)。

## 真机未验
全部源码/DB/IDA静态证据,未抓0x179包、未真机点测count=0渲染。DB行数为查询时刻快照。

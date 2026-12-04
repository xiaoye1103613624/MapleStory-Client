# 怪物掉落补充（2026-12-02 21:06）

> 用户："补充怪物掉落，083少，高版本获取更少"。按新准则查全数据源+跨版本映射过滤+生成migration。真机未验。

## 数据源（三路查全）
- 192 TMS280：`E:\download\冒险岛TMS280\TMS280\ms\data\MobReward\*.json` 1699文件/32907行，chance分母1e6原样。
- 282 TMS282.5：`TMS282.5_Server.rar` 内 `main\mob_drops.json`(13974行)+`tms282\mob_drops.json`(4434行,tms282层按mobId覆盖main层376个)。**chance分母翻案=10000**(DropInfo.willDrop→Util.succeedProp(chance,MAX_DROP_CHANCE=10000)),转换chance_083=chance_282×100。merge后16551行。
- 083本端基线：drop_data 23404行/1035怪/787金币行；live Data/Mob + 服务端wz/Mob.wz 并集11067怪；Item.wz精确11946个itemId+201前缀段。

## 映射过滤（一次性成型）
- 保留条件三者全过：mobId在083存在 + itemId在083存在 + 源内同键去重取chance最大。
- 过滤：mobId不存在1108行、itemId不存在27689行(56%,高版本新道具1712xxx符文全部滤除)、源内重复4167行。
- **保留16493行**(192=6017 / 282=10477)，候选怪3440，覆盖率1035→至少4132(+至少3097，保守下界)。
- questid=0;chance全在1e6口径内(独立校验:最大1000000/0非法/0 min>max/0符文误入)。

## 交付物
- `gms-server/src/main/resources/db/migration/V1.11.43__drop_data_highver_supplement.sql`(673325B,16532行,INSERT IGNORE幂等)。
- 分析脚本 `tools/analyze_highver_drop_supplement.py`(可复跑)、`tools/drop_supplement_stats.json`、`tools/drop_supplement_candidate_mobs.txt`。

## 执行方式(用户拍板)
- 用户选"交给Flyway随服务端启动执行",agent不碰DB。
- **已打包** `gms-server/target/BeiDou.jar` SHA `28a1917c7d603041`(21:06);**验证jar内含** `BOOT-INF/classes/db/migration/V1.11.43__drop_data_highver_supplement.sql`(673325B)——Flyway从jar classpath读,启动时会扫到。
- 服务端启动/重启由用户执行(agent只编译打包的授权边界)。

## 真机未验/边界
- SQL未在真机执行,未点测大地图掉落图标非空。用户启动服务端后Flyway自动执行V1.11.43。
- 覆盖率提升是保守下界(2640候选怪未逐批反查,INSERT IGNORE幂等保证正确性)。
- 282 tms282层全是282新怪,被mobId过滤是正确行为。
- 执行后验证：dbx查SELECT COUNT(*) FROM drop_data(应从23404增)、flyway_schema_history V1.11.43 success=1、真机大地图掉落非空。

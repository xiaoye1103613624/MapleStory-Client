# 天气调优配置已落库（2026-12-07 11:50）

> 用户拍板：方式A(DB)+roll30+强度1。两路审计+设计方案见 TUNING-DESIGN-20261207.md。真机未验。

## 已落库的三项DB变更（dbx执行,逐条验证）
### 1 weather_timing_config (id=1)
- roll_interval_minutes: 15 → **30**（好天气/坏天气维持都更久）
- day_length_minutes: 240 不变
- remark: '天气调优2026-12-07: roll 15->30好天气更久'

### 2 weather_intensity_config (id=1)
- storm_intensity: 2 → **1**（大雨视觉减弱）
- blizzard_intensity: 2 → **1**（大雪视觉减弱）
- rain/snow/overcast 保持0（轻）, sandstorm保持2

### 3 weather_season_weight（原0行→插入36行=4季×9profile，整行插齐避开"整行替换陷阱"）
| 季 | clear | rain | snow | overcast | storm | blizzard | leaves | blossom | sandstorm |
|---|---|---|---|---|---|---|---|---|---|
| SPRING | 55 | 16 | 0 | 12 | 4 | 0 | 0 | 11 | 2 |
| SUMMER | 68 | 10 | 0 | 8 | 10 | 0 | 0 | 0 | 4 |
| AUTUMN | 50 | 15 | 0 | 18 | 3 | 0 | 12 | 0 | 2 |
| WINTER | 55 | 3 | 15 | 15 | 1 | 5 | 0 | 0 | 3 |

对比内置默认（WeatherService.java:900-906）：
- WINTER: 晴36→55、雪30→15、暴雪14→5、雨4→3 —— 雨雪合计48→24，晴天36→55。
- 其它季晴天也略升、雨雪略降，保持季节特色（春有开花、秋有落叶、夏有雷暴）。

## 生效方式（关键）
- DB已改，但**服务端内存快照不会自动更新**——WeatherConfigManager.reload()才原子替换快照灌入WeatherService。
- Web reload端点 `/weather/v1/reload` 需JWT(实测HTTP 401,SpringSecurityConfig:69-73白名单无weather)——agent未越权绕过鉴权。
- **生效动作：重启服务端**（启动自动reload读新DB,WeatherConfigService.java:112）。重启由用户执行(agent只编译打包的授权边界)。

## 待用户拍板/边界
- 当前是12月=WINTER,重启后生效的是冬季新权重(晴55雨雪24)。换季自动用对应季新权重(已整行插齐)。
- roll30是双刃剑:坏天气抽中也会维持30分钟;已配合降雨雪权重缓解。
- broadcastIntervalSeconds未改(60s,改了需重启但本方案不涉及)。
- weather_override那条过期记录(163行)不影响。
- 真机未验:强度档→客户端视觉、晴雨占比、持续时长均需真机观察;DB值已逐条SELECT验证。
- 未改代码/未编译/未执行DDL(仅DML UPDATE+INSERT,用户授权方式A)。

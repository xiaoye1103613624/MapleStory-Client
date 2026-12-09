# 天气系统调优设计（2026-12-07）

> 用户："天气变化过于平凡，增加好天气持续时间、减少雨雪、更少大雨大雪，是设置默认权重还是什么？设计一下"。两路READ-ONLY审计。真机未验。

## 核心结论（两个伪命题纠正）
1. **无"晴/雨/雪各自独立时长"**：服务端每15分钟(rollIntervalMinutes)统一重掷全部区域天空，按当季权重决定下一种。时长抓手=roll间隔；占比抓手=季节权重。
2. **无"大雨/大雪"独立类型**：类型9种(CLEAR/RAIN/SNOW/OVERCAST/STORM/BLIZZARD/LEAVES/BLOSSOM/SANDSTORM)，"大雨大雪"=STORM/BLIZZARD × 强度档2。强度是独立轴(0轻/1中/2强)。
3. **客户端无天气决策**：只渲染服务端0x373D下发的sky字节，tick只推进时钟，无sky翻转逻辑。调客户端参数无效。

## 当前实际状态（dbx实测+源码默认）
| 配置 | 当前值 | 位置 |
|---|---|---|
| rollIntervalMinutes | 15分钟 | weather_timing_config(1行,enabled=1) / WeatherService.java:157 |
| dayLengthMinutes | 240分钟 | 同上（昼夜时钟，与天气无关） |
| 季节权重表 | **DB 0行→走内置** | WeatherService.java:900-906 |
| 冬季权重(当前12月) | clear36/rain4/snow30/overcast14/storm2/blizzard14/sand3 | :905 雨雪合计48>晴36 |
| 强度表(DB 1行,enabled=1) | rain0/snow0/overcast0/storm2/blizzard2/sand2 | weather_intensity_config |
| weather_region/map_region | 0行→走枚举bias | — |
| weather_override | 163行,唯一enabled=1已过期(11天)→当前不生效 | — |

**"雨雪多"根源**：内置冬季权重 snow30+blizzard14+rain4=48 > clear36。
**"大雨大雪"观感来源**：storm/blizzard强度仍=2（雨/雪已调到0，风暴没调）。

## ⚠️ 整行替换陷阱（顶层设计坑）
WeatherConfigManager.reload():125-137——某季节只要DB有任意行，就只用DB行构建整季权重，未插入的profile权重=0。当前表空，一旦只插一条(WINTER,CLEAR,60)，冬季就只剩晴天、雨雪雷暴全消失。**必须一次性插齐该季9个profile**。

## 三轴调优方案（用户目标→抓手）
### 轴1 好天气更久 → roll间隔 + clear权重（双刃剑）
- rollIntervalMinutes 15→25/30：切得慢、每种天气（含好天气）维持更久。
- **双刃剑**：坏天气一旦抽中同样维持更久 → 必须配合轴2降低雨雪权重。
- 生效：Web `/weather/timing/save` 即时（下个deadline用新值）。

### 轴2 雨雪更少 → 季节权重（插入WINTER整行9个profile）
- 建议 WINTER：clear55/rain3/snow15/overcast15/storm1/blizzard5/leaves0/blossom0/sandstorm3（和97）。
- 雨雪从48→24，晴天36→55。一次性插齐9行避开整行替换坑。
- 生效：Web `/weather/seasonWeight/save` 即reload即时。

### 轴3 大雨大雪更少 → 强度档
- storm_intensity 2→0/1、blizzard_intensity 2→0/1，只降视觉强度不改出现频率。
- 生效：Web `/weather/intensity/save` 即时广播。

## 生效方式
- timing(day/roll)、seasonWeight、region、override、intensity：Web save即reload即时生效。
- broadcastIntervalSeconds：改后**必须重启服务端**（World启动只读一次）——本方案不涉及。
- override优先级最高会架空权重；当前那条已过期不影响。

## 两种落地方式
A) 纯DB/Web（零代码，推荐）：按轴3→轴2→轴1顺序操作，即时生效可回滚。
B) 改代码内置表(WeatherService.java:900-906默认权重/:157 roll/:260 override)：需重新编译发版，适合想维持"表空走内置"架构。

## 待用户拍板
1. rollIntervalMinutes调到多少（25/30/45？越高坏天气也越久）
2. 是否接受WINTER权重表整行插入（9个profile全配）
3. storm/blizzard强度降到0还是1
4. 方式A(DB/Web即时)还是方式B(改代码发版)

真机未验：强度档→客户端渲染参数在weather_profiles.inc，未真机看视觉；持续时长推算是数学期望非真机统计。

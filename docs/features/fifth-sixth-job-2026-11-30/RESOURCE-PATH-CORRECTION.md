# 6转动画帧路径纠正（2026-12-01，用户第三次纠正）

> 我曾错误断言"6转动画帧三端拿不到（282 .ms加密/192无6转/服务端dump无像素）"。用户质疑"不是在客户端资源中吗"——彻查证实用户正确：6转技能资源在 `Data/Skill/_Canvas/_Canvas_00N.wz` 分卷，我此前只查了 Data.wz/Packs/*.ms，漏了 Skill/_Canvas（重演"没查全就说没有"）。

## 实证
- 282 `Data/Skill/_Canvas/` 有126个分卷(_Canvas_000..125，每个50-100MB真像素)，顶层就是 `114.img`/`10114.img`/`1114.img` 等技能img。
- search_by_keyword 逐卷定位：1141500 在 `_Canvas_005.wz/114.img/skill/1141500`，各职业6转 id（101141500/11141500/1141500/151141500/16114/2114/3114/4114/5114/6114 等）分布在 _Canvas_001/003/005/021/031/043/058/078/086/092。
- 1141500 子节点：`icon/iconMouseOver/iconDisabled/hit/0`（有 hit 动画判定 + `0` 帧节点）；icon=32×32 PNG。effect/summon/action 路径 MISS（282把动画帧放 _Canvas 外链/orange-wz读1×1）。
- 6转数值权威源：282服务端rar `data/wz282/Skill.wz/Skill/114.img.xml` 的 1141500（info.type=1/areaAttack=1、action=6thSpiritCaliber、common: maxLevel30/mpCon1200/mobCount15/attackCount14/cooltime360/damage=232+8*x）——已提取到 evidence/tms282/skill/。

## 5转资源（192，已验证完整可读）
- 192 `Skill_019.wz/40001.img/skill/400011001` = 373节点（summon 59帧DXT5内嵌可读 + common 13项公式 + action/weapon/req/psd）。
- DXT5 格式：083 客户端源码 `Util/WzRuntime.cpp:485-488/684-688` 用 squish::kDxt5 完整支持解码（前序"083不支持DXT5"是orange-wz硬编码名单误判，非本端实测）——192 DXT5帧可直接导入不转格式（用户已拍板）。

## 结论
- 6转动画帧**在282客户端 _Canvas 分卷中**，但282用外置Canvas关联（orange-wz读1×1），需确认能否提取真像素；5转动画帧在192内嵌可读，无此问题。
- 用户问"先不做动画会不会有问题"：会——5转400011001是召唤兽型技能，动画帧(skillEffect/SUMMON_ATTACK驱动)是核心表现；无动画则释放后看不到召唤兽/攻击特效，只剩数值伤害（如果连伤害链路也缺则完全无表现）。完整链路必须含动画帧。

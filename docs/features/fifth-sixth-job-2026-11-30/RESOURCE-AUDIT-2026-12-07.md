# 5/6转技能素材全面审计与修正（2026-12-07）

## 用户质疑
1. "4个5转技能共用同一 screen 动画？所有职业不同技能不可能相同动画，不是都找到原素材了吗，为什么要创作？"
2. "6转有几个职业/每职业几技能？对应错了吗？少了吗？素材对应/缺失？移植有问题。"

## 审计结论（282/280/192 三源一手证据）
### 5转 screen 嫁接是创作错误
- 400011004/054/068/047 在 282(`_Canvas_072.wz`)/280(`40001.json`)/192(`Skill_019.wz`) **三源都没有 screen 节点**——不是没找到，是原生不存在。
- 4技能各有专属演出素材（192 `_hash` 权威）：
  - 004: effect 15帧(272×152) + hit 7帧(120×120) + shootobj 8帧 + special 14帧
  - 054: effect 12帧(112×44)
  - 068: keydown 12帧(656×384) + hit 6帧(208×192) + prepare/keydownend
  - 047: effect 12帧(300×224) + effect0 16帧 + repeat 12帧 + special 4组 + hit 8帧(308×216)
- 只有 400011027 有 screen（27有效帧 684px，帧19 SHA `09c0931b…`）。
- 12-06 我把 027 的 screen 嫁接给4技能（创作），且合并时**丢了 `skill/` 容器结构**——双重错误。
- **修正**：从原始备份（`40001.img.bak-beforescreen-20261206`，SHA `5649b7e2…`）恢复 live 40001.img——移除错误 screen + 恢复 `skill/` 容器 + 保留4技能专属演出。

### 6转映射与素材
- 282 权威 `hexa-connect-skills.tsv:4-18/55-69`：15职业×2=30技能，本端 `快速转职.js:369-375` **逐条一致，0错配0遗漏0多余**。
- 素材：29/30 完整（icon/hit 等）；**5341500（火炮H1）原只导 icon，缺 iconMouseOver/iconDisabled/hit**（HEXA-DELIVERY.md:6 只导 icon 的根因）。
- **修正**：从 282 `_Canvas_090.wz/534.img/skill/5341500` 补3节点 → batch_convert_key(LATEST→GMS, verify ok+verified fingerprint `8fbdce28…`) → 合并进 live 534.img（保 skill 结构），SHA `7fc3e763…`。
- 282 有51个H1核心（15主流+36变体），本端只覆盖15主流（正确，未覆盖变体需另拍板）。

## 验证/边界
- 资源 SHA 实时核对：40001 `5649b7e2…`、534 `7fc3e763…`。
- 真机未验：技能 actual 演出/映射生效要重开客户端点测。
- DXT5 hit 帧在 083 渲染兼容（前轮 probe 已证 event_fireworks DXT5 valid=1，hit 同类）。

## 2026-12-07 补：shootobj 弹道飞行体闭环
用户要求："shootobj 要做，影响闭环都要做；低高版本素材位置不同，资源排查彻底；可优化查询但不能因超时不追查。"

### 彻底排查（orange-wz live，未因超时放弃）
live `40001.img/skill/400011004/shootobj` 逐层展开：
- `info`: start(-5,-63)、bodyWH(280×220)、deleteAlpha 等参数
- `moveList/p1/0..`: pos(0,0)+v（速度驱动弹道，非预设轨迹点）
- `layerList/b1/0..7`: 320×100 DXT5 真弹道贴图帧
高版本弹道在 shootobj，本端传统弹道在 ball——结构差异。

### 实现（commit 10229f96）
- SkillBullet.h/.cpp 新增 `VSkillBullet`：构造取 `shootobj/layerList/b1` 整 LIST 构造 Animation，get() 返回交 Bullet 飞行系统。
- Skill.cpp bullet 选择加 `hasshootobj` 优先分支（在 ball 之前）。
- 利用现有 `projectile && !attack.bullet → default: attack.bullet=skillid`（Skill.cpp:565）兜底，无背包子弹也创建飞行弹道。
- moveList 速度路径由本端 Bullet 直线飞行近似（路径语义简化，外观/命中闭环）——如实标注。
- MSBuild EXIT=0，exe SHA 40233ac0 部署 live 核对。真机未验。

### 至此 5/6 转链路终局
服务端三链路闭环；客户端 effect/hit/action/prepare/keydown/special/summon/repeat/effect3/effect4/shootobj 全有分支消费。无已知源码级真缺口。剩余仅真机验收 + shootobj 路径语义简化（直线近似速度轨迹）。

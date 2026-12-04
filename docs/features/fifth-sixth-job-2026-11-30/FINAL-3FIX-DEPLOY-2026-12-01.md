# 最终三路修复部署（2026-12-01 22:40）

> 用户质疑"问题都存在"→核算发现服务端改了没重编重启。本轮三路产物全部落地并保持闭环纪律。

## 已部署（核对时间戳）
- 客户端：SHA `0d0955aa0ca2b9a835735403e9f997d75bafece4a1da7aa94ec4380b16ae4ce6`，live T+8s一致，备份 `_backup_final3_20261201_223847`。
- 服务端：jar `22:39:20` 打包，22:39:43启动完成（30.574s），端口8484/8686 OPEN；含 moveTo 修复 + 6转XML。

## 三路
### 1. 5转传送蘑菇村+黑屏（真凶=服务端 moveTo 默认0）
- StatEffect.loadVSkillEffectFromCommon 漏设 moveTo → Java默认0 → applyTo把0当传送目标 → changeMap(0)=蘑菇村→map0无资源黑屏。上轮改客户端视觉层找错方向。
- 修复：StatEffect.java:266-269 `ret.moveTo=DataTool.getInt("moveTo",common,-1)`，服务端22:03重编+22:39重启生效。真机 setfield_trace.log 佐证 change_map→map=0。

### 2. 5/6转技能名/描述（25个真名写入live）
- 根因：live String/Skill.img 缺 name/desc 节点 → UISkillBook.cpp:89-95 占位名。
- 修复：搬运282/192明文(不搬加密img规避§3.1)写进live String/Skill.img，25 id×3字段=75项probe全对、零删原节点。5转用192简中(400011004=黑暗之矛)，6转用282繁中(1341500=滅世永恆之槍)。备份 Skill.img.bak_vskill_20261201_221905。
- 说明：h是单模板串非hN目录，等级描述由SkillData.cpp公式兜底生成，不需改源码。

### 3. 6转伤害数据（49文件/51技能补全）
- 根因：空壳XML只有maxLevel=30 → damage默认100/attackCount默认1 → "只普攻一下"。之前"49职业无数据"是过时误判。
- 修复：282权威源(wz282/Skill.wz/Skill/*.img.xml)补全49文件，51个connectSkill 1500 ID全真节点，1341500=600+20*x/AC6/6thDeadSpace，XML parse零失败、抽验114/134/214一致。备份 _hexa282_auth_backup/。
- subagent初版误用wz265镜像(<dir>标签)被hexa-damage-data三重交叉纠正→回滚用wz282权威源。

### 4. 扩展背包拖放（结构性修复，客户端已编译部署）
- 根因：set_cell从未调用→Icon几何恒(0,0)钉左上；落点用原始光标非图标中心。
- 修复：UIBagWindow.cpp:368 set_cell+draw_at、:490 get_drag_drop_point落点、:612 start_drag_at显式cell重载、:118-127原生Tab0/Tab1双态按钮。编译过。

## 诚实边界
- 真机未验：本轮全部源码/资源/编译/重启证据，施放技能/技能名/6转伤害/背包拖放的真机表现需当前端截图验收。
- 6转XML错映射脏节点(132/412/422/434/512/522.img.xml里的空壳1500)未清理，正确节点已在skillId//10000文件，是否清理待用户拍板。
- 并发会话覆盖live exe，验收实时核SHA(本次0d0955aa)。未git commit。

## 闭环纪律（本轮守住）
服务端改动必须：改源码→compile→核对class/jar mtime→重启→核端口→才能声明生效。之前违反导致用户测旧代码，本轮jar 22:39/日志启动完成已核。

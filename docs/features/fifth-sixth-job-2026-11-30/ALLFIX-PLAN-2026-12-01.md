# 五项全修 Plan（2026-12-01 23:15，用户拍板全部一起改）

> 五路READ-ONLY审计全齐，源码与真机SHA256一致(0d0955aa=build-lead-final)。用户授权dbx写库+全部一起改。

## 五项根因与修复
1. **P0伤害全消失**（damage-display-regression）：Effect懒根(img后端)未预装→DamageNumber::init启动期读空BasicEff.img→charsets全空→Charset::draw静默跳过。修=MapleStory.cpp:182前ensure(Effect)+init防御日志+全量审计启动期读懒根的静态表(Char/SkillData)。
2. **5转打不到怪**（vskill-port-diff）：V技能range空无兜底(SkillData.cpp:269/Skill.cpp:458/Combat.cpp:271,478)。修=Skill::apply_stats对common公式技能补body-size兜底range。
3. **5转技能集/等级**（vskill-port-diff）：400001xxx段强化技客户端+服务端双缺；核心+5不叠加(Player.cpp:1206不读VCore，服务端VCore是stub)。修=从192导入400001xxx段+服务端补40000.img.xml下发+Player::get_skilllevel叠加核心level(masterlevel放宽30)。
4. **6转全消失**（hexa-skill-missing）：DB characterid=1的skills表6转/5转行全0，赋予层断裂+无老号补发。修=dbx补发5转4技能+6转1341500(level30) + 快速转职.js去掉hasFifthSkills门槛+登录补发。
5. **扩展背包全功能**（bag-completeness-audit）：两套文档混用；FOCUSED焦点独占+drag_icon裸指针UAF；tooltip/右击/位置记忆空壳。修=去FOCUSED改Textfield常规焦点、drag_icon生命周期、统一拖拽路由、补tooltip/右击/位置记忆/auto真toggle+toggle开关语义。

## 数据库写授权（用户已给）
- 用户选"授权dbx补发技能行"：用dbx给characterid=1写5转+6转skill行，并改脚本防老号再炸。

## 验证门禁
- 两端编译：客户端build、服务端mvn compile+**核对class/jar mtime**+package+重启+核端口（上次血的教训：服务端改了没重编重启=没生效）。
- DB写后查询验证skill行。
- 资源导入走§3.1；live SHA核对；真机未验如实标注。
- 不git commit（用户没要求）。

# s9 服务端 6 转技能 XML 补全证据（hexa-xml-impl，2026-12-01）

## 目标与结论
用 TMS282.5 权威源 `data/wz282/Skill.wz/Skill/*.img.xml` 补全 s9
`E:\project\BeiDou-Server_s9\gms-server\wz\Skill.wz\` 下 6 转 1500 空壳节点（原仅 `maxLevel=30`）。
**结论：51 个 connectSkill ID 全部为真节点（含 damage/attackCount），空壳残留 0；49 个文件改动 + 2 个已真跳过；全目录 XML parse 零失败；抽验 114/134/214 与权威源逐字段一致。**

## 权威源与取证
- 源包：`E:\download\TMS282.5\TMS282.5_Server.rar`，7z：`C:/Users/11036/AppData/Local/JetBrains/Toolbox/bin/7z.exe`
- 正确路径：`TMS282.5\data\wz282\Skill.wz\Skill\*.img.xml`（391 个），提取到 `_hexa282_auth/`
- ID 权威表：`docs/features/fifth-sixth-job-2026-11-30/evidence/tms282/hexa-connect-skills.tsv`（51 个 1500 ID，7位/8位混用）
- 格式与 s9 完全一致（`<imgdir>/<int>/<string>/<vector x= y=>`），整子树深拷贝即可，无需转换。
- 锚点复核（`134.img.xml` L487-513）：`1341500` = damage `600+20*x` / attackCount `6` / action `6thDeadSpace` / mpCon 1200 / mobCount 15 / cooltime 360 / x 6 / z 15 / y `525+17*x` / v 14 / s 58。
- 抽验三方一致（hexa-damage-data 交叉）：wz282 权威 XML、wz265 dump（`<dir>` 标签）、dat282/skills/1341500.dat。

## 走过的弯路（诚实留证）
1. 初版误用 `data/wz265/Skill.wz/Skill_0000*.xml` 客户端镜像 dump（`<dir>` 标签、8 位 ID 空间）作源，ElementTree 静默跳过解析失败文件，误判 1341500 不存在并向 lead 发出「锚点错误」质疑。
2. hexa-damage-data 三重交叉验证纠正：权威源是 wz282（任务原路径正确），wz265 的 `1341500` 在 `<dir name="1341500">`（L2491），6thDeadSpace L2512、damage L2517、AC 6 L2519，数值一致；`600+20*x` 是共享公式（1341500/152141500/31241500 都有）。
3. 初版 wz265 数据已写入 43 个文件；**全部回滚到备份**后改用 wz282 权威源重补。初版备份仍在 `_hexa282_backup/`（仅作过程留证，不代表最终状态）。

## 改动清单（49 文件 / 49 节点）
按 `skillId//10000` 定位正确 img，**未采信** `_gen_server_hexa_xml.py:10` 的错误映射（该脚本把 1341500 挂到 132.img）。
132.img.xml 等错误映射脏节点**未触碰**（最小改动），遗留脏数据见「剩余风险」。

每个节点补入的完整子树：`info`(type/areaAttack) + `action`(6thXxx) + `common`(maxLevel/mpCon/damage/mobCount/attackCount/lt/rb/updatableTime/ndTime/cooltime/x/y/z/v/s/ignoreMobpdpR/bdR 等) + `screen`/`screen2`/`hit`/`additional_process`/`multiAttackInfo`/`psdSkill` 等权威原子节点。

| skillId | 文件 | damage | attackCount | action |
| --- | --- | --- | --- | --- |
| 101141500 | 10114.img.xml | 710+23*x | 6 | 6thChronoTrigger |
| 12141500 | 1214.img.xml | 1050+35*x | 10 | 6thPhoenix |
| 1241500 | 124.img.xml | 397+13*x | 9 | 6thSacredBastion |
| 13141500 | 1314.img.xml | 830+28*x | 10 | 6thGustField |
| 1341500 | 134.img.xml | 600+20*x | 6 | 6thDeadSpace |
| 14141500 | 1414.img.xml | 388+14*x | 12 | 6thSilence |
| 142141500 | 14214.img.xml | 563+18*x | 12 | 6thAnotherRealm |
| 151141500 | 15114.img.xml | 680+23*x | 10 | 6thMaestro |
| 15141500 | 1514.img.xml | 700+23*x | 5 | 6thAbbyssoRage |
| 152141500 | 15214.img.xml | 600+20*x | 8 | 6thUnlimitedCrystal |
| 154141500 | 15414.img.xml | 420+14*x | 15 | 6thSandStormLoop |
| 155141500 | 15514.img.xml | 561+18*x | 14 | 6thGreatOldOne |
| 161141500 | 16114.img.xml | 750+25*x | 12 | 6thAscension |
| 162141500 | 16214.img.xml | 1050+35*x | 7 | 6thFullBloom |
| 164141500 | 16414.img.xml | 503+17*x | 8 | 6thBreakThroughPre |
| 172141500 | 17214.img.xml | 540+18*x | 12 | 6thFlowOfOrigin |
| 175141500 | 17514.img.xml | 320+10*x | 15 | 6thMHPahwangPunch |
| 21141500 | 2114.img.xml | 750+25*x | 14 | 6thFinalChapter |
| 2141500 | 214.img.xml | 270+9*x | 12 | 6thDanceOfFireAndPoison |
| 22201500 | 2220.img.xml | 580+18*x | 15 | 6thZodiacBurst |
| 2241500 | 224.img.xml | 360+12*x | 7 | 6thFrozenLightning |
| 23141500 | 2314.img.xml | 347+12*x | 10 | 6thReturn |
| 2341500 | 234.img.xml | 270+10*x | 8 | 6thHolyAdvent |
| 24141500 | 2414.img.xml | 390+13*x | 15 | 6thDefyingFate |
| 25141500 | 2514.img.xml | 300+10*x | 11 | 6thAdvent |
| 27141500 | 2714.img.xml | 1500+50*x | 7 | 6thHarmonicParadoxLoop |
| 31141500 | 3114.img.xml | 1500+50*x | 4 | 6thBuriedSanctum |
| 31241500 | 3124.img.xml | 600+20*x | 10 | 6thRequiem |
| 3141500 | 314.img.xml | 705+24*x | 14 | 6thWarInTheShade |
| 32141500 | 3214.img.xml | 902+29*x | 11 | 6thCrimsonPactum |
| 3241500 | 324.img.xml | 780+26*x | 7 | 6thAceInTheHole |
| 33141500 | 3314.img.xml | 1266+41*x | 7 | 6thLinkedImpact |
| 3341500 | 334.img.xml | 775+26*x | 9 | 6thForsakenRelic |
| 35141500 | 3514.img.xml | 1020+34*x | 8 | 6thMissileBarrage |
| 36141500 | 3614.img.xml | 350+12*x | 7 | 6thArtificialEvolution |
| 37141500 | 3714.img.xml | 750+25*x | 10 | 6thAccelBreak |
| 41141500 | 4114.img.xml | 420+10*x | 15 | 6thQuickDraw |
| 4141500 | 414.img.xml | 484+18*x | 7 | 6thLifeOrDeath |
| 42141500 | 4214.img.xml | 540+11*x | 15 | 6thKN_OverlordDescent |
| 4241500 | 424.img.xml | 480+16*x | 6 | 6thSavageAssault |
| 4361500 | 436.img.xml | 480+16*x | 5 | 6thKarmaBlade |
| 51141500 | 5114.img.xml | 750+25*x | 7 | 6thLightPulse |
| 5141500 | 514.img.xml | 690+23*x | 13 | 6thLiberateNeptunus |
| 5241500 | 524.img.xml | 640+21*x | 12 | 6thWarship |
| 5341500 | 534.img.xml | 960+32*x | 4 | 6thSuperCannonExplosion |
| 61141500 | 6114.img.xml | 991+33*x | 8 | 6thSuccession |
| 63141500 | 6314.img.xml | 300+10*x | 8 | 6thAnnihilation |
| 64141500 | 6414.img.xml | 340+12*x | 8 | 6thMassacre |
| 65141500 | 6514.img.xml | 334+12*x | 9 | 6thGrandFinale |

跳过（已是真节点，来源与权威源一致）：`11141500`(1114.img.xml, 1050+35*x/AC5)、`1141500`(114.img.xml, 232+8*x/AC14)。

## 校验结果（命令与输出）
- `python tools/_hexa282_auth_verify.py` →
  `VERIFY_OK: 49 FAIL: 0` / `ALL_S9_XML_PARSE_FAIL: 0` /
  `CONNECT_IDS: 51 | REAL: 51 | SHELL_REMAIN: 0 []`
- 抽验：`1141500`/`1341500`/`2141500` 三项 S9 与权威源 damage/attackCount/action 全 `CONSISTENT=True`。
- 行级 diff（134.img.xml）：空壳 `maxLevel=30` → 完整子树，`info/action/common/screen/screen2/hit/...` 增量；XML 声明头已恢复原样（`<?xml version="1.0" encoding="UTF-8" standalone="yes"?>`）。

## 剩余风险 / 未做到项
- **真机未验**：仅源码/XML 层证据，未启动服务端/客户端，未发包验证 6 转技能实际伤害与特效（按任务约束不动 live exe、不部署）。
- **错误映射脏数据未清理**：`132.img.xml` 的 `1341500`、`412.img.xml` 的 `4141500`、`422/434/512/522.img.xml` 的对应空壳节点是 `_gen_server_hexa_xml.py:9-11` 历史错映射产物；按最小改动原则未删除，正确节点已在 `skillId//10000` 文件补全。是否清理需 lead 拍板。
- 权威源 52 个 1500 节点中 `80001500`（soulSkillMugongJP）不在 connect 51 表内，未改 s9。

## 产物
- 权威源提取：`_hexa282_auth/`（391 个 img.xml）
- 最终备份：`_hexa282_auth_backup/`（49 个改前文件）
- 脚本：`tools/_hexa282_auth_scan.py` / `_hexa282_auth_apply.py` / `_hexa282_auth_verify.py` / `_hexa282_restore_header.py`
- 结构化证据：`tools/_hexa282_auth_scan_out.json` / `_hexa282_auth_apply_out.json` / `_hexa282_auth_verify_out.json`
- 过程留证（已回滚的初版）：`_hexa282_extract/` / `_hexa282_backup/` / `tools/_hexa282_*.py`（非最终源）

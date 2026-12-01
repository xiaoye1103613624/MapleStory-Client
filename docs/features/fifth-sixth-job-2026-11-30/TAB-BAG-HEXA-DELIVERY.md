# 5转tab/6转配置/收纳背包UI 三修交付（2026-12-01 00:40）

> 用户三张当前端截图：①技能栏只有 I-IV 无 V tab ②6转"HEXA技能数据暂未配置" ③收纳背包用错UI。全部行号级定位修复，源码+编译证据，真机未验。

## 已部署
- 客户端：统一 Rebuild EXITCODE=0，产物 `c5ce81c370701635db6bf7074cfcdb186c4d872b4590af4e1d3adbb5bf50d665`，live SHA T+8s 一致，备份 `_backup_tab_bag_20261201_004037\`。
- 服务端：已重启（PID 180700，端口 8484/8686 OPEN，日志"北斗 启动完成 33.928s"，NFE=0）；jar `gms-server/target/BeiDou.jar` SHA `5ae450f7…`。

## 三修
### 1. V/VI tab 对4转角色不显示（tab-fix）
- 根因：`UISkillBook.cpp:970 change_job()` `set_active(i <= level)`——简化版不改 jobid，4转角色 level=FOURTH，V/VI(i=5,6) 永远 false；另 :862-875 TAB键分支 `new_tab<BT_TAB6 && id<=level` 双暗门，键盘也到不了。
- 修复：:972-985 V/VI 恒 active（前4 tab 保持 i<=level）+ :866-877 TAB 键 allowed 条件放宽 + LOG_INFO。draw:511 的 `!is_active() continue` 随 active 联动自动放行；change_tab/button_pressed/joblevel_by_tab 均已可达无需改。

### 2. 6转"HEXA技能数据暂未配置"
- 根因：`SIXTH_JOB_SKILLS` 14职业 id（1141500…）在服务端 WZ 全部缺失 → `SkillFactory.getSkill` 全 null → granted=0。客户端 live 有这些技能节点（114.img/skill/1141500 等），但服务端 `wz/Skill.wz/` 没有对应 6转技能数据。
- 修复：`tools/_gen_server_hexa_xml.py` 为14职业生成/追加 `wz/Skill.wz/{114,124,132,...}.img.xml`，每节点含 `common/maxLevel=30`（满级可下发/显示；伤害/buff 简化版不做，s9 VSkill 框架未对齐）。XML 格式校验通过；服务端重启实机加载，NFE=0 启动完成。

### 3. 收纳背包用错UI（bag-window-ref）
- 根因：`UIBagWindow.cpp:54-58` 用主背包 `Item["backgrnd"]`，不是参考 `收纳背包\UI.wz` 的 Bag 资源；README:36 旧口径误写"未使用参考扩展背景图"。
- 修复：背景改 `nl::nx::UI["Bag.img"]["Bag"]["backgrnd"]`（207×248，与 WIN_W/H 一致）；关闭按钮改 `Bag/BtClose` 四态 MapleButton；顺带接通原死代码（按钮从未 draw_buttons/button_pressed，现在能点关窗）。tab 底板保留 Item/New plate + i18n 中文（用户拍板），因 Bag tab 图实测仅 17×5/33×5/25×5/23×5 小图标且只有4个，语义不符5分类，注释留尺寸证据。

## 诚实边界
- 未真机点测：V/VI tab 实际显示、6转技能赋予/显示、收纳背包 Bag 背景渲染与关闭按钮，待用户当前端截图验收。
- 6转技能 cooltime/伤害/buff 未精确求值（简化版），s9 VSkill 框架未对齐。
- 并发会话多次覆盖 live exe/bundle，验收时实时核 live SHA（本次部署后为 c5ce81c3）。
- 未 git commit。

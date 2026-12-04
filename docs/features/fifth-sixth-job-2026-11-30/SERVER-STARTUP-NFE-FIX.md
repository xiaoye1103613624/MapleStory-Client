# 服务端启动 NFE 修复（2026-11-30 23:59）

> 用户报错"服务端启动失败 NumberFormatException: 220-4*x"，实机验证修复完成。

## 因果链（堆栈铁证，非猜）
```
[Server.init:697] wz 加载任务 ExecutionException
  → SkillFactory.loadAllSkills:115 → loadFromData:399（V技能 common 生成分支）
  → StatEffect.loadVSkillEffectFromCommon:253  ret.cooldown = getInt("cooltime",common,0)
  → DataTool.getInt(String,Data,def):214 → getInt(Data,def):199  Integer.parseInt("220-4*x") → NFE
```
数据源：`wz/Skill.wz/40000.img.xml:2595` `<string name="cooltime" value="220-4*x"/>`。
触发前提：23:36 把 SkillFactory.loadAllSkills 的 img 名长度过滤 `<=8`→`<=9` 以加载 5转V技能（40000.img..40005.img 是 9 字符），否则这些 img 被跳过不会读到公式字段。

## 根因
`DataTool.getInt(Data,int def)` 对 STRING 节点无保护 `Integer.parseInt`，V技能公式字段（含 x 变量）直接抛 NFE 中止整个 wz 加载任务 → 服务端启动失败。前序虽有 parseEval（精确求值）与 getIntConvert(def)（容错），但该调用链走的是 getInt(def)，遗漏了。

## 修复（BeiDou-Server_s9 源码）
1. `DataTool.getInt(Data,int def)` :199：STRING 分支加 try-catch，失败返回 def；Long/Short/Integer 各类型兼容（原仅 Integer/Short，Long 会 CCE）。
2. `DataTool.getInt(Data)` 单参 :56：同样 STRING 容错 + 类型兼容（前序加固，覆盖其它调用链）。
3. `DataTool.getIntConvert(Data)` / `getIntConvert(String,Data)` 无 def 两版：同样 try-catch + 公式返回 0（前序加固）。
4. 精确求值仍走 `parseEval(path,data,level,def)`（CaltechEval），loadVSkillEffectFromCommon 里 time/mpCon/damage 等公式字段用它，不受影响；cooltime 用通用读取取到 def=0（V技能冷却不在本简化版精确计算）。

## 验证（实机，非仅编译）
- mvn compile EXITCODE=0；_restart_qa.bat（target/classes）启动服务端。
- out.log NFE 次数：修复前 7 → 修复后 **0**。
- 端口 8484 OPEN；日志"北斗 启动完成，耗时 31.589 s"，客户端 127.0.0.1 已连登陆端口。
- package 重打 jar：`gms-server/target/BeiDou.jar` SHA `3f8fdfbc24478f1f`（23:59）。当前运行服务用修好的 classes；jar 也已同步，下次用 jar 启动即修复版。

## 诚实边界
- 5转技能 cooltime 通用读取取 def=0（简化版未精确按等级求冷却）——功能可赋予/显示/释放，但冷却数值可能不准，真机未验。
- 6转技能实际伤害/buff 效果仍依赖 s9 VSkill 框架对齐，未验。

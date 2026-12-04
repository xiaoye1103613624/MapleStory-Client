# "问题都存在"根因：服务端改了没重编重启（2026-12-01 22:04）

> 用户质疑"今天说的很多问题都改完了吗？怎么问题都存在"。核对发现核心闭环漏洞：源码改了但服务端没重编重启，用户测的是旧服务端。

## 核对结果（22:02 实测）
| 项 | 状态 | 证据 |
|---|---|---|
| live客户端 | `9d5cee97`（21:21黑屏修复版）确实部署 | SHA一致 |
| 5转传送蘑菇村修复 | 源码:269 `ret.moveTo=DataTool.getInt("moveTo",common,-1)` 改了，但 **StatEffect.class 停在20:18**（旧）→ 服务端没重编重启，用户21:47/21:59测的是旧代码 | class mtime < 源码修改时间 |
| 服务端jar | 20:50打包 `08265bf8`，不含moveTo修复 | jar mtime |
| 6转伤害/技能名 | 审计中，未实现未部署 | — |
| 扩展背包拖放 | 审计中，未实现未部署 | — |

## 根因链（确凿，真机日志+源码双证）
5转技能走 `StatEffect.loadVSkillEffectFromCommon` 漏设 moveTo（Java int默认0）→ `applyTo` 的 `if(moveTo!=-1)` 成立→ `changeMap(0)`→客户端加载map0(蘑菇村无资源)→黑屏。**两个现象(传送+黑屏)同一根因，上轮改客户端视觉层完全找错方向。**
真机 setfield_trace.log佐证：`-> change_map` → `fade done map=0 portal=0 enter_game=0`。

## 已修复（22:03生效）
- StatEffect.java:266-269 加 `ret.moveTo = DataTool.getInt("moveTo", common, -1)`（对齐loadFromData:534）
- 服务端 mvn compile（class 22:03:19）+ 重启（22:04，端口8484/8686 OPEN，无异常）

## 教训（闭环纪律）
skill门禁明确"服务端字段改动须提示重启"——之前违反，把"源码改了"当"修好了"。今后服务端改动必须：改源码→compile→**核对class/jar mtime**→重启→核端口→才能声明生效。

## 仍在进行（未部署，别误判为已修）
- 技能名/描述补全（vskill-name-desc审计中）
- 6转damage/attackCount补全（hexa-damage-data审计中）
- 扩展背包拖放/图标偏移/标签UI（bag-drop-ui审计中）

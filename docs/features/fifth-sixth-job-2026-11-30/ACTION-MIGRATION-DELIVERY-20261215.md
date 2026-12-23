# 6转专属施法动作迁移交付（2026-12-15 阶段2）

> 用户两次关键指正：①"高版本一个端证据不足就多个高版本一起验证，不可随意适配"；②"高版本资源在分类_Canvas目录，不能按低版本路径查，先深入考量资源数据再说结果"。
> 两次指正都正确：初版用低版本 Skill 路径找6th动作、误判"需引擎重构"，深挖后发现动作帧在 `Character_000.wz/00002000.img`，本端机制天然匹配。

## 一、取证结论（多端交叉，本轮实时实证）

1. **6th动作帧真实位置**：282 `Data/Character/Character_000.wz/00002000.img/<动作名>`（不是 Skill/_Canvas）。30个6th动作节点全部存在（orange-wz 30/30）。
2. **结构本质**：每个动作是「经典stance + frame + delay + move(+alpha/rotate/hide*)」的动作脚本序列，段名 0/1/2..（部分含 load/fixDir 特殊控制段）。本端 `BodyAction`(BodyDrawInfo.h:30) + `BodyDrawInfo::init`(读 Character["00002000.img"]) + `CharLook::set_action` + `SingleAction::apply` 结构完全一致，**无需引擎重构**。
3. 用到的stance：alert/blink/shoot1/shootF/swingOF/swingT1/swingT2。本端仅缺 `blink`（1个动作6thDeadSpace用）。

## 二、已部署（live，2026-12-15 15:32）

### 资源（orange-wz门禁：源LATEST IV读→目标GMS IV文本节点值级注入→save_as异路径→备份→原子替换）
- `Data/Character/00002000.img`：注入30个6th动作序列（28个首次+2个补漏 YamazDecree/Warship）。SHA16 `7899F34981D57223`。
- 15个 `Data/Skill/<前缀>.img`：给30个6转技能补 `skill/<id>/action/0` = 6th动作串（服务端XML权威值）。
- **部署后 live probe：CHAR动作 30/30 + SKILL action节点 30/30，全部校验通过。**

### 代码（隔离构建 EXITCODE=0）
- `Character/Look/BodyDrawInfo.h BodyAction`：新增 `alpha`/`rotate` 字段读取+getter（默认 alpha=255/rotate=0，旧技能零回归）。**仅存留，绘制链暂不消费**——应用语义无IDA直接证据，禁臆造，待真机观测再定。
- `Character/Look/BodyDrawInfo.cpp:68-82`：action段 stance=NONE 时跳过+日志（防御：本端无 blink stance，不硬映射、不让NONE进播放链）。
- live exe SHA `c47286e87f62df01ac28526ad3957a748834bd5411185ae786d880db1fd80616`，与编译产物一致。

## 三、诚实边界 / 未做项

1. **真机未验**：所有验证为 orange-wz 节点 + 源码 + 编译。需用户重开客户端实测6转施放有专属动作、伤害正常。
2. **alpha/rotate 未应用绘制**：字段已从权威节点存留，但 CharLook 绘制链未消费（无IDA直接证据证明应如何作用，避免错误表现）。核心动作（stance/frame/delay/move）已完整可播。
3. **6thDeadSpace 的 blink 段**：本端无 blink stance，该段被跳过（防御），动作退化为前段；不臆造映射。
4. **特殊控制段 load/fixDir**：源动作的 load/fixDir 段被原样注入，但本端 next_actionframe 只走数字帧，这些段不消费（特效控制，非动作帧）。
5. **并发覆盖警示**：部署前发现 live exe 曾被其他会话/登录器覆盖为 `09a83c29...`（非本轮改动）；本轮已用编译产物覆盖为 `c47286e8...`。后续如再被回滚需重新核对 SHA。
6. 备份：`E:\MXD\BeiDou-Client-xy\_bak_6th_action_20261215_153227`（含exe/00002000.img/15个skill img原文件）。

## 四、回滚
关闭客户端 → 从备份目录还原 exe + 00002000.img + 15个skill img。

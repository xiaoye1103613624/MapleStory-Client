# 四路全修部署（2026-12-01 23:52）

> 用户新增硬性准则（IDA/文档证据→详细文档→逐项实现）已固化长期记忆。本轮四路均按"行号级审计文档打底→实现"执行。源码/资源/DB/编译/部署证据，**真机未验**。

## 已部署
- 客户端：SHA `ca45cb2347b099f13bc6a8b4b217f102b07643aa4bf766e65981622ab6f8a73e`，live T+8s一致，备份 `_backup_allfix2_20261201_235133`。
- 服务端：重启完成（端口8484 OPEN），日志 `[VSkill] 1341500 走common公式加载 maxLevel=30 6转=true`。

## 四路（每路都有审计文档打底）
1. **P0伤害全消失**（damage-display-fix，审计damage-display-regression）：Effect懒根(img后端)启动期被Char::init+DamageNumber::init读空→静态表全空→Charset静默跳过。修=ResourceService门面ensure_root(RootId::Effect)在两init前调用，Nx后端no-op零回归；防御日志(diag::trace绕开Release LOG no-op)；懒根审计确认只有这两处静态表。
2. **5转打不到怪**（vskill-range-fix，审计vskill-port-diff）：range空无兜底。orange-wz probe发现同类5转common普遍带lt/rb真值→优先真值、无则兜底Rectangle(-80,80,-60,40)，hrange=1.0f；零回归。
3. **5转技能集+核心+5**（vskill-set-core，审计vskill-port-diff）：从192导入400001xxx共64个强化技能(§3.1跨key verify)到live 40000.img + String；核心+5在Player::get_skilllevel叠加VCoreState bonus。诚实边界：服务端VCore是stub无数据→核心+5真机暂不可见(另案)；192资源无level子树→只抬等级数值不改伤害。
4. **扩展背包按文档重做**（bag-rebuild-docs，审计bag-completeness-audit）：结构性换本质方案——去FOCUSED焦点独占(头号根因)、drag_icon生命周期对称remove_icon_if修UAF、tooltip/右击/位置记忆/AUTO真toggle/BT_BAG toggle补齐、统一拖拽路由。服务端action5/6/7核实真实现无空壳。F9未做(硬绑TreasureBox，超出授权)。

## 6转补发（dbx授权）
- DB核查：characterid=1有5转4技能(400011004等)但无6转1341500；审计hexa-skill-missing的"6转21行"是BETWEEN口径误算(实为普通7位技能)。
- 已dbx INSERT 1341500(level30/masterlevel30)，服务端重启后加载确认。

## 诚实边界
- 真机未验：四路+6转补发的实际效果需当前端截图验收。
- 核心+5真机不可见(服务端VCore stub另案)；F9 toggle未做；192 400001064无图标未导入。
- 并发会话覆盖live exe，验收实时核SHA(本次ca45cb23)。未git commit。

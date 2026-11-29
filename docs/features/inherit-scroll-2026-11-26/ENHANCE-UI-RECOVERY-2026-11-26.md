# 强化功能 UI 全量恢复（2026-11-26）

## 用户反馈
魔方双击后只有空壳/一行英文提示，UI 基本全错，窗口不居中。要求全部检查强化物品和 UI。

## 根因（取证）
1. **面板节点缺失**：UIEnhance.cpp:51-76 FAMILIES 表 22 族节点名，但 live `UIWindow2.img` 实测只有 `MiracleCube`/`HyperMiracleCube` 两个 1×1 空壳，其余 20 族完全缺失 → 空壳/一行字。192 真实面板在 UI_004.wz（魔方/锤/印章/净化/炼金/协同/罐/大师/灵魂）、UI_005.wz（星之力）、UI_006/007.wz（火焰）。
2. **窗口不居中**：UIEnhance.cpp:159 硬编码 `position=(320,140)`。
3. **英文提示**：hint 画在左上(:319)，locale 无 `ench.hint.*` 键时回退；旧构建回退文案有英文开头（Potential Stamp/CUBE）。
4. **标题/按钮**：部分面板按钮名（BtUse/BtReset/BtExit/BtClose/BtOK/button:*）不在原候选表；action22 错用 MiracleCube 节点；backgrnd 缺失族（SoulCollector/PotEmbiggener）无回退。
5. **1×1 inlink 图标**：5530341/5530342/5062501 图标是 1×1 空壳+_inlink，客户端不解析 → 空白。

## 已实施
### 代码（提交 6e2bfd2d）
- UIEnhance.cpp: 按钮候选补 5 个+火焰 button:*+bt_extract；button_pressed 分类；backgrnd→backgrnd0/backgrnd2 回退；action22→FlameResurrection；居中 LayoutPolicy::Center + center_on_screen()。
- UiAssetResolve.cpp: window_enh 扩展 UIWindow4/6/8/PL.img 根。
- 另含另一工作线为解构建阻塞的 `mutable Text` 修复（UIChatEmoticon.h/UIDailyCheckin.h，未纳入本次提交，避免混入其未完成改动）。

### 资源（live，node 级换 key）
- **UIWindow2.img**：导入 192 全 22 族 34 个面板节点（含变体），850 条 bake op 展开所有 1×1 inlink/outlink 为实体 PNG；无 backgrnd 族的 backgrnd0/backgrnd2/子包均导入。SHA EA88797A(56KB)→D7A38807(11.5MB)，备份 .bak_20261126_panels。
- **0506.img/0553.img**：3 个 1×1 inlink 图标 + 2 个 iconRaw 修复，SHA 变化，备份 .bak_20261126_inlink。
- batch_convert_key(ZERO→GMS verify:true) 全流程；--resource-probe OK；10s 短启无 0xc0000374。

### 本轮其它 6 问题修复（提交 6cb349b0 / d81743906d）
- 道具 tooltip 描述宽度 185→172、底部空白 descdelta 重复累加消除。
- 装备属性负差值 (-N) 不显示。
- 高版本槽位 prefix override（1190500 纹章不再判武器/Pocket）。
- 服务端 DTO 突破三件套补全（DB 有值发包为 0 的根因）。
- 图腾 1202133/1202136 资源属性落 DB；第二项链 -51 测试数据；主武器突破 DB 数据（22:24 后写入当前实例）。

## 部署状态（实时核对）
- live exe SHA `ab878670651a831e87a30563a21c686ff5998a53aa87ba5b412ac1720d218881`（来自 build-ui10fig-full-20261126，含 UIEnhance 全部修复，strings 命中 FlameResurrection/button:btOk/BtReset）。
- live UIWindow2.img SHA `d7a38807…`（34 面板），0506.img `94815551…`，0553.img `cdb20ac8…`。
- 服务端进程需重启以加载 DTO 突破补丁（d81743906d）。

## 真机测试清单（未验收）
1. 重启服务端（DTO 突破补丁生效）
2. 登录角色1：双击 USE 神奇魔方(5062000)→应显示 228×255 真实面板+居中+中文提示+按钮；双击黑魔方/白金/印章/铁砧/火焰等→各自 192 面板
3. 悬停主武器→突破行（limitBreak=50000+addLimitPoint=10000=+60000）
4. 戒指/图腾→不应再有 (-8)(-2) 负差值
5. 魔方道具图标（5530341/5062501）应显示真实图
6. 长说明文字不超框、底部空白正常

## 边界
全部为源码/资源/orange-wz 读回/probe/短启证据，未真机双击点测。用户上线按清单验收，异常发本端截图按行号继续。

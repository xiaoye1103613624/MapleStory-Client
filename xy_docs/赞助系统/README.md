# 赞助系统 — 最终实现逻辑

> 交付日期 2026-12-07。基于用户 5 项决策：允许改服务端 / 移植完整后端 / **战令 A 完整赛季节制** / 商城菜单走脚本（非游戏自带商城，卖高版本现金装备）/ 不接真实支付（赞助金额 + 三方充值后 CDK 对话发礼包或 GM 发放，与 CDK、GM 联动）。

## 1. 数据流（一句话）

```
三方充值 → Web/GM 发放(type14) 或 CDK 兑换 → sponsorService.recharge(总赞助↑+可消费↑)
        ├→ battlePassService.onSponsorRecharge(战令经验↑)
        ├→ BossLog "每日赞助" 累加（每日清零）
        └→ 玩家在四页签菜单领：每日/每周/每月/累计赞助、买赞助商店、办月卡/金卡、升战令
```

## 2. 交付物清单

### 客户端
- **零改动**（截图菜单为 NPC 文本，客户端原生支持 `#f`/`#L` 标记）。

### 服务端 `E:/project/BeiDou-Server`
- **后端 Java**（新增 30+ 文件）：
  - 移植：`SponsorService`(918行)、`SponsorController`、`SponsorEquipStatUtil`、6 entity+6 mapper+4 pojo、`SkillInfoDTO`；Web `sponsor.ts`/`index.vue`/locale。
  - 新建：`CdkService`(158行)、`CdkController`、`BattlePassService`(182行)、`BattlePassController`，3 CDK entity/mapper + 4 战令 entity/mapper。
  - 改：`GiveService.java`（注入 sponsorService/battlePassService、case14、每日BossLog联动）。
- **DB 迁移**（6 个，版本 58-63）：`xy_character_sponsor`/`xy_sponsor_config`/`xy_sponsor_reward`/`xy_sponsor_claim`/`xy_sponsor_skill_option`/`xy_sponsor_skill_grant` + CDK 3 表 + 战令 4 表 + 种子。
- **NPC 脚本**（`scripts-zh-CN/BeiDouSpecial/xy/sponsor/`，14 个 UTF-8 BOM）：
  - 主入口 `赞助中心主菜单.js`（四页签：商城菜单/赞助相关/福利活动/月卡菜单）
  - 子页签 `赞助相关.js`/`福利活动.js`/`月卡菜单.js`
  - 功能 `赞助支持.js`/`赞助商店.js`/`累计赞助.js`/`每日赞助.js`/`每周赞助.js`/`每月赞助.js`/`超级月卡.js`/`永久金卡.js`/`战令系统.js`/`战令奖励.js`
  - 复用既有：`CDK_兑换.js`、`9900004_1238.js`（首充）
- **入口**：`9900001新.js` case 610/611 + 会员中心分组新行；`VIP会员.js` case 603 改指向新主菜单。
- **缺陷修复**：见 `测试文档.md` §2（7 项）。

## 3. 截图 10 项映射

| 截图项 | 实现 |
|---|---|
| 商城菜单 | 赞助商店.js（NPC 脚本，卖高版本现金装备，用可消费赞助购买，可重复购买） |
| 赞助相关 | 赞助支持.js（说明+引导CDK）/ CDK_兑换.js（复用）/ 9900004_1238.js（首充）/ 累计赞助.js（档位限领） |
| 福利活动 | 每日/每周/每月赞助.js（每日 BossLog 清零档位；周/月读真实累计赞助+周/月键防重复） |
| 月卡菜单 | 超级月卡.js（188赞助/30天+每日工资）/ 永久金卡.js（1888赞助哨兵永久）/ 战令系统.js+战令奖励.js（A完整赛季制） |

## 4. 关键设计决策
- **战令 A 完整版**：赛季表 + 等级表（免费/付费双轨奖励 JSON）+ 角色进度表 + 领取记录表（每级每轨唯一约束）；赞助充值按 `exp_per_sponsor` 折算经验；付费轨道扣可消费赞助解锁；Web Controller 提供赛季/等级 CRUD。
- **赞助与 CDK/GM 联动**：CDK 批次 `recharge_amount>0` 走 `sponsorService.recharge()`；GM `type=14` 同样；两处都同步战令经验与每日 BossLog。
- **三套旧数据不强制迁移**：`accounts.money`/`getmoneyb()` 与新 `xy_sponsor_*` 并存，文档说明，管理员按需补发。

## 5. 状态与限制
- **编译通过**（`mvn compile` EXIT=0）。
- **真机未验收**：DB 迁移执行、菜单渲染、全链路领奖均未点测，见 `测试文档.md` §3。
- 战令/赞助具体奖励物品需 Web 后台配置（种子仅骨架）。
- 未接真实支付回调（符合用户决策）。

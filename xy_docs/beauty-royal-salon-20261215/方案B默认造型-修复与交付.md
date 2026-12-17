# 美容院方案B —— 默认显示当前造型/占位/按钮/名称（2026-12-15）

日期：2026-12-15 21:50 · 分支：feature/dev_0.0.1 · 味道：🔴 华为（可见 PUA 输出）
用户反馈（21:39 真机截图）："默认占位呢？角色形象呢？按钮、名称呢？"

## 一、根因（行号级）
- `UIBeautySalon.cpp:158`（旧）`if (s.id <= 0) continue;` → 未存档槽无 avatar。
- `cpp:279/287/290`（旧）占位/头像/按钮全带 `!locked` → unlocked=0 全锁→全不画。
- `cpp:243`（旧）`btn->set_active(!locked)` + `cpp:400`（旧）button_pressed locked 拦截 → 全不可点。
- 服务端 `BeautyHandler.java:79`（旧）`slot >= getUnlockedSlots` → 即便客户端发包，unlocked=0 时 save 被拒。
- 这是整套切换 RoyalSalon 时丢了之前拍板的方案B"默认显示当前造型"诉求。我的锅。

## 二、修复（全链路，点到面）
### 客户端 UIBeautySalon.cpp
- rebuild_avatars：删除 `id<=0 continue`，未存档槽以当前角色外观为底渲染（发型/脸型 tab 去帽子脸饰），avatar_valid=true。
- draw：占位改 `!s.saved`（不看 locked）；avatar 不再判 locked；按钮不再判 locked（每格显示）。
- rebuild：去掉 `set_active(!locked)`；button_pressed：去掉 locked 拦截。
- 确认发包：空槽（!saved）走 `BeautySavePacket`（先存当前造型），已存槽走 `BeautyApplyPacket`。
- 名称：saved 且有名字才画（皮肤跳过），未存槽显示"当前造型"视觉但无名字（符合原生）。
### 服务端 BeautyHandler.java
- handleSave 校验从 `slot >= getUnlockedSlots` 改为 `slot >= BeautyConfig.capacity()`——默认全槽可存。
- 解锁道具 5920000 保留（额外槽位/展示语义），不再阻塞基础保存/应用。

## 三、验证
- 服务端 mvn compile：MVN_EXIT=0。
- 客户端全量 Rebuild：0 错误（build.log 3042 警告均为既存）。
- 部署 live exe SHA `1941938e1c3d9752cf3eaa23ccceabf80f19d9dccc293eb2c64b3ab1ea2ac163c` = 构建产物；备份 bak-before-planB-20261215。
- live RoyalSalon.img SHA `273afc...`（本轮未动资源）。

## 四、剩余风险（如实声明）
1. 真机未点测（本轮为源码+构建+证据，需用户重启客户端验收）。
2. 服务端需重启（handleSave 改动要生效，重启服务）。
3. 登录器回滚 exe：核对 live SHA 是否 194193...。
4. avatar 全身渲染 20 个 CharLook 的开销/观感，真机确认；若过重可只渲染可见格。
5. 搜索逻辑未实现、页脚白字对比度——前轮遗留。

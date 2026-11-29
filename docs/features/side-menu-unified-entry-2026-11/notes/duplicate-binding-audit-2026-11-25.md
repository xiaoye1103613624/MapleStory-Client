# 「多个成员挂载同一功能 / 好几个点击都开魔女森林」审计（2026-11-25）

## 用户问题
"存在多个成员挂载同一个功能的吧？魔女森林之前好几个点击都是打开它。"

## 全配置源审计（行号级，结论：当前无重复绑定）
1. **live `E:\MXD\BeiDou-Client-xy\side_menu.json`**：13 个 leaf，arg 全部唯一；
   `witchforest` 仅 `leaf_witch` 一个。
2. **live `side_icons.ini`**：6 槽，arg = QuestLog/Event/DailyGift/DailyCheckin/DamageRank/ColorPrism，全部唯一。
3. **客户端 `Util/SideMenuConfig.cpp:447-474` builtin_seed**：20 个 leaf，arg 全部唯一；
   `:457` `leaf_witch` 是唯一 `witchforest`。
4. **服务端 `SideMenuService.java:67-82` seed**：arg 全部唯一；`:71` `leaf_witch` 是唯一 witchforest。
5. **`Util/FeatureRegistry.cpp:87`**：只有一个 `add("witchforest",...)` opener；
   `:74-112` 全表无重复 id/open_key。

**结论：当前数据/代码里不存在"多个成员绑同一功能"。**

## 历史现象的可能机制（不臆断，列证据）
- `FeatureRegistry.cpp:117-139` `find_opener()` 有 alias 兜底：`:133` `if (k=="forest"||k=="witch") return find_opener("witchforest")`。
  历史上若某些 leaf 的 arg 写成 `witch`/`forest` 等别名，或 arg 为空被 `:415` 用 item.id 兜底后恰好命中别名，都会落到魔女森林。
- `dispatch_item` (`UISideIconBar.cpp:406-425`) 对 Builtin 直接 `FeatureRegistry::open(arg)`，
  没有"该 arg 是否已被其他成员占用"的校验——过去 Web/seed 若配重复，点击必然开同一个窗，且无提示。
- UI 存储层排查：`UIElement.h` Type 枚举新增 DEATHNOTICE/BATTLESTATS 后，`x64/obj-Release/UIStateGame.obj`(12:44) 与 exe(12:47) 同步，
  是整工程构建，`EnumMap<Type,UPtr,NUM_TYPES>` 尺寸一致——排除 TYPE 索引错位导致"点 A 开 B"。

## 一次性加固（防复发，不是修当前数据——当前数据本就正确）
- Web 管理页 `src/views/game/sideMenu/index.vue` `saveItem()`：新增重复 arg 校验——
  保存 leaf 前检查 `doc.items` 中是否已有其他 leaf 占用同一 `arg`，命中则 `Message.warning(argDup)` 并拒绝保存。
- `locale/zh-CN.ts:52` / `en-US.ts`：新增 `sideMenu.message.argDup` 提示文案。
- gms-ui dist 重构建 `VITE_EXIT=0`，vue-tsc sideMenu 0 错。

## 真机状态（如实）
- 本轮未收到新的真机截图/崩溃；当前 3 个配置源审计均无重复，无法复现"多点开魔女森林"。
- 若用户真机仍观察到，需要具体哪几个成员点击后打开魔女森林（提供 id/名称），再针对性查那份配置。
- 未部署客户端 exe（本轮只改 Web 前端 + 文档；客户端代码无改动，live exe 仍为 E16FD031…）。

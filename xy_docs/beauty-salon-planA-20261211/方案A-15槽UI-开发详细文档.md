# 美容院方案 A —— 15 槽全身 UI（开发详细文档 / 待确认）

日期：2026-12-11 · 分支：feature/dev_0.0.1 · 状态：**5 项决策已拍板（2026-12-11 17:46），执行中**

## 0. 用户拍板决策（2026-12-11 17:46）
1. **槽位语义**：一屏可见 15 个（5列×3行），滚动后更多；**总容量 60**。
2. **tab 语义**：三 tab = 脸型 / 发型 / 皮肤，与文档 Hair/Face/Skin 一致（TAB_NODE={0,1,3} 保留）。
3. **预览**：已存槽 = 全身人物像（与文档 AvatarLook 语义一致）；空槽 = 沿用现有占位素材（enableHM/FM/SM）。
4. **容量来自服务端配置**：服务端配容量（默认 60）；**服务端容量从大改小时客户端要兼容——只取到服务端下发的最大值，不越界、不报错**。
5. **样式**：布局按截图，通用配色按原生 083 绘制（ui-photoshop §6）。

### 关键 BUG（本轮发现，必须一并修）
服务端 `PacketCreator.beautyData:4702-4707` 每个数组前写 `writeByte(SLOT_COUNT)`（hairCount/faceCount/skinCount
+ 3 个 savedCount），但客户端 `CommonHandlers.cpp:526-531` **未读这 6 个 count byte**，直接 read_int →
字节错位。60 槽扩容必须改为：客户端读 count byte，按 count 读元素，`取 min(count, 本地MAX)` 兼容服务端缩容。

## 1. 需求与证据
用户给参考端目标截图（sha256:4ea46f...），选方案 A：做 5 列×15 槽、全身人物像、滚动条、
粉色"应用造型"/红色"删除"/蓝色"保存造型"按钮、顶部"初始/发型/装饰"三 tab 的美容室 UI，
要求用 Photoshop 保持 083 原生风格绘制缺失素材。

### 关键证据（已实查）
- `ui-photoshop.md §6`（:152-188）有 v083 通用原生绘制语言：1x 像素硬边、木框/羊皮纸/深蓝标题条、
  配色表、反 AI 禁项、滚动条分件——"通用颜色复原"有完整文档依据。
- **Photoshop MCP 已打通**：本会话通过 npx stdio 直连 `@alisaitteke/photoshop-mcp` v1.7.38，
  `photoshop_ping` = "Successfully connected to Photoshop"，128 个工具可用
  （generate_image/place_image/execute_script/export_as/get_preview 等）。脚本：`_xy_test_temp/beauty-ps-probe-20261211/ps_call.js`。
- **文档包无此 UI**：BeautySalonv83 源码 `kMaxSlots=6`、半身头像、`m_anHair[6]`、无滚动条；
  两包 README 无"15槽/全身/5列/装饰"任何描述 → 方案 A 是文档包之外的**全新设计**。

## 2. 业务流程（现状 → 目标）
现状：3 部位（发型/脸型/皮肤）× 6 槽，半身头像，单 opcode 0x174，DB `beautystorage(slot 0..5)`。
目标（按用户截图，待确认细节）：见 §5 待决项。初步：5 列网格 + 滚动条 + 全身预览 + 三 tab
（初始/发型/装饰）+ 每槽 应用/保存/删除。

## 3. 修改点（预估，按待决项结果调整）
### 服务端（BeiDou-Server_s9）
- `BeautyHandler.java`: `SLOT_COUNT` 6→N（N 待定，见 §5）；校验 `slot<unlocked` 同步放宽。
- `PacketCreator.beautyData`: hair/face/skin 数组 6→N；DATA 包字段数变化（客户端必须同步）。
- `BeautyStorage.java` / `V1.11.24__beauty_salon.sql`: slot 范围、唯一键不变（slot+slottype）。
- `UseCashItemHandler`: 5920000 解锁上限 N。

### 客户端（MapleStory-Client）
- `BeautyState.{h,cpp}`: 数组 6→N。
- `CommonHandlers.cpp::BeautyResultHandler`: 解析数组 6→N（available 校验 43→N 相关字节）。
- `BeautyPackets.h`: 发包不变（slot byte，可容纳 N≤255）。
- `UIBeautySalon.{h,cpp}`: 网格 3列×2行 → 5列×ceil(N/5) + 滚动条；avatar 全身展示；
  按钮三态配色（粉/蓝/红）；tab 文案与节点；坐标体系重写，走 Layout Contract。
- 新增 PS 绘制素材：背景/标题条/三 tab 各态/槽位底/滚动条上中下滑块/三类按钮各态；
  入库走 orange-wz + 密钥门禁，落 `docs/features/beauty-salon/ui/<组件>/vN/`。

### 协议
- opcode 0x174 保持；DATA 载荷长度随 N 变；`writeByte` 计数上限 255（N≤255 安全）。

## 4. 依赖与顺序
用户拍板 §5 待决项 → 定稿本文档 → 建执行台账 → ①服务端+协议扩容 ②客户端状态/解析 ③PS 出图 ④UI 重写 ⑤orange-wz 入库 ⑥全量构建 + probe ⑦真机点测（用户）。

## 5. 待用户拍板（实质分歧，不定无法开工）
1. **槽位语义**：15 是"总容量"还是"一屏可见、可滚动更多"？滚动条是否意味着 >15 槽？总容量定多少（15/30/…）？
2. **tab 语义**：截图是"初始/发型/装饰"三 tab，与文档"发型/脸型/皮肤"三部位完全不同。
   是改三部位为这三 tab，还是三 tab 各自仍是发型/脸型/皮肤只是换文案？每个 tab 的数据存什么？
3. **全身像预览**：全身像需要完整 AvatarLook（含装备/动作），当前半身预览是 CharLook；全身数据源与动作（站立/表情）如何定？
4. **解锁道具 5920000**：15 槽的解锁节奏（每个道具+1 槽，上限改为 N？）是否沿用文档语义。
5. **样式裁决**：按用户截图"跟图"还是"083 原生"（§2 规范默认原生；用户已说"保持原生风格"→倾向原生，但截图粉/蓝按钮偏现代，需确认）。

## 6. 验证门禁
- 服务端 mvn 编译过；客户端全量 Rebuild EXITCODE=0。
- PS 出图按 §13/§15 验收：多状态齐全、PSD 分层、Layout Contract L1-L5 PASS。
- orange-wz verify + 本端 resource-probe。
- 真机未点测如实声明；live SHA 未核对不声称已部署。

## 7. 风险与回滚
- 大改：协议 DATA 结构变化需两端同步，否则解析错位；DB slot 扩容需迁移脚本。
- 回滚：各功能分支独立提交，按文件回滚。

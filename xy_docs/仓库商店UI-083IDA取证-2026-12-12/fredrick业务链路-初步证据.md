# Fredrick 业务链路初步证据（2026-12-18，待子代理 IDA 补全）

## 服务端（s9 BeiDou-Server_s9，已确认）
- `PacketCreator.java:5768-5788 getFredrick(Character chr)`：**无条件发 0x23**（npcId/wpId/skip5/meso/byte0/count=items.size()/items/skip3）。
  - 即使 items.size()==0 也发包 → 空态判断在客户端。
- `FredrickProcessor.java:67-93 canRetrieveFromFredrick`：返回 0x00=可领取 / 0x1F meso overflow / 0x20 unique conflict / 0x21 need meso / 0x22 inventory full —— 这些是"领取结果"码，通过 fredrickMessage 下发。

## 本端客户端（已确认缺口）
- `FredrickHandlers.cpp:71-104 handle mode 0x23`：**无条件 ensure_ui() 开窗**（`:97-98`），不看 count。→ 用户指出"没有取回商品不该开窗"的根因。
- `FredrickHandlers.cpp:139+ FredrickMessageHandler`：0x1E retrieval/0x1F overflow/0x20 unique/0x21 need meso/0x22 inv full（tip 文本）；0x1E 时 clear_and_close。
- 本端存在**多处重复 Fredrick 开窗入口**：`WaveAShellHandlers.cpp:1503(case 0x18)`、`:2395-2455`（多处 emplace UIStoreBank）——需核对是否与 FredrickHandler 冲突。
- `ensure_ui()`(:63-69) 只 emplace/makeactive，无"有物/无物"分支。

## 子代理待答（fredrick-biz 进行中）
1. 083 双击 NPC 9030100 → 对话提示 vs 直接开窗 vs 空态走对话？
2. 083 OnPacket 收到 0x23 且 count==0 时走哪条分支？
3. 083 CStoreBankDlg 是否画角色立绘（CharLook）？
4. 083 金币数字在白色矩形框内的精确坐标？

## 真机截图（用户提供，当前端）
- `XiaoYe_2026-12-18_14-23-11.png`：NPC 商店银行家头顶有 "???" 对话、StoreBank 窗口打开、mesos 框、金币条、列表空。→ 佐证"双击先对话/空态开窗行为存疑"。

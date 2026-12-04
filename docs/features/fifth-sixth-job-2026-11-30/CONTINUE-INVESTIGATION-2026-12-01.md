# "继续"三项调查结论（2026-12-01 21:00）

> 用户"继续"收尾上一轮3个未闭环项。两路READ-ONLY调查，源码+转储+orange-wz证据，**真机未验**。

## 1. 0xc0000374 堆损坏崩溃 — 证据化交接（不臆造）
- 5个真实转储(CrashDumps/)用 cdb !analyze -v 全解析：栈一致 `RtlFreeHeap+0x67a`(发现点) → SDL3内部free → MapleStory+0x362cf4。
- 0x112fc5 是 ntdll.dll 偏移=统一heap-corruption上报入口，非业务地址；dumpbin exe该偏移无意义。
- 崩在"释放时发现堆已损坏"，破坏发生在更早/别的线程；PDB已被后续构建覆盖(signature全不匹配)，栈底一层模糊地址近似 UIWorldSelect::update+0x54(仅线索非定论)。
- **明确排除**：Tab6.img(20:36)晚于全部崩溃(末次20:25:53)；20:20那次已稳定运行1023秒(17分钟)——非启动即崩、与新导入IMG无因果；18点批次早于所有新导入IMG。跨key StatusBar3教训未见复现。
- 嫌疑指向运行时UAF/越界累积，UICashShop.cpp:128 CSTab["Tab"][i+1] 可疑(未证实)。
- 下一步：WER已配DumpType=2全转储，复现前开PageHeap/Application Verifier可抓真正破坏者。当前不臆造具体行号。

## 2. 5转黑屏 — 翻案+确定性修复
- **推翻上轮异常帧尺寸假说**：live 40001.img 842个DXT5帧全健康，400011004 hit/0七帧120×120~308×264，无>2048/0尺寸、origin正常、z=0盖不住UI。
- **真正机制**：400011004无summon子树(仅400011001有)，走hit/0分支(Skill.cpp:68-74)；黑屏最可能=DXT5解码语义层——842帧全标unsupported_v083，本端后加WzRuntime解码，若squish输出全黑/全透明(alpha255)即黑方块。
- **兜底节点错**：SkillUseEffect.cpp:144-153 注释"优先SkillUse"与事实冲突——orange-wz实证 BasicEff.img/SkillUse不存在、Teleport/Flying存在；fallback实际落到Teleport(有效)。
- 修复见 vskill-blackout-fix（全帧校验+兜底锁定Teleport+全黑帧检测+日志）。

## 3. 美容院 — 不改方案
- 197有原生BeautySaloon但不兼容(quest10槽+卡券+opcode32766 vs 当前DB6槽+道具5920000+0x174)，192/282客户端无原生美容院UI。
- 当前UIBeautySalon已按文档契约完整实现(397×370/121×153/3tab×6槽原生sprite)；截图"120×120"是文档要求新增的avatar预览尺寸标识，非UI缺陷。
- 唯一待真机确认：avatar预览实际渲染尺寸是否与"120×120"标识一致。移植197>5人日且推翻现有，收益低。

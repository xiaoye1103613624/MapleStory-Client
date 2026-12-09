# 二次dump结论（2026-12-07）· 滚动闪退 vs 退出崩溃的矛盾

## 抓取情况
- 第二次mini dump(14MB)抓到，异常码同为 0xC0000374(heap_failure_block_not_busy)，版本501d57b4(止血版，过场动画已关)。
- cdb+PDB栈与第一次**完全一致**：
  RtlFreeHeap → SDL3!SDL_wcstol+0x1699ec(假符号,SDL内部free) → **ms::Window::~Window+0x34** → execute_onexit_table → common_exit → __scrt_common_main_seh

## 决定性结论
1. 两次崩溃栈完全相同，都在 `Window::~Window` 静态析构，与滚动操作**无关**、与过场动画**无关**（止血版关了过场仍崩）。
2. 这是 `SDL_DestroyWindow`/`SDL_GL_DestroyContext`/`SDL_Quit`(IO/Window.cpp:437-445) 释放一个被写坏堆块——heap corruption 的**检测点**在退出析构，**首次写坏堆的位置未知**（静态无法定位）。
3. SDL_Quit 从 c7d8bef8 接入SDL3.4后从未改过——该退出崩溃可能长期存在，非最近引入。

## 与用户描述的矛盾（必须澄清，不臆造）
- 用户坚持"滚动过程中客户端直接没了，是滚动时直接闪退"。
- 但两次dump都证明：滚动时**没有未处理异常**；崩在退出析构。
- 可能解释：
  - A 滚动导致客户端异常退出(如内部错误触发exit)→退出析构时被堆损坏检测→崩(用户感知为"滚动时没了")。
  - B 堆早被写坏，滚动只是用户当时操作，退出时才暴露。
  - C 滚动时有另一种崩溃(进程被kill/OOM/直接ExitProcess)——procdump抓未处理异常抓不到，这种需要用 -t(终止监控)或用ExitProcess hook才能抓。
- 不臆断是哪种——需要用户确认细节+针对性抓。

## 关键的确定事实
- 退出堆损坏(double-free)是实锤存在的bug，两次复现，需要修。
- 但修它可能不解决"滚动时没了"——若那是另一种崩溃(终止型)。

## 候选修复(未实施，需用户拍板)
1. **低风险**：Window::~Window 去掉 SDL_Quit()（进程退出OS自动回收SDL资源，避免静态析构期SDL内部堆操作崩溃）。可回滚，验证：退出是否还崩。
2. **根治**：查heap corruption首次写坏点——需页堆(gflags需管理员，本会话无权限)或Application Verifier。
3. 针对"滚动终止型崩溃"：procdump加 -t 抓进程终止/ExitProcess，或临时在代码里给ExitProcess加日志定位是谁触发退出。

## 真机未验
两次dump是真实崩溃；但"滚动时没了"的确切机制未定。用户需确认：滚动时客户端是"闪一下直接消失"还是"先卡/白/黑再消失"——决定是终止型还是异常型。

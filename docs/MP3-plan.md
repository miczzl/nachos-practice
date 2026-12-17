# MP3 CPU 排程實作計畫

沿用 MP2 的多程式啟動流程，把單一 FIFO ready list 換成三層排程。依序完成下列步驟，每一步驗證通過後再勾選。排程規則和 demo 的 log 格式以 [MP3 規格](https://ocw.nthu.edu.tw/upload/141/1852/CS342301_MP3spec.pdf) 為準。

## 1. 初始化 thread 的排程資料

- [ ] 在 [`thread.h`](../nachos-4.0/code/threads/thread.h) 和 [`thread.cc`](../nachos-4.0/code/threads/thread.cc) 加入唯一的 thread ID 和 priority，預設 priority 為 `0`。在後續步驟加入 ready 等待時間、執行起點、CPU burst 累計量和預估值。
- [ ] 保留 `stackTop` 和 `machineState` 在 `Thread` 開頭的順序。組合語言的 context switch 依賴這兩個欄位的位置。
- [ ] 驗證多個新建 thread 各有不同的 ID，且未指定 priority 時都得到 `0`。

## 2. 接上 `-ep` 啟動參數

- [ ] 在 [`userkernel.h`](../nachos-4.0/code/userprog/userkernel.h) 和 [`userkernel.cc`](../nachos-4.0/code/userprog/userkernel.cc) 讓 `userPrograms` 每筆同時存檔名和初始 priority。`-e program` 使用 `0`，`-ep program priority` 接受 `0` 到 `149` 的整數。
- [ ] 在 `UserProgKernel::Run()` 建立 thread 時設定 priority，然後再呼叫 `Fork()`。使用同一份程式清單，讓 `SelfTest()` 辨識批次啟動並跳過互動測試。
- [ ] 驗證 `-e` 與 `-ep` 能在同一個指令使用，且缺參數、非整數和超出範圍的 priority 會被拒絕。

## 3. 分成 L1、L2 和 L3

- [ ] 在 [`scheduler.h`](../nachos-4.0/code/threads/scheduler.h) 和 [`scheduler.cc`](../nachos-4.0/code/threads/scheduler.cc) 建立三份 ready queue。`ReadyToRun()` 依 priority 分流，並記下開始等待的 tick。`FindNextToRun()` 依 L1、L2、L3 的順序選第一個有 ready thread 的層。
- [ ] L1 收 `100` 到 `149`，依預估 CPU burst 由短到長排。L2 收 `50` 到 `99`，依 priority 由大到小排。L3 收 `0` 到 `49`，以 FIFO 排隊。L1 和 L2 可沿用 [`SortedList`](../nachos-4.0/code/lib/list.h)。
- [ ] 用混合 priority 驗證跨層選取順序。再分別驗證 L2 先選較高 priority，以及 L1 先選較短的預估 burst。可先用固定測試資料驗證 L1 排序。

## 4. 計算執行時間，接上 L3 quantum 和 L1 預估

- [ ] 在 `Scheduler::Run()` 的切換路徑用 `totalTicks` 結算前一個 thread 的執行時間，並記下下一個 thread 的執行起點。
- [ ] 在 [`alarm.cc`](../nachos-4.0/code/threads/alarm.cc) 依排程規則決定何時呼叫 `YieldOnReturn()`。L3 每次的 quantum 為 `100` ticks，用完且仍可執行時回到 L3 尾端。目前 [`stats.h`](../nachos-4.0/code/machine/stats.h) 的 `TimerTicks` 也是 `100`，但 timer 的觸發時點與 thread 的執行起點可能不同。驗證兩者錯開時的輪替時間。
- [ ] 檢查 `Thread::Yield()` 的切換順序。目前它先取下一個 thread，再把自己入隊。讓是否切換的判斷符合各層政策，並保留 [`interrupt.cc`](../nachos-4.0/code/machine/interrupt.cc) 既有的延後切換流程。
- [ ] 累計同一個 CPU burst 的各段執行時間。在 `Thread::Sleep()` 等實際阻塞路徑結算 burst，用 `新預估 = 0.5 × 實際 burst + 0.5 × 舊預估` 更新 L1 的排序依據。Timer 搶占時保留累計值。
- [ ] 驗證兩個 L3 thread 能輪替，以及 L1 能依更新後的預估值選擇下一個 thread。在報告記下規格未定義的初始 burst 預估、同分排序和搶占政策。

## 5. 加上 aging

- [ ] 在 `scheduler.cc` 實作 aging，由 `Alarm::CallBack()` 觸發檢查。只計算 thread 處於 `READY` 的時間。每滿 `1500` ticks 加 `10`，上限為 `149`，並保留尚未滿一輪的等待時間。
- [ ] Priority 跨過 `50` 或 `100` 時搬到新層。留在 L2 時依新 priority 重新插入。搬移時保留 aging 的計時進度。
- [ ] 從 log 驗證 `40 → 50` 由 L3 升到 L2，`90 → 100` 由 L2 升到 L1，以及 `60 → 70` 在 L2 重新排序。

## 6. 用 MP3 log 驗證排程

- [ ] 隨各步驟加入規格要求的 log。由 Scheduler 記錄入隊、出隊和 context switch，由統一的 priority 更新路徑記錄舊值與新值。使用規格第 2 頁的輸出格式。
- [ ] 在 [`code/test`](../nachos-4.0/code/test/README.md) 加入測試程式。在 `nachos-dev` 容器裡用 `make foo.noff` 編譯，再從 `code/userprog` 啟動 NachOS。觀察多程式排程時，用 `Exit()` 結束個別程式。
- [ ] 準備 L1、L2、L3 和 aging 各一個 demo 案例，確認只憑規定的 log 就能判斷結果。沿用 [`test_mp2.py`](../scripts/test_mp2.py) 的執行方式，並跑原有 MP2 測試確認多程式執行仍正常。

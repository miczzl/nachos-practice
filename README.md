# NachOS Practice

用 NachOS 4.0 練習作業系統。從 MP1 的 system call 開始，接著做 MP2 的多程式執行，最後在 MP3 實作三層 CPU 排程。

| 階段 | 實作內容 | 從哪裡開始看 |
| --- | --- | --- |
| MP1 · System calls | 實作 `PrintInt`、`Open`、`Read`、`Write` 和 `Close`，練習從模擬的 MIPS user program 進入 kernel，並在兩者之間傳遞資料。 | [System call dispatch](nachos-4.0/code/userprog/exception.cc)、[user-program 測試](nachos-4.0/code/test/README.md) |
| MP2 · Multiprogramming | 一次啟動多個 NOFF 程式。每個程式有自己的 thread、address space 和 page table，結束時歸還實體 frames。 | [MP2 筆記](docs/MP2.md)、[回歸測試](scripts/test_mp2.py) |
| MP3 · CPU scheduling | 用 `-ep <program> <priority>` 指定初始 priority。L1 選預估 CPU burst 最短的 thread，L2 選 priority 較高的 thread，L3 用 100 ticks 的 round-robin。Ready thread 每等滿 1500 ticks，priority 增加 10，上限為 149。 | [MP3 實作計畫](docs/MP3-plan.md)、[排程器](nachos-4.0/code/threads/scheduler.cc)、[四組 demo](nachos-4.0/code/test/README.md#run-the-mp3-scheduling-demos) |

## 啟動開發環境

從專案根目錄執行。NachOS 和 repo 內附的 MIPS cross-compiler 使用 x86 Linux 環境，因此在 Apple Silicon 上也指定 `linux/amd64`。第一次建立容器時執行以下指令。

```sh
docker build --platform linux/amd64 -f dockerfile -t nachos-dev .
docker run -d --platform linux/amd64 --name nachos-dev \
  --mount "type=bind,source=$PWD,target=/workspace" \
  nachos-dev sleep infinity
```

如果 `nachos-dev` 已建立但目前停止，執行 `docker start nachos-dev`。

## 重跑 MP1 到 MP3

從專案根目錄編譯並執行 MP1 的 `PrintInt` 測試。預期依序看到 `0`、`123` 和 `-123`。

```sh
docker exec -w /workspace/nachos-4.0/code/test nachos-dev make printint.noff
docker exec -w /workspace/nachos-4.0/code/userprog nachos-dev make nachos
docker exec -w /workspace/nachos-4.0/code/userprog nachos-dev \
  ./nachos -e ../test/printint.noff 2> /tmp/nachos-mp1-events.log
```

把 `printint.noff` 換成 `open.noff`、`read.noff`、`write.noff` 或 `close.noff`，可以分別測試檔案 I/O。`read.noff` 最後會讀取一個 console 字元，手動執行時在 `docker exec` 加上 `-it` 並輸入一個字元。

MP2 和 MP3 可用主機上的 Python 3.8 以上版本重跑。

```sh
python3 scripts/test_mp2.py
python3 scripts/test_mp3.py
```

MP3 腳本會印出每組 NachOS 指令和用來判讀結果的排程 log。要保存完整紀錄，在容器內重跑印出的指令並加上 `2> /tmp/mp3-events.log`。排程 log 走 stderr，user program 的輸出走 stdout。

#!/usr/bin/env python3
"""Run the four MP3 scheduling demos in the existing Docker container."""

import re
import shlex
import subprocess
import sys


CONTAINER = sys.argv[1] if len(sys.argv) > 1 else "nachos-dev"
CODE = "/workspace/nachos-4.0/code"
# 括號捕捉稍後要讀的資料。SELECTED 抓 thread ID，REPLACED 抓執行時間。
# REPLACED 裡的 {} 由 .format(thread_id) 填入，讓我們只找指定的 thread。
SELECTED = r"Tick \d+: Thread (\d+) is now selected for execution"
REPLACED = r"Tick \d+: Thread {} is replaced, and it has executed (\d+) ticks"


def command(directory, *args):
    # 在容器內執行指令，分開收集程式輸出和排程 log。
    result = subprocess.run(
        ["docker", "exec", "-w", f"{CODE}/{directory}", CONTAINER, *args],
        capture_output=True,
        text=True,
        timeout=30,
    )
    if result.returncode:
        raise AssertionError((result.stdout + result.stderr)[-6000:])
    return result


def demo(label, *programs):
    # 每個 (程式名, priority) 會變成一組 -ep 參數。
    args = ["./nachos"]
    for name, priority in programs:
        args.extend(["-ep", f"../test/{name}.noff", str(priority)])
    print(f"\n{label}\n{shlex.join(args)}")
    run = command("userprog", *args)
    assert "Machine halting!" in run.stdout, run.stdout
    assert "Not enough free physical frames" not in run.stdout + run.stderr
    events = run.stderr.splitlines()
    assert events, "No scheduling events"
    return events


def first_event(events, pattern):
    # 輸入是一份 log 行清單和一個正則。fullmatch 要求整行符合。
    # 找到就回傳 (清單中的位置, Match 物件)。位置從 0 開始。
    # 例如 SELECTED 匹配到 Thread 2 時，match[1] 等於 match.group(1)，結果是 "2"。
    # 傳入 events 的切片時，回傳的位置從該切片的第一行起算。
    for index, line in enumerate(events):
        match = re.fullmatch(pattern, line)
        if match:
            return index, match
    raise AssertionError(f"Missing event matching {pattern}")


def main():
    # 先編譯 NachOS 和四組測試會用到的 user programs。
    command("userprog", "make", "nachos")
    command("test", "make", "mp2_a.noff", "mp2_b.noff", "mp3_sjf_long.noff",
            "mp3_sjf_short.noff", "mp3_sjf_hold.noff")

    # L1：Thread 1 和 2 先各跑一段，再因 I/O 阻塞。Thread 3 先接手 CPU。
    events = demo("L1: shortest estimated burst", ("mp3_sjf_long", 110),
                  ("mp3_sjf_short", 110), ("mp3_sjf_hold", 110))
    long_stop, long_burst = first_event(events, REPLACED.format(1))
    short_stop, short_burst = first_event(events, REPLACED.format(2))
    while_both_wait = events[short_stop + 1:]
    # 從 Thread 2 停下後開始找。這裡只需要入隊行的位置，所以用 _ 忽略 Match。
    long_ready, _ = first_event(while_both_wait, r"Tick \d+: Thread 1 is inserted into queue L1")
    short_ready, _ = first_event(while_both_wait, r"Tick \d+: Thread 2 is inserted into queue L1")
    resume, selected = first_event(while_both_wait, SELECTED)
    # 兩者初始預估都為 0，第一段 burst 較短的 Thread 2 會得到較短的預估。
    # 確認 Thread 1 先回到 L1，但兩個都回來後，下一次選到的是 Thread 2。
    assert long_stop < short_stop and int(short_burst[1]) < int(long_burst[1])
    assert long_ready < short_ready < resume and selected[1] == "2", events
    print(events[long_stop], events[short_stop],
          while_both_wait[long_ready], while_both_wait[short_ready],
          while_both_wait[resume], sep="\n")

    # L2：B 較晚入隊，但 priority 90 比 A 的 60 高，所以應先選 Thread 2。
    events = demo("L2: higher priority first", ("mp2_a", 60), ("mp2_b", 90))
    index, selected = first_event(events, SELECTED)
    assert selected[1] == "2", events[:8]
    print(events[index])

    # L3：相同 priority 時 A 先跑。第二次選人應選 B，並記錄 A 跑了 100 ticks。
    events = demo("L3: 100-tick rotation", ("mp2_a", 40), ("mp2_b", 40))
    first, selected = first_event(events, SELECTED)
    second, next_selected = first_event(events[first + 1:], SELECTED)
    # second 是切片裡的位置。加回切片的起點，才是原始 events 的位置。
    index = first + 1 + second
    assert selected[1] == "1" and next_selected[1] == "2", events[:12]
    assert events[index + 1] == (
        f"{events[index].split(':', 1)[0]}: Thread 1 is replaced, and it has executed 100 ticks"
    )
    print(events[first], events[index], events[index + 1], sep="\n")

    # Aging：B 等待 CPU 時會升級。跨層的三筆 log 必須是同一 tick 的出隊、改值、入隊。
    events = demo("Aging: L3 to L2 to L1", ("mp2_a", 110), ("mp2_b", 40))
    for old, new, old_level in [(40, 50, 3), (90, 100, 2)]:
        index, match = first_event(events, fr"(Tick \d+): Thread 2 changes its priority from {old} to {new}")
        assert events[index - 1] == f"{match[1]}: Thread 2 is removed from queue L{old_level}"
        assert events[index + 1] == f"{match[1]}: Thread 2 is inserted into queue L{old_level - 1}"
        print(*events[index - 1:index + 2], sep="\n")
    print("\nPASS: all four MP3 demos")


if __name__ == "__main__":
    main()

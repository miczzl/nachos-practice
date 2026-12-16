#!/usr/bin/env python3
"""Run the four MP3 scheduling demos in the existing Docker container."""

import re
import shlex
import subprocess
import sys


CONTAINER = sys.argv[1] if len(sys.argv) > 1 else "nachos-dev"
CODE = "/workspace/nachos-4.0/code"
SELECTED = r"Tick \d+: Thread (\d+) is now selected for execution"
REPLACED = r"Tick \d+: Thread {} is replaced, and it has executed (\d+) ticks"


def command(directory, *args):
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
    for index, line in enumerate(events):
        match = re.fullmatch(pattern, line)
        if match:
            return index, match
    raise AssertionError(f"Missing event matching {pattern}")


def main():
    command("userprog", "make", "nachos")
    command("test", "make", "mp2_a.noff", "mp2_b.noff", "mp3_sjf_long.noff",
            "mp3_sjf_short.noff", "mp3_sjf_hold.noff")

    events = demo("L1: shortest estimated burst", ("mp3_sjf_long", 110),
                  ("mp3_sjf_short", 110), ("mp3_sjf_hold", 110))
    long_stop, long_burst = first_event(events, REPLACED.format(1))
    short_stop, short_burst = first_event(events, REPLACED.format(2))
    while_both_wait = events[short_stop + 1:]
    long_ready, _ = first_event(while_both_wait, r"Tick \d+: Thread 1 is inserted into queue L1")
    short_ready, _ = first_event(while_both_wait, r"Tick \d+: Thread 2 is inserted into queue L1")
    resume, selected = first_event(while_both_wait, SELECTED)
    assert long_stop < short_stop and int(short_burst[1]) < int(long_burst[1])
    assert long_ready < short_ready < resume and selected[1] == "2", events
    print(events[long_stop], events[short_stop],
          while_both_wait[long_ready], while_both_wait[short_ready],
          while_both_wait[resume], sep="\n")

    events = demo("L2: higher priority first", ("mp2_a", 60), ("mp2_b", 90))
    index, selected = first_event(events, SELECTED)
    assert selected[1] == "2", events[:8]
    print(events[index])

    events = demo("L3: 100-tick rotation", ("mp2_a", 40), ("mp2_b", 40))
    first, selected = first_event(events, SELECTED)
    second, next_selected = first_event(events[first + 1:], SELECTED)
    index = first + 1 + second
    assert selected[1] == "1" and next_selected[1] == "2", events[:12]
    assert events[index + 1] == (
        f"{events[index].split(':', 1)[0]}: Thread 1 is replaced, and it has executed 100 ticks"
    )
    print(events[first], events[index], events[index + 1], sep="\n")

    events = demo("Aging: L3 to L2 to L1", ("mp2_a", 110), ("mp2_b", 40))
    for old, new, old_level in [(40, 50, 3), (90, 100, 2)]:
        index, match = first_event(events, fr"(Tick \d+): Thread 2 changes its priority from {old} to {new}")
        assert events[index - 1] == f"{match[1]}: Thread 2 is removed from queue L{old_level}"
        assert events[index + 1] == f"{match[1]}: Thread 2 is inserted into queue L{old_level - 1}"
        print(*events[index - 1:index + 2], sep="\n")
    print("\nPASS: all four MP3 demos")


if __name__ == "__main__":
    main()

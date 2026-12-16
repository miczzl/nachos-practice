# Running user-program tests

Use the `nachos-dev` container. The MIPS compiler is bundled at the project
root, and `make` uses it automatically for programs in this directory.

For a new `foo.c` that includes `syscall.h`:

```sh
cd /workspace/nachos-4.0/code/test
make foo.noff

cd ../userprog
make
./nachos -e ../test/foo.noff
```

For the current `PrintInt` test, replace `foo` with `printint`. The first
build also builds `../bin/coff2noff`. Each `-e` selects another user program;
all selected programs get their own NachOS thread and address space.
Specifying a program with `-e` or `-ep` skips the interactive console self-test.
With no program arguments, NachOS runs the interactive self-tests before
starting `../test/halt`.

Use `Exit(status)` or return from `main()` to end one program and release its
frames. `Halt()` stops the whole simulated machine, including other programs.
Test outputs (`*.o`, `*.coff`, and `*.noff`) are ignored by Git.

For the MP2 tests, trace, and implementation notes, see
[the MP2 report](../../../docs/MP2.md).

## Run the MP3 scheduling demos

With the `nachos-dev` container running, run these commands from the repository
root on the host. The [MP3 demo script](../../../scripts/test_mp3.py) builds
Nachos and the test programs, then prints the command and relevant log lines
for each case. The second command runs the MP2 regression tests.

```sh
python3 scripts/test_mp3.py
python3 scripts/test_mp2.py
```

| Case | Test programs and priorities | What to check in the event log |
| --- | --- | --- |
| L1 SJF | [`mp3_sjf_long`](mp3_sjf_long.c), [`mp3_sjf_short`](mp3_sjf_short.c), and [`mp3_sjf_hold`](mp3_sjf_hold.S), all at `110` | Threads 1 and 2 block after different CPU bursts. While thread 3 runs, thread 1 returns to L1 first. After thread 3 exits, the scheduler selects thread 2, which has the shorter estimated burst. |
| L2 priority | [`mp2_a`](mp2_a.c) at `60`, then [`mp2_b`](mp2_b.c) at `90` | Thread 1 enters L2 first. Thread 2 is the first thread selected. |
| L3 round robin | `mp2_a` and `mp2_b`, both at `40` | Thread 1 runs first. At the first rotation, thread 2 takes over and the replacement event shows that thread 1 ran for `100` ticks. |
| Aging | `mp2_a` at `110`, then `mp2_b` at `40` | For thread 2, `40 → 50` moves it from L3 to L2, and `90 → 100` moves it from L2 to L1. Each move logs removal, the priority change, and insertion in that order at the same tick. |

To inspect a full log, copy the corresponding `./nachos` command from the
script output and run it in `/workspace/nachos-4.0/code/userprog` inside the
container. Append `2> /tmp/mp3-events.log` to save the scheduling events, then
read the file with `less /tmp/mp3-events.log`. The programs write to stdout and
the scheduling events go to stderr. The event log does not require `-d t`.

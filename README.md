# SimpleOS — (CSE 231: Operating Systems, Monsoon 2025)

A lightweight OS extension built on top of **EGOS-2000**, adding two custom
user-space shell utilities (`grep` and `wcl`) and a preemptive **Multi-Level
Feedback Queue (MLFQ)** scheduler with full per-process lifecycle statistics.

Base OS: [egos-2000](https://github.com/yhzhang0128/egos-2000/) — a 2000-line
teaching operating system for RISC-V (RV32) that runs on QEMU and FPGA boards.

---

## 1. Group Members & Contributions

| Member | Roll No. | Contributions |
|--------|----------|---------------|
| **Divanshu Jain** | 2024198 | Extended `struct process` with lifecycle + MLFQ fields; lifecycle statistics collection (creation time, CPU time, response time, interrupt count); MLFQ logic in `process.c` and its integration into `proc_yield()` in `kernel.c`; quoted-pattern parsing in `grep`. |
| **Parth Choyal** | 2024403 | Implemented `grep` and `wcl` user commands; multi-file, block-based line counting in `wcl`; per-process statistics printing in `proc_free()`; quoted-pattern parsing in `grep`. |

> The assignment was done as pair programming; the grep parsing logic was worked
> on jointly.

---

## 2. Build & Run

Follow the standard egos-2000 setup
([USAGES.md](https://github.com/yhzhang0128/egos-2000/blob/main/USAGES.md)).

```bash
# 1. Set up the working directory
export EGOS=/home/<user>/egos
cd $EGOS
git clone <this-repo>

# 2. Add the xPack RISC-V GNU toolchain to PATH
export PATH=$PATH:$EGOS/xpack-riscv-none-elf-gcc-14.2.0-3/bin

# 3. Build egos-2000 (compiles kernel + all user/system apps)
cd $EGOS/egos-2000
make

# 4. Run on the QEMU emulator
make qemu
```

When prompted for a memory-translation mechanism, choose:

```
Enter 0: page tables   <-- choose 0
```

Inside the egos-2000 shell you can then run the new commands, e.g.:

```
➜ /home/yunhao grep printf README
➜ /home/yunhao wcl README
```

All changes follow the repo conventions: kernel work stays in the **grass**
layer, user commands live in `apps/user/`, and the existing `Makefile` builds
them automatically (every `apps/user/*.c` becomes a `.elf` and is loaded into
the disk image by `tools/mkfs.c`).

---

## 3. Part 1 — Custom Shell Commands

Both utilities are written from scratch using **only** the EGOS system-call
wrappers. They use **no** standard C file APIs (`fopen`, `fread`, `fgets`) and
no Linux syscalls — all I/O goes through `dir_lookup()` and `file_read()` from
`library/syscall/servers.c`.

A key requirement was to **read the entire file**, not just the first block
(unlike `cat.c`, which only reads block 0). Both commands therefore loop over
blocks with `file_read(file_ino, block_num, buf)`, advancing `block_num` until
the end of the file is detected.

Allowed headers used:

```c
#include "app.h"
#include <string.h>
```

### 3.1 `grep` — search for a pattern in a file

**File:** `apps/user/grep.c`

```
Usage:  grep [PATTERN] [FILE]
```

**Behaviour**

1. Takes a pattern and a single filename.
2. Resolves the file's inode with `dir_lookup(workdir_ino, filename)`.
3. Reads the file block by block, reconstructing one logical line at a time.
4. For every complete line, tests `strstr(line, pattern)`; if the pattern is a
   substring, the line is printed followed by a newline.
5. If the pattern is not found anywhere, nothing is printed but the command
   still exits successfully.

**Quoted-pattern support** — patterns containing spaces can be quoted:

```
grep "hello world test" file.txt
```

The parser detects a leading `"` on `argv[1]`, then keeps concatenating
arguments (re-inserting the spaces that the shell split on) until it finds the
argument ending in the closing `"`. The filename is taken to be the argument
immediately after the closing quote.

**Design notes**

- Large fixed buffers (`buf`, `line`, `pattern`) are declared as **global**
  variables to avoid overflowing the small user stack.
- The last line of a file with no trailing `\n` is handled explicitly after the
  read loop.
- `\r` characters are stripped while building each line.

**Error handling**

- Too few arguments → usage message, returns `-1`.
- Missing closing quote / missing filename → error message, returns `-1`.
- Pattern too long for the buffer → error message, returns `-1`.
- File not found (`dir_lookup < 0`) → `"grep: <file>: No such file"`.
- `file_read` failure → reports the failing block number, returns `-1`.

### 3.2 `wcl` — count lines (like `wc -l`)

**File:** `apps/user/wcl.c`

```
Usage:  wcl [FILE1] [FILE2] ...
```

**Behaviour**

1. Accepts **one or more** filenames.
2. For each file: resolves its inode, reads it block by block, and counts the
   number of `\n` characters.
3. Prints a **single total** line count across all files, followed by a
   newline.

**Design notes**

- Reading stops when a block is entirely zero (end of file) or a `\0` byte is
  reached inside a block.
- A final line with no trailing newline is counted as one extra line
  (`has_data && !last_char`).
- A missing file is reported and **skipped** — counting continues with the
  remaining files rather than aborting.

**Error handling**

- No arguments → usage message, returns `-1`.
- File not found → `"wcl: cannot access '<file>': No such file"`, then continue.
- `file_read` failure → stop reading that file.

---

## 4. Part 2 — MLFQ Scheduler

All scheduler work is confined to the **grass** layer, as required:
`grass/process.h`, `grass/process.c`, and `grass/kernel.c`. The interrupt
mechanism itself was left untouched — EGOS raises the timer interrupt out of the
box and we only plug scheduling decisions into `proc_yield()`.

### 5.1 Process struct extensions (`grass/process.h`)

`struct process` was extended with lifecycle and MLFQ fields:

| Field | Purpose |
|-------|---------|
| `creation_time` | Time the process was allocated (for turnaround/response). |
| `first_schedule_time` | First time the process was scheduled (for response time). |
| `last_schedule_time` | Most recent dispatch time (for measuring a slice). |
| `total_cpu_time` | Accumulated time actually spent running on the CPU. |
| `interrupt_count` | Number of timer interrupts encountered by the process. |
| `has_been_scheduled` | Flag — has the process run at least once? |
| `mlfq_level` | Current MLFQ priority level (0 = highest). |
| `level_runtime` | Time accumulated at the current level. |

### 4.2 Initialisation — `proc_alloc()` (`grass/process.c`)

When a free PCB slot is found, in addition to assigning the pid and setting
`PROC_LOADING`, all lifecycle counters are zeroed and the process is placed at
**level 0** (highest priority), satisfying **Rule 3** (all processes start at
level #0).

### 4.3 MLFQ constants

```c
#define MLFQ_NLEVELS          5
#define MLFQ_RESET_PERIOD     10000000          /* ~10 seconds  */
#define MLFQ_LEVEL_RUNTIME(x) ((x + 1) * 100000)/* ~ (i+1)*100ms */
```

### 4.4 `mlfq_update_level()` — demotion (Rule 4)

After a process has run for `runtime` microseconds, that runtime is added to
`level_runtime`. Once the accumulated time at level `i` reaches its budget of
`(i+1) * 100 ms`, the process is demoted to level `i+1` and its `level_runtime`
resets to 0. Processes at level **#4** stay there (no further demotion),
satisfying **Rule 4**.

### 4.5 `mlfq_reset_level()` — priority boost (Rule 5)

Two behaviours implemented:

1. **Shell boost on keyboard input** — if `earth->tty_input_empty()` reports
   pending input, `GPID_SHELL` is reset to level 0 so the interactive shell
   stays responsive.
2. **Periodic global reset** — every `MLFQ_RESET_PERIOD` (~10 s), **all**
   processes are moved back to level 0 and their `level_runtime` cleared. A
   `static` `MLFQ_last_reset_time` tracks the last reset point.

Together these satisfy **Rule 5**.

### 4.6 `proc_free()` — lifecycle statistics

On termination, `proc_free()` prints the collected statistics for each
terminated process before freeing it:

- Turnaround time = `current_time − creation_time`
- Response time = `first_schedule_time − creation_time` (only if scheduled)
- Total CPU time (with any final running slice added in)
- Timer-interrupt count
- Final MLFQ level

Handles both a single pid and `GPID_ALL` (iterating over every user process,
`pid >= GPID_USER_START`).

### 4.7 Kernel integration (`grass/kernel.c`)

**`intr_entry()`** — on a timer interrupt, if the current process is
`PROC_RUNNING` its `interrupt_count` is incremented, then `proc_yield()` is
called to trigger preemptive rescheduling.

**`proc_yield()`** — the core scheduling routine:

1. If the current process was `PROC_RUNNING`, mark it `PROC_RUNNABLE`.
2. Measure the slice it just ran (`mtime_get() − last_schedule_time`), add it to
   `total_cpu_time`, and feed it to `mlfq_update_level()`.
3. Call `mlfq_reset_level()` (handles the shell boost + periodic reset).
4. Scan the process table and select the **runnable/ready process with the
   lowest `mlfq_level`** (i.e. highest priority) — satisfying **Rule 1**. The
   scan starts from `curr_proc_idx + 1` in round-robin order, so processes at
   the same level take turns fairly.
5. For the chosen process: record `first_schedule_time` on its first ever run
   (and set `has_been_scheduled`), always update `last_schedule_time`, switch
   the MMU, mark it `PROC_RUNNING`, and reset the timer.

### 4.8 How each MLFQ rule maps to the code

| Rule | Description | Where |
|------|-------------|-------|
| **Rule 1** | Always run the lowest level number (highest priority). | `proc_yield()` selection loop |
| **Rule 3** | All processes start at level #0. | `proc_alloc()` |
| **Rule 4** | Level #i runs `(i+1)*100 ms`, then demotes; level #4 is fixed. | `mlfq_update_level()` |
| **Rule 5** | Every ~10 s reset all to level #0; boost shell on keyboard input. | `mlfq_reset_level()` |

---

## 5. Files Added / Modified

**Added (user commands):**

- `apps/user/grep.c`
- `apps/user/wcl.c`

**Modified (grass layer scheduler):**

- `grass/process.h` — lifecycle + MLFQ fields in `struct process`.
- `grass/process.c` — `proc_alloc()`, `proc_free()`, `mlfq_update_level()`,
  `mlfq_reset_level()`.
- `grass/kernel.c` — `intr_entry()` and `proc_yield()` MLFQ scheduling.

No changes were made outside the grass layer for the scheduler, as required.

---

## 6. Assumptions & Limitations

- **Text files only** — `grep` assumes textual content (no binary), consistent
  with the spec.
- **Line length** — `grep` caps a single line at `MAX_LINE_LENGTH` (4000) bytes;
  characters beyond that on a line are dropped.
- **`grep` takes exactly one file**; `wcl` takes one or more.
- **MLFQ timing units** — level budgets and the reset period are expressed in
  `mtime` ticks; the exact wall-clock duration depends on the platform's timer
  frequency (QEMU vs. hardware), so the `~100 ms` / `~10 s` figures are
  nominal.
- **Statistics on `GPID_ALL`** — when killing all processes, statistics are
  printed only for user processes (`pid >= GPID_USER_START`), not the system
  servers.

---

## 7. Conclusion

The SimpleOS bonus assignment delivers, on top of egos-2000:

- **User-space utilities**
  - `grep` — pattern-based line printing with quoted-pattern support, reading
    the full file via EGOS system calls.
  - `wcl` — multi-file total line counting with block-based reading.
- **Kernel-space MLFQ scheduler**
  - 5-level feedback queue with per-level time budgets and demotion.
  - Periodic global priority reset and a keyboard-driven shell boost.
  - Detailed per-process lifecycle statistics: turnaround time, response time,
    total CPU time, timer-interrupt count, and final MLFQ level.

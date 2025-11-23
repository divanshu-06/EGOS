# EGOS

Bonus Assignment – OS Monsoon 2025

1. Group Member Contributions
- Member 1: Divanshu Jain (2024198)
  - Extended struct process with lifecycle and MLFQ fields.
  - Implemented lifecycle statistics collection (creation time, CPU time, response time, interrupt count).
  - Implemented MLFQ logic in process.c and integrated it into proc_yield() in kernel.c.
  - Implemented pattern parsing and quoted-pattern support in grep.


- Member 2: Parth Choyal (2024403)
- Implemented grep and wcl.
  - Implemented pattern parsing and quoted-pattern support in grep.
  - Implemented multi-file line counting in wcl with block-based reading. 
  - Implemented process statistics printing in proc_free().





\grep 

Usage:
  grep [PATTERN] [FILE]


- Accepts a pattern and a single filename.
- Supports quoted patterns containing spaces, e.g.:
  grep "hello world test" file.txt


Error handelling
- If file_read fails an error message with block number is printed

\wcl

Usage:
  wcl [FILE1] [FILE2]...


- Accepts one or more filenames.
- Counts total number of lines across all provided files and prints a single total.


MLFQ and Lifecycle

\process.h

Added fields for lifecycle tracking:



\process.c


In proc_alloc()
when a free process slot is found:
- pid is assigned and status set to PROC_LOADING.
This fulfills the rule that all new processes enter level 0.


proc_free()


On process termination (proc_free):
- For a specific pid:
  - Locate the process in proc_set.
  - Free the address space via earth->mmu_free(pid) and mark as PROC_UNUSED and prints statistics


- For GPID_ALL:
  - Iterate over all user processes free and mark unused and prints statistics




mlfq_update_level()

- Update the MLFQ level of a process after it has run for a specific runtime.


mlfq_reset_level()


Two behaviors implemented:

1. Shell priority boost on keyboard input:
   
2. Periodic global priority reset:
   - This implements the requirement that roughly every 10 seconds all processes are moved to level 0.



\kernel.c



intr_entry()
- If the current process is PROC_RUNNING, increments its interrupt count.
- Calls proc_yield() to trigger preemptive rescheduling.



proc_yield() – MLFQ Scheduling

- If the current process was RUNNING mark it RUNNABLE.
- Use mtime_get() and last_schedule_time to compute how long it just ran:
  - Add this runtime to total_cpu_time.
  - Call mlfq_update_level()
- Call mlfq_reset_level() to:
- Scan the process table:
  - Among all READY/RUNNABLE processes, select the one with the smallest mlfq_level.
- For the chosen next process:
  - Record first_schedule_time on its first run and always update last_schedule_time.
  - Mark it PROC_RUNNING and reset the timer.



5. Repository Link

GitHub repository URL:
https://github.com/divanshu-06/EGOS




6. Conclusion

The SimpleOS implementation includes:

- User-space utilities:
  - grep: pattern based line printing.
  - wcl: multi-file total line counting.
- Kernel-space MLFQ scheduler:
  - 5-level MLFQ.
  - Periodic global priority reset and shell priority boost.
  - Detailed lifecycle statistics:
    - Turnaround time
    - Response time
    - Total CPU time
    - Timer interrupts
    - Final MLFQ level

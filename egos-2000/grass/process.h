#pragma once

#include "egos.h"
#include "syscall.h"

enum proc_status {
    PROC_UNUSED,
    PROC_LOADING,
    PROC_READY,
    PROC_RUNNING,
    PROC_RUNNABLE,
    PROC_PENDING_SYSCALL
};

#define MAX_NPROCESS        16
#define SAVED_REGISTER_NUM  32
#define SAVED_REGISTER_SIZE SAVED_REGISTER_NUM * 4
#define SAVED_REGISTER_ADDR (void*)(EGOS_STACK_TOP - SAVED_REGISTER_SIZE)
#define MLFQ_NLEVELS        5

struct process {
    int pid;
    struct syscall syscall;
    enum proc_status status;
    uint mepc, saved_registers[SAVED_REGISTER_NUM];
    
    /* Student's code goes here (Preemptive Scheduler | System Call). */
    
    /* Add new fields for lifecycle statistics, MLFQ or process sleep. */
    
  
    ulonglong creation_time;      
    ulonglong last_schedule_time;
    ulonglong total_cpu_time;
    uint interrupt_count;         
    int has_been_scheduled;       //Flag to check if scheduled at least once
    ulonglong first_schedule_time; //Time when first scheduled(for response time)

    // MLFQ fields 
    int mlfq_level;              
    ulonglong level_runtime;      //Time spent at current level
    
    /* Student's code ends here. */
};

ulonglong mtime_get();

int proc_alloc();
void proc_free(int);
void proc_set_ready(int);
void proc_set_running(int);
void proc_set_runnable(int);
void proc_set_pending(int);

void mlfq_reset_level();
void mlfq_update_level(struct process* p, ulonglong runtime);
void proc_sleep(int pid, uint usec);
void proc_coresinfo();

extern uint core_to_proc_idx[NCORES];

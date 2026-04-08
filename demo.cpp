#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "vortex.h"
#include "vortex_internal.h"
#include <pthread.h>
#include <atomic>

std::atomic<int> completed_threads(0);

// Thread-safe Event Log for Telemetry
#define LOG_LINES 8
char event_log[LOG_LINES][128];
int log_head = 0;
vortex_spinlock_t ui_lock;

void push_log(const char* msg) {
    vortex_spinlock_lock(&ui_lock);
    strncpy(event_log[log_head], msg, 127);
    log_head = (log_head + 1) % LOG_LINES;
    vortex_spinlock_unlock(&ui_lock);
}

void* workload_sim(void* arg) {
    int id = *(int*)arg;
    int last_core = current_worker->id;
    
    // Announce creation
    char buf[128];
    sprintf(buf, "[\033[1;32mSPAWN\033[0m] Thread %03d spawned on Core %d", id, last_core);
    push_log(buf);
    
    for (int i = 0; i < 20; i++) {
        // Burn CPU cycles 
        for (volatile int j = 0; j < 10000000; j++) {} 
        
        // Detect Work Stealing!
        if (current_worker->id != last_core) {
            sprintf(buf, "[\033[1;31mSTEAL\033[0m] Thread %03d stolen by Core %d (from Core %d)", id, current_worker->id, last_core);
            push_log(buf);
            last_core = current_worker->id;
        }
        
        vortex_yield(); 
    }
    
    completed_threads.fetch_add(1, std::memory_order_relaxed);
    sprintf(buf, "[\033[1;34mEXIT\033[0m] Thread %03d finished execution", id);
    push_log(buf);
    return nullptr;
}

void* ui_thread(void* arg) {
    (void)arg;
    printf("\033[2J"); // Clear screen once at start
    
    while (completed_threads.load(std::memory_order_relaxed) < 200) {
        printf("\033[H"); // Move cursor to top (prevents flickering/black lines)
        
        printf("\033[1;36m========================================================\033[0m\n");
        printf("\033[1;33m [VORTEX-RT] REAL-TIME M:N WORK-STEALING TELEMETRY\033[0m\n");
        printf("\033[1;36m========================================================\033[0m\n\n");
        
        for (int i = 0; i < NUM_WORKERS; i++) {
            vortex_spinlock_lock(&workers[i].queue_lock);
            
            int q_size = 0;
            TCB *curr = workers[i].local_queue_head;
            while(curr) {
                q_size++;
                curr = curr->next;
            }
            
            printf("[\033[1;35mCore %d\033[0m] Local Queue Size: %02d | ", i, q_size);
            
            printf("[");
            for (int j = 0; j < 50; j++) {
                if (j < q_size) printf("\033[1;32m#\033[0m");
                else printf(" ");
            }
            printf("]\n");
            
            vortex_spinlock_unlock(&workers[i].queue_lock);
        }
        
        printf("\n\033[1;37mTotal Threads Completed:\033[0m %03d / 200\n", completed_threads.load());
        printf("--------------------------------------------------------\n");
        printf("\033[1;33mLIVE TELEMETRY EVENTS:\033[0m\n");
        
        vortex_spinlock_lock(&ui_lock);
        for (int i = 0; i < LOG_LINES; i++) {
            int idx = (log_head + i) % LOG_LINES;
            if (strlen(event_log[idx]) > 0) {
                printf("%-80s\n", event_log[idx]); 
            } else {
                printf("%-80s\n", ""); // clear line
            }
        }
        vortex_spinlock_unlock(&ui_lock);
        
        printf("--------------------------------------------------------\n");
        
        usleep(50000); // 50ms frame refresh
    }
    
    printf("\n\033[1;32m[SYS-RESULT] Simulation finished successfully. 100%% distributed.\033[0m\n\n");
    return nullptr;
}

int main() {
    vortex_spinlock_init(&ui_lock);
    for (int i=0; i<LOG_LINES; i++) memset(event_log[i], 0, 128);
    
    vortex_init();
    
    pthread_t ui;
    pthread_create(&ui, nullptr, ui_thread, nullptr);
    
    int ids[200];
    for (int i = 0; i < 200; i++) {
        ids[i] = i;
        vortex_create(workload_sim, &ids[i]);
    }
    
    vortex_wait_all();
    pthread_join(ui, nullptr);
    
    return 0;
}

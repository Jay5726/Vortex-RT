#define _XOPEN_SOURCE 500
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <unistd.h>
#include "vortex.h"

#define NUM_PHILOSOPHERS 5
vortex_sem_t chopsticks[NUM_PHILOSOPHERS];

void *philosopher(void *arg) {
    int id = (int)(long)arg;
    int left = id;
    int right = (id + 1) % NUM_PHILOSOPHERS;
    
    int first = (id == NUM_PHILOSOPHERS - 1) ? right : left;
    int second = (id == NUM_PHILOSOPHERS - 1) ? left : right;
    
    for (int i = 0; i < 3; i++) {
        printf("[SYS-TRACE] \033[1;37mPhilosopher %d\033[0m | State: THINKING\n", id);
        usleep(100000); 
        
        vortex_sem_wait(&chopsticks[first]);
        vortex_sem_wait(&chopsticks[second]);
        
        printf("[SYS-TRACE] \033[1;32mPhilosopher %d\033[0m | State: EATING (Chopsticks %d & %d)\n", id, first, second);
        usleep(150000); 
        
        vortex_sem_post(&chopsticks[first]);
        vortex_sem_post(&chopsticks[second]);
        
        vortex_yield();
    }
    
    return (void*)((long)(id + 1) * 1000); 
}

int main(void) {
    vortex_init();
    
    for (int i = 0; i < NUM_PHILOSOPHERS; i++) {
        vortex_sem_init(&chopsticks[i], 1); 
    }
    
    printf("\n\033[1;36m========================================================\033[0m\n");
    printf("\033[1;33m [VORTEX-RT] SUBSYSTEM: Asymmetric Deadlock Avoidance\033[0m\n");
    printf("\033[1;36m========================================================\033[0m\n\n");
    
    int p_ids[NUM_PHILOSOPHERS];
    for (int i = 0; i < NUM_PHILOSOPHERS; i++) {
        p_ids[i] = vortex_create(philosopher, (void*)(long)i);
    }
    
    for (int i = 0; i < NUM_PHILOSOPHERS; i++) {
        void *ret_payload;
        vortex_join(p_ids[i], &ret_payload);
        printf("[SYS-TEARDOWN] Philosopher %d reaped. Payload: %ld\n", i, (long)ret_payload);
    }
    
    vortex_wait_all();
    
    printf("\n\033[1;32m[SYS-RESULT] Subsystem simulation completed. Zero structural deadlocks detected.\033[0m\n\n");
    return 0;
}

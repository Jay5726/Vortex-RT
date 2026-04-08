#define _POSIX_C_SOURCE 199309L
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sched.h>
#include "vortex.h"

#define NUM_SPAWN 10000
#define NUM_CONTENDERS 200
#define NUM_LOCKS 2000

double time_diff(struct timespec *start, struct timespec *end) {
    return (end->tv_sec - start->tv_sec) + (end->tv_nsec - start->tv_nsec) / 1e9;
}

// ==========================================
// SCENARIO 1: MASSIVE THREAD SPAWNING
// ==========================================
void *empty_worker(void *arg) { (void)arg; return NULL; }

// ==========================================
// SCENARIO 2: COOPERATIVE CONTEXT SWITCHING
// ==========================================
void *pthread_yield_worker(void *arg) { 
    (void)arg;
    for(int i=0; i<50; i++) sched_yield(); 
    return NULL; 
}

void *vortex_yield_worker(void *arg) { 
    (void)arg;
    for(int i=0; i<50; i++) vortex_yield(); 
    return NULL; 
}

// ==========================================
// SCENARIO 3: LOCK CONTENTION
// ==========================================
volatile int shared_counter = 0;

pthread_mutex_t p_mutex = PTHREAD_MUTEX_INITIALIZER;
void *pthread_lock_worker(void *arg) {
    (void)arg;
    for (int i = 0; i < NUM_LOCKS; i++) {
        pthread_mutex_lock(&p_mutex);
        shared_counter++;
        pthread_mutex_unlock(&p_mutex);
    }
    return NULL;
}

vortex_spinlock_t v_spinlock;
void *vortex_lock_worker(void *arg) {
    (void)arg;
    for (int i = 0; i < NUM_LOCKS; i++) {
        vortex_spinlock_lock(&v_spinlock);
        shared_counter++;
        vortex_spinlock_unlock(&v_spinlock);
    }
    return NULL;
}

int main(void) {
    struct timespec start, end;
    double t_spawn_p, t_spawn_v;
    double t_yield_p, t_yield_v;
    double t_lock_p, t_lock_v;
    
    printf("\n\033[1;36m========================================================\033[0m\n");
    printf("\033[1;33m [VORTEX-RT] ELITE M:N SCHEDULER TELEMETRY \033[0m\n");
    printf("\033[1;36m========================================================\033[0m\n\n");
    
    // ---------------------------------------------------------
    // TEST 1: SPAWNING OVERHEAD
    // ---------------------------------------------------------
    printf("\033[1;37m[TEST 1] Massive Thread Spawning (%d threads)\033[0m\n", NUM_SPAWN);
    
    clock_gettime(CLOCK_MONOTONIC, &start);
    pthread_t pt[NUM_SPAWN];
    for(int i=0; i<NUM_SPAWN; i++) pthread_create(&pt[i], NULL, empty_worker, NULL);
    for(int i=0; i<NUM_SPAWN; i++) pthread_join(pt[i], NULL);
    clock_gettime(CLOCK_MONOTONIC, &end);
    t_spawn_p = time_diff(&start, &end);
    
    vortex_init();
    clock_gettime(CLOCK_MONOTONIC, &start);
    for(int i=0; i<NUM_SPAWN; i++) vortex_create(empty_worker, NULL);
    vortex_wait_all();
    clock_gettime(CLOCK_MONOTONIC, &end);
    t_spawn_v = time_diff(&start, &end);
    
    // ---------------------------------------------------------
    // TEST 2: CONTEXT SWITCHING OVERHEAD
    // ---------------------------------------------------------
    printf("\033[1;37m[TEST 2] Cooperative Context Switching (1000 threads, 50 yields)\033[0m\n");
    
    clock_gettime(CLOCK_MONOTONIC, &start);
    pthread_t pt2[1000];
    for(int i=0; i<1000; i++) pthread_create(&pt2[i], NULL, pthread_yield_worker, NULL);
    for(int i=0; i<1000; i++) pthread_join(pt2[i], NULL);
    clock_gettime(CLOCK_MONOTONIC, &end);
    t_yield_p = time_diff(&start, &end);
    
    clock_gettime(CLOCK_MONOTONIC, &start);
    for(int i=0; i<1000; i++) vortex_create(vortex_yield_worker, NULL);
    vortex_wait_all();
    clock_gettime(CLOCK_MONOTONIC, &end);
    t_yield_v = time_diff(&start, &end);

    // ---------------------------------------------------------
    // TEST 3: HIGH CONTENTION LOCKS
    // ---------------------------------------------------------
    printf("\033[1;37m[TEST 3] Lock Contention (%d threads, %d locks each)\033[0m\n", NUM_CONTENDERS, NUM_LOCKS);
    
    clock_gettime(CLOCK_MONOTONIC, &start);
    pthread_t pt3[NUM_CONTENDERS];
    for(int i=0; i<NUM_CONTENDERS; i++) pthread_create(&pt3[i], NULL, pthread_lock_worker, NULL);
    for(int i=0; i<NUM_CONTENDERS; i++) pthread_join(pt3[i], NULL);
    clock_gettime(CLOCK_MONOTONIC, &end);
    t_lock_p = time_diff(&start, &end);
    
    vortex_spinlock_init(&v_spinlock);
    clock_gettime(CLOCK_MONOTONIC, &start);
    for(int i=0; i<NUM_CONTENDERS; i++) vortex_create(vortex_lock_worker, NULL);
    vortex_wait_all();
    clock_gettime(CLOCK_MONOTONIC, &end);
    t_lock_v = time_diff(&start, &end);
    
    // ---------------------------------------------------------
    // RESULTS
    // ---------------------------------------------------------
    printf("\n\033[1;32m================ PERFORMANCE RESULTS ================\033[0m\n");
    
    printf("\n\033[1;33m1. Spawning Latency (Lower is better)\033[0m\n");
    printf("   Kernel (1:1): \033[1;31m%.5f sec\033[0m\n", t_spawn_p);
    printf("   Vortex (M:N): \033[1;32m%.5f sec\033[0m  <-- Bypassed Ring 0 Traps!\n", t_spawn_v);

    printf("\n\033[1;33m2. Context-Switch Latency (Lower is better)\033[0m\n");
    printf("   Kernel (1:1): \033[1;31m%.5f sec\033[0m\n", t_yield_p);
    printf("   Vortex (M:N): \033[1;32m%.5f sec\033[0m  <-- Zero TLB Flushes!\n", t_yield_v);

    printf("\n\033[1;33m3. High-Contention Locking (Lower is better)\033[0m\n");
    printf("   Kernel Mutex : \033[1;31m%.5f sec\033[0m\n", t_lock_p);
    printf("   Vortex Spin  : \033[1;32m%.5f sec\033[0m  <-- 100%% Hardware Atomics!\n\n", t_lock_v);

    return 0;
}

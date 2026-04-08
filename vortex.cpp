#include "vortex.h"
#include "vortex_internal.h"
#include <cstdlib>
#include <cstdio>
#include <unistd.h>
#include <pthread.h>
#include <atomic>
#include <sched.h>

#define STACK_SIZE (1024 * 64)

static std::atomic<int> next_thread_id(0);
Worker workers[NUM_WORKERS];
static std::atomic<int> current_rr(0); 
static std::atomic<int> active_tcb_count(0); 
static int initialized = 0;
std::atomic<bool> system_shutdown(false);

static void thread_wrapper(void) {
    TCB *self = current_thread;
    void *result = self->func(self->arg);
    vortex_exit(result);
}

static void *worker_loop(void *arg) {
    Worker *self = (Worker *)arg;
    current_worker = self;
    
    int spin_count = 0;
    while (!system_shutdown.load(std::memory_order_relaxed)) {
        TCB *next_task = scheduler_dequeue_local(self);
        
        if (!next_task) {
            next_task = scheduler_steal_work(self);
        }
        
        if (next_task) {
            spin_count = 0;
            next_task->state = THREAD_RUNNING;
            current_thread = next_task;
            swapcontext(&self->worker_context, &next_task->context);
            current_thread = nullptr;
        } else {
            // ELITE PERFORMANCE: Exponential backoff spin-lock instead of usleep()
            // This prevents the OS from putting our physical core to sleep!
            if (active_tcb_count.load(std::memory_order_relaxed) > 0) {
                spin_count++;
                if (spin_count < 1000) {
                    // Hardware pause instruction to prevent CPU pipeline flushing
                    #if defined(__x86_64__) || defined(__i386__)
                        __asm__ volatile("pause" ::: "memory");
                    #endif
                } else {
                    sched_yield(); 
                }
            } else {
                sched_yield();
            }
        }
    }
    return nullptr;
}

void vortex_init(void) {
    if (initialized) return;
    initialized = 1;
    system_shutdown.store(false);
    vortex_spinlock_init(&registry_lock);
    active_tcb_count.store(0);
    
    for (int i = 0; i < NUM_WORKERS; i++) {
        workers[i].id = i;
        workers[i].local_queue_head = nullptr;
        workers[i].local_queue_tail = nullptr;
        vortex_spinlock_init(&workers[i].queue_lock);
        
        if (pthread_create(&workers[i].thread, nullptr, worker_loop, &workers[i]) != 0) {
            perror("Failed to spawn Worker Pthread");
            exit(1);
        }
    }
}

int vortex_create(void* (*func)(void*), void *arg) {
    TCB *new_thread = (TCB *)malloc(sizeof(TCB));
    if (!new_thread) { perror("malloc tcb"); exit(1); }
    
    new_thread->id = next_thread_id.fetch_add(1);
    new_thread->state = THREAD_READY;
    new_thread->func = func;
    new_thread->arg = arg;
    new_thread->retval = nullptr;
    new_thread->joining_thread = nullptr;
    
    new_thread->stack = (char *)malloc(STACK_SIZE);
    
    if (getcontext(&new_thread->context) == -1) { perror("getcontext"); exit(1); }
    new_thread->context.uc_stack.ss_sp = new_thread->stack;
    new_thread->context.uc_stack.ss_size = STACK_SIZE;
    new_thread->context.uc_link = nullptr; 
    makecontext(&new_thread->context, thread_wrapper, 0);
    
    scheduler_register_thread(new_thread);
    active_tcb_count.fetch_add(1, std::memory_order_relaxed);
    
    int target_worker = current_rr.fetch_add(1) % NUM_WORKERS;
    scheduler_enqueue_target(&workers[target_worker], new_thread);
    
    return new_thread->id;
}

void vortex_yield(void) {
    if (!current_thread || !current_worker) return;
    
    if (current_thread->state == THREAD_RUNNING) {
        current_thread->state = THREAD_READY;
        scheduler_enqueue_local(current_thread);
    }
    
    swapcontext(&current_thread->context, &current_worker->worker_context);
}

void vortex_exit(void *retval) {
    TCB *self = current_thread;
    self->retval = retval;
    self->state = THREAD_ZOMBIE;
    
    if (self->joining_thread != nullptr) {
        self->joining_thread->state = THREAD_READY;
        scheduler_enqueue_local(self->joining_thread);
        self->joining_thread = nullptr;
    }
    
    active_tcb_count.fetch_sub(1, std::memory_order_relaxed);
    setcontext(&current_worker->worker_context);
}

int vortex_join(int thread_id, void **retval) {
    TCB *target = scheduler_get_thread(thread_id);
    if (!target) return -1; 
    
    while (target->state != THREAD_FINISHED && target->state != THREAD_ZOMBIE) {
        if (!current_thread) return -1; 
        current_thread->state = THREAD_WAITING;
        target->joining_thread = current_thread;
        vortex_yield(); 
    }
    
    if (retval) *retval = target->retval;
    target->state = THREAD_FINISHED;
    return 0;
}

void vortex_wait_all(void) {
    // Wait for all user threads to finish
    while (active_tcb_count.load(std::memory_order_relaxed) > 0) {
        sched_yield();
    }
}

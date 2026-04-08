#include "vortex.h"
#include "vortex_internal.h"
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <unistd.h>

thread_local Worker *current_worker = nullptr;
thread_local TCB *current_thread = nullptr;

extern Worker workers[NUM_WORKERS]; 

#define MAX_THREADS 8192
static TCB *thread_registry[MAX_THREADS] = {nullptr};
vortex_spinlock_t registry_lock;

void scheduler_register_thread(TCB *thread) {
    vortex_spinlock_lock(&registry_lock);
    if (thread->id >= 0 && thread->id < MAX_THREADS) {
        thread_registry[thread->id] = thread;
    }
    vortex_spinlock_unlock(&registry_lock);
}

TCB *scheduler_get_thread(int id) {
    vortex_spinlock_lock(&registry_lock);
    TCB* t = nullptr;
    if (id >= 0 && id < MAX_THREADS) t = thread_registry[id];
    vortex_spinlock_unlock(&registry_lock);
    return t;
}

void scheduler_enqueue_target(Worker *w, TCB *thread) {
    vortex_spinlock_lock(&w->queue_lock);
    thread->next = nullptr;
    if (w->local_queue_tail == nullptr) {
        w->local_queue_head = thread;
        w->local_queue_tail = thread;
    } else {
        w->local_queue_tail->next = thread;
        w->local_queue_tail = thread;
    }
    vortex_spinlock_unlock(&w->queue_lock);
}

void scheduler_enqueue_local(TCB *thread) {
    if (!current_worker) return;
    scheduler_enqueue_target(current_worker, thread);
}

TCB *scheduler_dequeue_local(Worker *w) {
    vortex_spinlock_lock(&w->queue_lock);
    if (w->local_queue_head == nullptr) {
        vortex_spinlock_unlock(&w->queue_lock);
        return nullptr;
    }
    TCB *thread = w->local_queue_head;
    w->local_queue_head = thread->next;
    if (w->local_queue_head == nullptr) {
        w->local_queue_tail = nullptr;
    }
    vortex_spinlock_unlock(&w->queue_lock);
    return thread;
}

TCB *scheduler_steal_work(Worker *steal_from) {
    for (int i = 0; i < NUM_WORKERS; i++) {
        Worker *target = &workers[i];
        if (target == steal_from) continue;
        
        if (target->local_queue_head == nullptr) continue;
        
        vortex_spinlock_lock(&target->queue_lock);
        if (target->local_queue_head != nullptr) {
            TCB *stolen = target->local_queue_head;
            target->local_queue_head = stolen->next;
            if (target->local_queue_head == nullptr) {
                target->local_queue_tail = nullptr;
            }
            vortex_spinlock_unlock(&target->queue_lock);
            return stolen;
        }
        vortex_spinlock_unlock(&target->queue_lock);
    }
    return nullptr;
}

void wait_queue_enqueue(TCB **head, TCB **tail, TCB *thread) {
    thread->next = nullptr;
    if (*tail == nullptr) { *head = thread; *tail = thread; }
    else { (*tail)->next = thread; *tail = thread; }
}

TCB *wait_queue_dequeue(TCB **head, TCB **tail) {
    if (*head == nullptr) return nullptr;
    TCB *thread = *head;
    *head = (*head)->next;
    if (*head == nullptr) *tail = nullptr;
    return thread;
}

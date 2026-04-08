#ifndef VORTEX_INTERNAL_H
#define VORTEX_INTERNAL_H

#include "vortex.h"
#include <pthread.h>

struct Worker {
    int id;
    pthread_t thread;
    ucontext_t worker_context;
    
    TCB *local_queue_head;
    TCB *local_queue_tail;
    vortex_spinlock_t queue_lock;
};

extern thread_local Worker *current_worker;
extern thread_local TCB *current_thread;

#define NUM_WORKERS 4
extern struct Worker workers[NUM_WORKERS];

extern vortex_spinlock_t registry_lock;
void scheduler_register_thread(TCB *thread);
TCB *scheduler_get_thread(int id);

void scheduler_enqueue_target(Worker *w, TCB *thread);
void scheduler_enqueue_local(TCB *thread);
TCB *scheduler_dequeue_local(Worker *w);
TCB *scheduler_steal_work(Worker *w);

void wait_queue_enqueue(TCB **head, TCB **tail, TCB *thread);
TCB *wait_queue_dequeue(TCB **head, TCB **tail);

#endif // VORTEX_INTERNAL_H

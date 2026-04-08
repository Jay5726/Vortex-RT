#include "vortex.h"
#include "vortex_internal.h"
#include <cstddef>
#include <atomic>

void vortex_spinlock_init(vortex_spinlock_t *lock) {
    lock->flag.clear();
}

void vortex_spinlock_lock(vortex_spinlock_t *lock) {
    int spins = 0;
    while (lock->flag.test_and_set(std::memory_order_acquire)) {
        spins++;
        if (spins < 100) {
            #if defined(__x86_64__) || defined(__i386__)
                __asm__ volatile("pause" ::: "memory");
            #endif
        } else {
            vortex_yield(); 
        }
    }
}

void vortex_spinlock_unlock(vortex_spinlock_t *lock) {
    lock->flag.clear(std::memory_order_release);
}

void vortex_mutex_init(vortex_mutex_t *mutex) {
    vortex_spinlock_init(&mutex->lock);
    mutex->locked = 0;
    mutex->owner_id = -1;
    mutex->wait_queue_head = nullptr;
    mutex->wait_queue_tail = nullptr;
}

void vortex_mutex_lock(vortex_mutex_t *mutex) {
    vortex_spinlock_lock(&mutex->lock);
    if (mutex->locked) {
        current_thread->state = THREAD_WAITING;
        wait_queue_enqueue(&mutex->wait_queue_head, &mutex->wait_queue_tail, current_thread);
        vortex_spinlock_unlock(&mutex->lock);
        vortex_yield();
    } else {
        mutex->locked = 1;
        mutex->owner_id = current_thread->id;
        vortex_spinlock_unlock(&mutex->lock);
    }
}

void vortex_mutex_unlock(vortex_mutex_t *mutex) {
    vortex_spinlock_lock(&mutex->lock);
    if (mutex->owner_id == current_thread->id) {
        TCB *waiting_thread = wait_queue_dequeue(&mutex->wait_queue_head, &mutex->wait_queue_tail);
        if (waiting_thread) {
            mutex->owner_id = waiting_thread->id;
            waiting_thread->state = THREAD_READY;
            scheduler_enqueue_local(waiting_thread);
        } else {
            mutex->locked = 0;
            mutex->owner_id = -1;
        }
    }
    vortex_spinlock_unlock(&mutex->lock);
}

void vortex_cond_init(vortex_cond_t *cond) {
    vortex_spinlock_init(&cond->lock);
    cond->wait_queue_head = nullptr;
    cond->wait_queue_tail = nullptr;
}

void vortex_cond_wait(vortex_cond_t *cond, vortex_mutex_t *mutex) {
    vortex_spinlock_lock(&cond->lock);
    current_thread->state = THREAD_WAITING;
    wait_queue_enqueue(&cond->wait_queue_head, &cond->wait_queue_tail, current_thread);
    vortex_spinlock_unlock(&cond->lock);
    
    vortex_mutex_unlock(mutex);
    vortex_yield();
    vortex_mutex_lock(mutex);
}

void vortex_cond_signal(vortex_cond_t *cond) {
    vortex_spinlock_lock(&cond->lock);
    TCB *waiting_thread = wait_queue_dequeue(&cond->wait_queue_head, &cond->wait_queue_tail);
    if (waiting_thread) {
        waiting_thread->state = THREAD_READY;
        scheduler_enqueue_local(waiting_thread);
    }
    vortex_spinlock_unlock(&cond->lock);
}

void vortex_cond_broadcast(vortex_cond_t *cond) {
    vortex_spinlock_lock(&cond->lock);
    while (TCB *waiting_thread = wait_queue_dequeue(&cond->wait_queue_head, &cond->wait_queue_tail)) {
        waiting_thread->state = THREAD_READY;
        scheduler_enqueue_local(waiting_thread);
    }
    vortex_spinlock_unlock(&cond->lock);
}

void vortex_sem_init(vortex_sem_t *sem, int count) {
    vortex_spinlock_init(&sem->lock);
    sem->count = count;
    sem->wait_queue_head = nullptr;
    sem->wait_queue_tail = nullptr;
}

void vortex_sem_wait(vortex_sem_t *sem) {
    vortex_spinlock_lock(&sem->lock);
    if (sem->count > 0) {
        sem->count--;
        vortex_spinlock_unlock(&sem->lock);
    } else {
        current_thread->state = THREAD_WAITING;
        wait_queue_enqueue(&sem->wait_queue_head, &sem->wait_queue_tail, current_thread);
        vortex_spinlock_unlock(&sem->lock);
        vortex_yield(); 
    }
}

void vortex_sem_post(vortex_sem_t *sem) {
    vortex_spinlock_lock(&sem->lock);
    TCB *waiting_thread = wait_queue_dequeue(&sem->wait_queue_head, &sem->wait_queue_tail);
    if (waiting_thread) {
        waiting_thread->state = THREAD_READY;
        scheduler_enqueue_local(waiting_thread);
    } else {
        sem->count++;
    }
    vortex_spinlock_unlock(&sem->lock);
}

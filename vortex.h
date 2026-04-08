#ifndef VORTEX_H
#define VORTEX_H

#include <ucontext.h>
#include <atomic>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    THREAD_READY,
    THREAD_RUNNING,
    THREAD_WAITING,
    THREAD_ZOMBIE,
    THREAD_FINISHED
} ThreadState;

typedef struct ThreadControlBlock {
    int id;
    char *stack;
    ucontext_t context;
    ThreadState state;
    
    void* (*func)(void*);
    void *arg;
    void *retval;

    struct ThreadControlBlock *joining_thread;
    struct ThreadControlBlock *next;
} TCB;

void vortex_init(void);
int vortex_create(void* (*func)(void*), void *arg);
void vortex_yield(void);
void vortex_exit(void *retval);
int vortex_join(int thread_id, void **retval);
void vortex_wait_all(void);

typedef struct {
    std::atomic_flag flag;
} vortex_spinlock_t;

void vortex_spinlock_init(vortex_spinlock_t *lock);
void vortex_spinlock_lock(vortex_spinlock_t *lock);
void vortex_spinlock_unlock(vortex_spinlock_t *lock);

typedef struct {
    vortex_spinlock_t lock;
    int locked;
    int owner_id;
    TCB *wait_queue_head;
    TCB *wait_queue_tail;
} vortex_mutex_t;

void vortex_mutex_init(vortex_mutex_t *mutex);
void vortex_mutex_lock(vortex_mutex_t *mutex);
void vortex_mutex_unlock(vortex_mutex_t *mutex);

typedef struct {
    vortex_spinlock_t lock;
    TCB *wait_queue_head;
    TCB *wait_queue_tail;
} vortex_cond_t;

void vortex_cond_init(vortex_cond_t *cond);
void vortex_cond_wait(vortex_cond_t *cond, vortex_mutex_t *mutex);
void vortex_cond_signal(vortex_cond_t *cond);
void vortex_cond_broadcast(vortex_cond_t *cond);

typedef struct {
    vortex_spinlock_t lock;
    int count;
    TCB *wait_queue_head;
    TCB *wait_queue_tail;
} vortex_sem_t;

void vortex_sem_init(vortex_sem_t *sem, int count);
void vortex_sem_wait(vortex_sem_t *sem);
void vortex_sem_post(vortex_sem_t *sem);

#ifdef __cplusplus
}
#endif

#endif // VORTEX_H

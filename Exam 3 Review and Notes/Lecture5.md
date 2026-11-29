# Lecture 5: More on Conditionals, Locks, and Barriers
## Producer Consumer Code with Conditionals
```C
int maxBufferSize = 5; 
int bufferValue = 0; // would usually be a data struct like queue or array
pthread_cond_t readyCond; // set by producer, checked by consumer
pthread_cond_t processedCond; // set by consumer, checked by producer

// include locking variable
pthread_mutex_t mtx;

// full consumer section
void Consumer(void) {
    printf("Consumer thread.\n");
    int done = 0;
    while(1 != done) { // infitite loop for consumer checking buffer
        pthread_mutex_lock(&mtx); // acquires lock
        // consumer waits on ready conditions
        while(bufferValue == 0) { // break out and start to consume
            pthread_cond_wait(&readyCond, &mtx);
        }
        // taking from buffer
        bufferValue--;
        printf("Consumer just used buffer:%d\n", bufferValue);
        // unlock and go to sleep momentarily
        pthread_cond_signal(&processedCond);
        pthread_mutex_unlock(&mtx);
        sleep(1);
    }
}
// full producer section
void Producer1(void) {
    printf("Producer 1 thread.\n");
    int done = 0;
    while(1 != done) { // infinite loop where producer checks buffer to add
        pthread_mutex_lock(&mtx);
        // wait for process condition to be signaled
        while(bufferValue >= maxBufferSize) {
            pthread_cond_wait(&processCond, &mtx);
        }
        // write buffer value
        bufferValue++;
        pritnf("Prodiucer 1 just added to the buffer:%d\n", bufferValue);
        // signal ready condition
        pthread_cond_signal(&readyCond);
        pthread_mutex_unlock(&mtx);
        sleep(1)
    }
}
// main function
int main(void) {
    // initialize mutex and conditional variable objs
    pthread_mutex_init(&mtx, NULL);
    pthread_cond_init(&readyCond, NULL);
    pthread_cond_init(&processedCond, NULL);

    pthread_t tid1, tid2, tid3;
    pthread_create(&tid1, NULL, (void*)Consumer, NULL);
    pthread_create(&tid2, NULL, (void*)Producer1, NULL);
    pthread_create(&tid2, NULL, (void*)Producer2, NULL);
    // wait for threads to launch and signal consumer is ready
    pthread_join(tid1, NULL);
    pthread_join(tid2, NULL);
    pthread_join(tid3, NULL);
    // destroy lock at end 
    pthread_mutex_destroy(&mtx);
    pthread_cond_destroy(&readyCond);
    pthread_cond_destroy(&processedCond);
    return 0;
}
```
## The Big Picture
- producer adds to buffer when
  - buffer not full
  - producer gets signal when checking readyCond
  - producer then signals using processedCond
- consumer takes from buffer when 
  - buffer has something in it
  - consumer gets signal through processedCond
  - consumer signals using readyCond
## More Synchronization Primitives
- read-write blocks
- barriers
- both can be built through mutexes and conditional variables 
## Readers Writers Problem
- many apps have a data structure being **read** frequently but **written** infrequently 
- constraints
  - multiple readers can read simultaneously 
  - reader can start even when others are reading
  - only one writer can write at a time
  - reading and writing cannot happen at the same time 
  - reader has to wait if a writer is writing, and a writer has to wait if there are readers present
## Read-Write Lock Example: Multiple Readers
```C
// read and write lock
pthread_rwlock_t rwlock; // supprts multiple readers and one writer
int bufferValue = 0; // global shared valuie

void ReaderA(void) {
    printf("Reader A Thread\n");
    int done = 0;
    // lock thread for reading
    while(done != 1) {
        pthread_rwlock_rdlock(&rwlock); // locks the lock
        printf("Reader A Value: %d\n", bufferValue); // reads value of global variable, buffer value
        //pthread_rw_unlock(&rwunlock);
        sleep(5);
    }
}

void ReaderB(void) {
    printf("Reader B Thread\n");
    int done = 0;
    // lock thread for reading 
    while(done != 1) {
        pthread_rwlock_rdlock(&rwlock);
        printf("Reader B Value: %d\n", bufferValue);
        //pthread_rwlock_unlcok(&rwlock);
        sleep(5);
    }
}

int main(void) {
    // initialize the lock
    pthread_rwlock_init(&rwlock, NULL);
    pthread_t tid1, tid2;
    pthread_create(&tid1, NULL, (void*)ReaderA, NULL);
    pthread_create(&tid2, NULL, (void*)ReaderB, NULL);
    pthread_join(tid1, NULL);
    pthread_join(tid2, NULL);
    // destroy lock at the end 
    pthread_rwlock_destroy(&rwlock);
    return 0;
}
```
- allows reader A and B to read at the same times since the read/write lock allows multuple readers at the same time 
## Syntax for Pthread Read/Write Lock
```C
#include <pthread.h>
pthread_rwlock_t rwlock; // defines read/write lock

// initialize and destroy read/write lock
int pthread_rwlock_init(
    pthread_rwlock_t *restrict rwlock,
    const pthread_rwlockattr_t *restrict attr
);
int pthread_rwlock_destroy(
    pthread_rwlock_t *rwlock
);

// lock functions for readers and writers, and unlock
int pthread_rwlock_rdlock(pthread_rwlock_t *rwlock);
int pthread_rwlock_wrlock(pthread_rwlock_t *rwlock);
int pthread_rwlock_unlock(pthread_rwlock_t *rwlock);
```
## Pthread Read/Write Locks for Reading
- first lock fucntion locks for **reading**
  - thread gets read lock iff *no wrtiter has the lock and no writer is blocked on the lock*
  - more than one thread can get the read lock
## Pthread Read/Write Locks for Writing 
- second lock function locks for **writing**
  - thread gets write lock iff *no read or writer has the lock*
    - will also wait for the read lock
  - only one writer is allowed at any time
## Barriers
- the purpose of barriers are
  - applications where work is done in phases
  - must have "worker" threads wait for the entire group to be done before going to the next stage
  - number of workers are known in prior
## Barrier Example
```C
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

struct thread_data { // simple thread data struct with an ID
    int id;
};

pthread_barrier_t barrier; 

void* thread_func(void* threadarg) {
    struct thread_data* my_data = (struct thread_data*)threadarg;
    int my_id = my_data -> id; // gets the id of the thread structure passed into the method

    printf("Entering thread %d\n", my_id); // print that we started the thread with the given ID

    // look at print out to see the effect of the barrier, and should see two Entering thread lines before the printouts 

    pthread_barrier_wait(&barrier); // thread hits the barrier and will not proceed until enough threads have reached there too
    int i;
    // print some additional value after overcoming barrier
    for(i = 0; i < 5; i++) {
        printf("val is %d in thread %d \n", i, my_id);
        // to get print outputs from two threads mixed together
        // sleep(0);
    }
    pthread_exit(NULL);
}

int main () {
    // creates thread ids and data structure, and also creates the barrier that will not overcome until two threads reaches it 
    pthread_t thread_1, thread_2;
    pthread_barrier_init(&barrier, NULL, 2);
    struct thread_data thread_data_array[2];

    thread_data_array[0].id = 0;
    pthread_create(&thread_1, NULL, (void*)thread_func, &thread_data_array[0]); // launches the first thread with id of 0
    printf("Thread &d created\n", thread_data_array[0].id);

    // make sure the second thread is made very late
    sleep(10); // to see that the barrier will now allow thread 0 to proceed

    thread_data_array[1].id = 1;
    pthread_create(&thread_2, NULL, (void*)thread_func, &thread_data_array[1]); // launch the second thread with id 1
    printf("Thread %d created\n", thread_data_array[1].id);

    // wait for threads to finish, and then destroy barrier
    pthread_join(thread_1, NULL);
    pthread_join(thread_2, NULL);
    pthread_barrier_destroy(&barrier);

    return 0;
}
```
## Barrier Syntax
```C
#include <pthread.h>

// create barrier, note the count argument
int pthread_barrier_init(
    pthread_barrier_t *restrict barrier,
    const pthread_barrierattr_t *restrict attr,
    unsigned count
);
// destroy a barrier
int pthread_barrier_destroy(
    pthread_barrier_t *barrier
);
// wait on a barrier, when the function returns one thread gets PTHRRAD_BARRIER_SERIAL_THREAD and others get 0
int pthread_barrier_wait(
    pthread_barrier_t *barrier
);
```
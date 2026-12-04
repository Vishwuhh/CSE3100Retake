## Problem 1
> given
```C
int array[] = {9, -2, 7, 3, 0, 8, 1, 5, -1, 4, 6, 2};
```
> Create two worker threads. Each sorts one half of the array and returns a heap-allocated structure containing that half’s sum and minimum. 
> Main must join both threads, combine their statistics, merge the sorted halves, print the results, and free the returned structures.

1. Divide array into nonoverlapping ranges
- because there are tweleve elements, two workers can handle each half
  - worker 0: indices 0 through 5
  - worker 1: indices 6 through 11

```C
int array[] = {9, -2, 7, 3, 0, 8, 1, 5, -1, 4, 6, 2};

// total array bytes divide by bytes per element leads to number of elements
enum {
    N = sizeof(array) / sizeof(array[0])
};
```

1. Put worker arguments into a structure
```C
typedef struct {
    int *array; // the array of integers
    size_t first; // first element
    size_t end; // last element 
} Job; 
```
- the main prepares two stable argument argument objects
```C
Job jobs[2] = {
    {array, 0, N/2}, // worker 1
    {array, N/2, N} // worker 2
};
```
- then passes
```C
&jobs[i] // address of the job belonging to worker i (either 0 or 1)
```
- inside the worker
```C
// argument contains addr main passed through &jobs[i]
// the addr is a pointer to a Job so we can acces the array, first, and end fields it contains 
Job *job = argument; 

// in worker 1
// job->array points to the original array
// job->first is 6
// job->end is 12
```

3. Sort only the assigned range
- worker uses its Job to call qsort()
```C
qsort(
    job->array + job->first, // addr of range's first element, uses pointer arithmetic (adding 6 to int* moves forward six integers, NOT BYTES)
    jon->end - job->first, // num elements in the range
    sizeof(job->array[0]), // number of bytes per integer
    compare // function defining ascending order
);
```
- in worker 1 this means
```
start at: &array[6]
sort this many: 6 elements
element size: sizeof(int)
```
- comparison function is
```C
static int compare(const void *left, const void *right) {
    // qsort gives addresses of two ints, convert those addrs to int pointers and read them
    int a = *(const int *)left;
    int b = *(cont int *)right;
    // a < b returns -1
    // a > b returns 1
    // a = b returns 0
    // qsort uses these results to arrange ascending order
    return (a > b) - (a < b);
}
```
- when this is done, the halves are
```
Worker 0's half: -2, 0, 3, 7, 8, 9
Worker 1's half: -1, 1, 2, 4, 5, 6

// shared array is now
[-2, 0, 3, 7, 8, 9,  -1, 1, 2, 4, 5, 6]
```
- but only the halves are sort, **not the whole array**

4. allocate results on the heap
- each worker needs to return two statistics, so create a result structure
```C
typedef struct {
    long sum; // sum of the worker's assigned elements
    int minimum; // smallest element in assigned range 
} Result;
```
- what is inside the worker **after** sorting 
```C
// allocate Result that remains valid after the worker ends, sizeof *result means the side of the Result obj it points to
Result *result = malloc(sizeof *result);

// stop if memory allocation fails
if(!result) {
    perror("malloc");
    exit(EXIT_FAILURE);
}

// start accumulation to zero
result->sum = 0;

// assigned range is sorted, so the first element is its minimum, with both ranges in the problem containing elements
result->minimum = jon->array[job->first];

// add every element in the worker's assigned range
for(size_t i = job->first; i < job->end; ++i) {
    result->sum += jon->array[i];
}

// end the worker and make Results pointer available to join, but does NOT free Result (main must retrieve it and eventually free it)
pthread_exit(result);
```

5. Create both workers before joining
- main() creates storage for the thread handles 
```C
pthread_t threads[2];
```
- and then launches both workers
```C
for(int i = 0; i < 2; ++i) {
    CHECK(pthread_create (
        &thread[i], // stores the new thread's handle 
        NULL, // default thread attributes
        sort_part, // worker's function to execute 
        &jobs[i] // argument passed to that worker 
    ));
}
```
- after the loop, **both workers have been launched** and their work can overlap

6. Combine results and merge halves 
- two seperate obs for main() function
  - collect statistics returned by each worker
  - merge two sorted array ranges 
- first join and combine statistics
```C
// accumulators for the complete array stats
long total = 0;
int minimum = 0;

for(int i - 0; i < 2; ++i) {
    // join function will store workers returned pointer in raw, and will pass &raw because join needs to change raw's value 
    void *raw;

    // waits for worker to finish, and when it returns successfully, raw contains the pointer that worker gave in pthread_exit()
    CHECK(pthread_join(threads[i], &raw));
    // recover returned struct pointer
    Result *result = raw;
    // add that half's sum to the complete array's sum
    total += result->sum;

    // first result shows the starting minimum, later results replaces it iff when they are smaller 
    if(i == 0 || result->minimum < minimum) {
        minimum = result->minimum;
    }

    // copied the stats into main's accumulators, so the returned structure isn't needed anymore 
    free(result);
}
```
- then merge sorted halves
```C
// temporary array to recieve the sorted sequence 
int merged[N];

// left - next unused index in first half
// right - next unused index in second half
// used -  next destination index in merged
size_t left = 0, right = N/2, used = 0;

// continue comparing while there is elements in both halves remaining 
while(left < N/2 && right < N) {
    if(array[left] <= array[right]) {
        // copies left value then advance the destination and left-side indices

        // merged[used] = array[left]
        // used++
        // left++
        merged[used++] = array[left++]; 
    } else {
        // copies right value and then advance the destination and right-side indices
        merged[used++] = array[right++];
    }
}

// if the right half ran out first, append the remaining left values 
while(left < N/2) {
    merged[used++] = array[left++];
}

// copu the fully sorted sequence into the original array
memcpy(array, merged, sizeof(array));
```

## Problem 2
> Create four accounts, each containing 100000 units. Four workers each perform 10000 one-unit transfers:
> - Account 0 → account 1
> - Account 1 → account 0
> - Account 2 → account 3
> - Account 3 → account 2
> Give each account its own mutex. Protect every transaction and prevent deadlock.

1. Identify the complete critical operation
- transfer consists of **three connected actions**
```C
// operations belong to ONE transaction, and both account mutexes must be held while executing them 

// check whether source account has enough money
if(account[from].balance >= 1) {
    // remove one unit from the source
    --accounts[from].balance;
    // add that unit to the destination
    ++accounts[to].balance;
}
```
- through the transfer, the combined balance stays the same 
  - we protect the while operation since another thread could change the source between the balance check and withdrawl, or interfere with the balance update
    - critical section is: check the source -> withdraw -> deposit

2. Store a mutex beside each balance 
```C
// four accounts and each worker attempts 10000 transfers
enum {
    ACCOUNTS = 4,
    TRANSFERS = 10000
};

// each account contains its balance and the mutex protecting it
typedef struct {
    long balance;
    pthread_mutex_t mutex;
} Account;

// shared accounts are accessed by workers
static Account accounts[ACCOUNTS];
```
- the structure keeps the protected value and its lock together 
- before creating workers, main() initalizes them 
```C
for(int i = 0; i < ACCOUNTS; ++i) {
    // every account starts with the same balance
    accounts[i].balance = 100000;
    // initalize this accounts mutex with default attributes
    CHECK(pthread_mutex_init(&accounts[i].mutex, NULL));
}
```

3. Recognize the deadlock risk
- if every worker locks its **source account first** followed by its destination, none of them could finish since it creates a **circular wait**


4. Establish one lock order 
- lock the account with the **lower index function**
```C
// find the smaller account index, and if from < to, you choose from
// if not, choose otherwise
int first = from < to ? from : to; 

// the other account is the larger index
int second = from < to ? to : from;
```
- uses conditional operator to avoid the circular wait problem
  - condition ? value_if_true : value_if_false

5. Perform the transaction while holding both blocks
```C
static void transfer(int from, int to) {
    // moving money to the same account changes nothing, and returning also prevents attempts to lock the same nonrecursive mutex twice
    if(from == to) {
        return;
    }

    // establish the shared acquisiton order: smaller index first
    int first = from < to ? from : to;
    int second = from < to ? to : from;

    // acquire both locks before examining or changing balances 
    CHECK(pthread_mutex_lock(&accounts[first].mutex));
    CHECK(pthread_mutex_lock(&accounts[second].mutex));

    // both accounts are protected, and other transfers following the locking rule cannot interfere with either account in the transaction
    if(accounts[from].balance) {
        --accounts[from].balance;
        ++accounts[to].balance; 
    }
}
```
- fixed acquision order prevents the circular wait, and does not change which account supplies the money
- each worker needs its own transfer assignment 
```C
// arguments describing one worker's transfer direction
typedef struct {
    int from;
    int to;
} Job;
```
- worker then repeately calls transfer()
```C
static void *worker(void *argument) {
    // recover the Job pointer passed by main, and tells the worker its source and destination
    Job *job = argument; 

    // perform this worker's assigned transfer 10000 times
    for(int i = 0; i < TRANSFERS; ++i) {
        transfer(job->from, job->to);
    }

    // ends the worker, and no results pointer would be needed
    return NULL;
}
```
- main would supply the original four assignments 
```C
Job jobs[] = {
    {0, 1}, // worker 0 transfers from acc 0 to 1
    {1, 0}, // worker 1 transfers from acc 1 to 0
    {2, 3}, // worker 2 transfers from acc 2 to 3
    {3, 2} // worker 3 transfers from acc 3 to 2
};

pthread_t threads[ACCOUNTS];

for(int i = 0; i < ACCOUNTS; ++i) {
    CHECK(pthread_create(
        &threads[i], // store this workers thread handle
        NULL, // default thread attributes
        worker, // the function to execute
        &jobs[i] // workers stable assignment 
    ));
}
```

6. Explain the granularity choice, then join and validate
- solution uses **one mutex per acc**
  - transfers involving accounts 0 and 1 locks them
  - transfers involving accounts 2 and 3 lock a *different pair*
- leads to the groups making progress **independently** and permits greater concurrency

- main waits for workers after creating them 
```C
for(int i = 0; i < ACCOUNTS; ++i) {
    // wait until worker completes all 10000 transfers, and NULL means we don't need a returned pointer
    CHECK(pthread_join(threads[i], NULL));
}
```
- after this, main examines the final balances
```C
long total = 0;

// repeats for all four accounts 
for(int i = 0; i < ACCOUNTS; ++i) {
    // each acc sends and recieves 10000 units, so final balance should equal starting balance 
    assert(accounts[i].balance == 100000);

    // add accs final balance to the overall total
    total += accounts[i].balance;

    // every worker has finished so nobody can use the mutex, so safe to destroy
    CHECK(pthread_mutex_destory(&accounts[i].mutex));
}
```

## Problem 3
> Create threads 0, 1, and 2. Print integers 1 through 12 in ascending order.
> - Thread 0 prints 1, 4, 7, 10.
> - Thread 1 prints 2, 5, 8, 11.
> - Thread 2 prints 3, 6, 9, 12.
> Use one mutex and one condition variable. Do not depend on thread creation order or timing delays.

1. define shared progress variable 
```C
#define THREADS 3
#define LAST 12

// next number needing to be printed, all workers share this variable and starts with 1
static int next = 1;

// protect next and the operation that prints/advances it
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITALIZER;
// workers wait here when it is another worker's turn
static pthread_cond_t changed = PHTHREAD_COND_INITALIZER;
```
- next tells which number should be printed and what worker is allowed to print it 
```
next = 1 -> thread 0 prints
next = 2 -> thread 1 prints
next = 3 -> thread 2 prints 
```

2. derive owner formula
- expression is the following
```C
// convert next number into ID of assigned worker
(next - 1) % THREADS

// worker works when 
(next - 1) % THREADS == id

// waits when 
(next - 1) % THREADS != id

// workers retirved its own ID from its argument
int id == *(int*)argument;
```

3. wait while work remains and its someone else's turn 
```C
// both conditions need to be true to keep workers waiting
// 1. still numbers to print
// 2. next number belongs to diff worker 

while(next <= LAST && (next - 1) % THREADS != id) {
        // release mutex and sleep, reacquire that mutex before the function returns, then check the while condition
        CHECK(pthread_cond_wait(&changed, &mutex));
    }
```
- why should waiting release the mutex?
  - the correct threat would not make progress if the sleeping thread still has the mutex
- why while instead of if?
  - notification doesn't mean its a specific worker's turn, just means that the worker has to check again

4. check termination before printing 
```C
// might have stopped waiting since all numbers have printed instead of it being a workers turn
if(next < last) {
    // still hild mutex after leaving cond_wait
    CHECK(pthread_mutex_unlock(&mutex));
    // end worker thread
    return NULL;
}
```

5. print, advance, broadcast
- worker holds mutex, work remains, next number belongs to that specific worker
```C
// print curr value of next, and then increment so next worker gets turn
printf("%d ", next++);

// notfiy workers that next val has changed, each worker will recheck its turn condition
CHECK(pthread_cond_broadcast(&changed)); // choose broadcast instead of signal because each worker has a diff condition for working 
```

- how steps fit into original worker
```C
static void *worker(void *argument)
{
    /* Recover this worker's ID: 0, 1, or 2. */
    int id = *(int *)argument;

    /* Lock before inspecting shared progress. */
    CHECK(pthread_mutex_lock(&mutex));

    for (;;) {
        // wait while work remains AND another worker owns the next number. cond_wait releases the mutex while sleeping
         
        while (next <= LAST &&
               (next - 1) % THREADS != id) {
            CHECK(pthread_cond_wait(&changed, &mutex));
        }

        // all numbers were printed: release the lock and finish
        if (next > LAST) {
            CHECK(pthread_mutex_unlock(&mutex));
            return NULL;
        }

        // it is our turn: print, then advance shared progress
        printf("%d ", next++);

        // let every waiter check whether it is now eligible
        CHECK(pthread_cond_broadcast(&changed));

        // repeat. With three threads, the next number belongs to another worker, so this worker normally reaches cond_wait and releases the mutex there.
    }
}
```
- main creates workers, joins, and cleans them
```C
int main(void)
{
    pthread_t threads[THREADS];
    int ids[THREADS];

    for (int i = 0; i < THREADS; ++i) {
        // give each worker its own stable ID. do not pass &i, which refers to one changing variable.
        ids[i] = i;

        CHECK(pthread_create(
            &threads[i],
            NULL,
            worker,
            &ids[i]
        ));
    }

    // wait until every worker has terminated
    for (int i = 0; i < THREADS; ++i) {
        CHECK(pthread_join(threads[i], NULL));
    }

    // no worker can print another number no
    putchar('\n');

    // no worker can still be waiting on or using these objects
    CHECK(pthread_cond_destroy(&changed));
    CHECK(pthread_mutex_destroy(&mutex));

    return EXIT_SUCCESS;
}
```

## Problem 4
> Implement a FIFO queue holding three integers. Two producers generate jobs 1–12 and 13–24. Three consumers remove jobs.
> Producers wait when the queue is full. Consumers wait when it is empty. After all producers finish, consumers drain the queue and terminate. Verify that every item is consumed once and the sum is 300.

1. define enough states to represent a real queue
```C
enum {
    TOTAL = PRODUCERS * ITEMS
};

// shared queue storage and bookkeeping 
static int buffer[CAPACITY];
static int head;
static int tail;
static int count;

// num producers that could insert more work
static int producers_left = PRODUCERS;
// record how often each val is consumed
static int seen[TOTAL + 1];
// protect queue, counters, array
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
// consumers wait when no item is available 
static pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER
// 
```

## Problem 5
> Three workers process an array containing 1 through 10. Each calculates a partial sum. One worker combines those sums into a total, then every worker divides its assigned elements by that total.
> Use barriers to enforce the phases. The normalized values should sum to 1.

1. divide the array without losing remainder elems
- shared storage
```C
// N = 10, WORKERS = 3
static double input[N];
static double normalized[N];
static double partial[WORKERS];
static double total;

static pthread_barier_t phase;
```
- each worker calcs its range
```C
int id = *(int*)argument;
// int divison creates adjacent, nonoverlapping ranges that covery every element combined
int first = id * N / WORKERS;
int end = (id + 1) * N / WORKERS; // leads to a [first, last) interval per worker
```

2. store one partial sum per worker
```C
double sum = 0;

// sum only this worker's assigned elements
for(int i = first; i < end; ++i) {
    sum += input[i];
}

// each worker writes a diff array element
partial[id] = sum;
```
- no mutex is needed since each slot has one owner

3. use first barrier to wait for all partial sums 
```C
static int cross_barrier(void) {
    int result = pthread_barrier_wait(&phase);

    // one partiicpants gets special success value and others get zero, but this is NOT AN ERROR
    if(result != PTHREAD_BARRIER_SERIAL_THREAD) {
        CHECK(result);
    }

    return result; 
}
```
- each workers calls the helper after writing partial sum, and the barrier prevents worker from reading partial[] BEFORE all other workers wrote their values in 

4. have one selected worker calcualtes the total
```C
// cross_arrier waits for all partial sums, and one pariticipant gets the serial-thread val and performs combination
if(cross_barrier() == PTHREAD_BARRIER_SERIAL_THREAD) {
    total = 0;

    for(int i = 0; i < WORKERS; ++i) {
        total += partial[i];
    }
}
```

5. add second barrier
- two barriers protect diff dependencies
  - first = every partial sum
  - second = combined total
- without second barrier, worker could pass first and divide by total while the actual worker is calculating 
```C
cross_barrier();
```

6. normalize each assigned range
```C
// each worker knows the calculated total, and each writes only its own output elements
for(int i = first; i < end; ++i) {
    normalized[i] = input[i] / total;
}
```
- main initializes the input and barrier before creating the workers
```C
for(int i = 0; i < N; ++i) {
    input[i] = i + 1;
}
// only the three workers call barrier, main doesn't participate so it isn't included in the count
CHECK(pthread_barrier_init(&phase, NULL, WORKERS));
```
- after making workers, main joins them and validates output
```C
for(int i = 0l i < WORKERS; ++i) {
    CHECK(pthread_join(threads[i], NULL));
}

double sum = 0;
double expected = (double)N * (N+1) / 2;

// use tolerance for floating-point comparisons
assert(fabs(total-expected) < 1e-12);

for(int i = 0; i < N; ++i) {
    assert(fabs(normalized[i] - (i+1) / expected) < 1e-12);
    sum += normalized[i];
}

assert(fabs(sum - 1.0) < 1e-12);

CHECK(pthread_barrier_destroy(&phase));
```

## Problem 6
> A dashboard contains version and checksum, with:
```C
checksum == 10 * version
```
> Create two writers performing 2000 updates each and three readers taking 2000 snapshots each. Readers must always obtain a consistent pair. Allow concurrent readers and exclusive writers.

1. treat both fields as one protected record
```C
enum {
    READERS = 2,
    WRITERS = 2,
    ITERATIONS = 2000
};

// shared integers initially contain zero
static int version, checksum

// one lock protects relationship between both fields 
static pthread_rwlock_t rwlock;
```
- protected property involves **both values together**

2. initialize one read-write lock
- before creating workers in main
```C
CHECK(pthread_rwlock_init(&rwlock, NULL));
```
- lock permits several readers at a time, one writer at a time, and no reader while writer holds the lock

3. writers acquire an exclusive write lock
```C
static void *writer(void *argument) {
    // worker doesnt need argument data
    (void)argument;

    for(int i = 0; i < ITERATIONS; ++i) {
        // wait until exclusive access is available
        CHECK(pthread_rwlock_wrlock(&rwlock));
        // pair is temp inconsistent between statements but no readrr or any other writer can enter
        ++version;
        checksum = 10 * version;
        // record is consistent before releasing the lock
        CHECK(pthread_rwlock_unlock(&rwlock));
    }
    return NULL;
}
```

4. readers copy both fields under shared read lock
```C
static void *reader(void *argument) {
    (void)argument;
    
    for(int i = 0; i < ITERATIONS; ++i) {
        // several readers may hold this lock together
        CHECK(pthread_rwlock_rdlock(&rwlock));

        // copy both fields while writers are excluded
        int v = version;
        int c = checksum;

        CHECK(pthread_rwlock_unlock(&rwlock));

        // local copies, later dashboard changes cannot alter them
        asser(c == 10*v);
    }
    return NULL;
}
```

5. join before checking the final state
- original creation loop alternates readers and writers 
```C
pthread_t threads[READERS + WRITERS];

for (int i = 0; i < READERS + WRITERS; ++i) {
    // for i = 0, 1, 2, 3, 4: r, w, r, w, r
    // gives three readers and two writers
    CHECK(pthread_create(
        &threads[i],
        NULL,
        i % 2 ? writer : reader,
        NULL
    ));
}

for(int i = 0; i < READERS + WRITERS; ++i) {
    CHECK(pthread_join(threads[i], NULL));
}

// two writers each performed 2000 increments
assert(version == WRITERS * ITERATIONS);
assert(checksum == 10 * version);

// nobody can still hold or request the lock
CHECK(pthread_rwlock_destroy(&rwlock));
```

## Problem 7
> Implement a read-write lock using one mutex, two condition variables, and active/waiting counters.
> In writer-preference mode, new readers must wait once a writer is queued. Then support reader preference and explain possible starvation.

1. define the bookkeeping 
```C
// original program defaults to writer prederence, compiler def of WRITER_PREFERENCE = 0 selects reader preference instead
#ifdef WRITER_PREFERENCE
#define WRITER_PREFERENCE 1
#endif

static struct {
    pthread_mutex_t mutex;

    pthread_cond_t can_read;
    pthread_cond_t can_write;

    int readers; // active readers
    int writing; // if one writer is active
    int waiting_readers; // readers needing admission
    int waiting_writers; // writers needing admission
} lock = {
    .mutex = PTHREAD_MUTEX_INITIALIZER;
    .can_read = PTHREAD_COND_INITIALIZER;
    .can_write = PTHREAD_COND_INITIALIZER;
};
```
- counters initally contain zero, internal mutex protects the counters and admissions decisions

2. derive the writer-preference reader predicate
```C
static void read_lock(void) {
    CHECK(pthread_mutex_lock(&lock.mutex));

    // record the reader is requesting entry
    ++lock.waiting_readers;

    // always wait for active writer, in writer-prefrerence mode also wait if any writer has requested entry
    while(lock.writing || 
    (WRITER_PREFERENCE && lock.waiting_writers > 0)) {
        CHECK(pthread_cond_wait(&lock.can_read, &lock.mutex));
    }

    // move this reader from waiting to active
    --lock.waiting_readers;
    ++lock.readers;

    assert(!lock.writing);

    // release bookkeping protection before actiual read
    CHECK(pthread_mutex_unlock(&lock.mutex));
}
```
- with WRITER_PREFRENCE == 1, condition means
```C
// reader waits while this is true
lock.writing || lock.waiting_writers > 0
```
- if it is zero, readers only wait for an active writer

3. derive the writer predicate
```C
static void write_lock(void) {
    CHECK(pthread_mutex_lock(&lock.mutex));

    // announce waiting writer BEFORE sleeping, new readers could see a writer is queued
    ++lock.waiting_writers;

    // always wait for an active writer or any active readers, and in reader-preference mode, defer to waiting readers
    while(lock.writing ||lock.readers > 0 || 
    (!WRITER_PREFERENCE && lock.waiting_readers > 0)) {
            CHECK(pthread_cond_wait(&lock.can_write, &lock.mutex));
        }
    // move writer from waiting to active
    --lock.waiting_writers;
    lock.writing = 1;

    assert(lock.readers == 0);

    CHECK(pthread_mutex_unlock(&lock.mutex));
}
```
- writer cannot enter while any incompatible user is active

4. understand why internal mutex is released
- caller accesses dashboard after read_lock() or write_lock() returns
```C
// readers protected operation
read_lock();

int v = version;
int c = checksum;

read_unlock();

assert(c == 10 * v);


// writers protected operation
write_lock();

++version;
checksum = 10 * version;

write_unlock();
```
- internal mutex is not held during these data accesses
  - readers > 0 prevents writers from entering
  - writing == 1 prevents readers and other writers from entering 

5. notify a writer when last reader leaves
```C
static void read_unlock(void) {
    CHECK(pthread_mutex_lock(&lock.mutex);

    assert(lock.readers > 0);

    // reader is no longer accessing protected data
    --lock.readers;

    // writer can become eligible only when every active, reader has finished
    if(lock.readers == 0) {
        // reader-preference mode gives queued readers priority
        if(!WRITER_PREFERENCE && lock.waiting_readers > 0) {
            CHECK(pthread_cond_broadcast(&lock.can_write));
        }
    }

    CHECK(pthread_mutex_unlock(&lock.mutex));
}
```
- writer has to wait until ALL readers have finished reading data

6. prefer writers when writer leaves
```C
static void write_unlock(void) {
    CHECK(pthread_mutex_lock(&lock.mutex));

    assert(lock.writing);

    // protected write op has finished
    lock.writing = 0;

    if(WRITER_PREFERENCE) {
        // writer preference: choose a queued writer before releasing readers
        if(lock.waiting_writers > 0) {
            CHECK(pthread_cond_signal(&lock.can_write));
        } else {
            CHECK(pthread_cond_broadcast(&lock.can_read));
        }
    } else {
        // reader preference: release waiting readers before considering writers
        if(lock.waiting_readers > 0) {
            CHECK(pthread_cond_broadcast(&lock.can_read));
        } else {
            CHECK(pthread_cond_signal(&lock.can_write));
        }
    }
    CHECK(pthread_mutex_unlock(&lock.mutex));
}
```

## Problem 8
> Create a worker that waits indefinitely on a condition variable. Main must cancel it, join it, verify PTHREAD_CANCELED, and successfully lock the mutex afterward.
> Use default deferred cancellation and a cleanup handler.

1. recognize that cancellation is a request
```C
// request cancellation of the target worker, successful return means the request succeeded (does NOT mean thr worker has already terminated)
CHECK(pthread_cancel(thread));
```
- deferred cancellation causes worker to acts on the request at a cancellation point
  - pthread_cond_wait() is one point
- main still needs pthread_join() to wait for termination

2. install cleanup handler after getting mutex
- handler releases mutex
```C
static void release_mutex(void *argument) {
    // argument is the address of the mutex that worker owns when cleanup runs
    pthread_mutex_t *held_mutex = argument;
    CHECK(pthread_mutex_unlock(held_mutex));
}
```
- inside the worker
```C
// acquire mutex before waiting on condition variable
CHECK(pthread_mutex_lock(&mutex));

// register cleanup before reaching cancellation point
pthread_cleanup_push(release_mutex, &mutex);
```

3. wait with cleanup installed
```C
for(;;) {
    // normally release mutex and wait, and then reacquire mutex when returning
    // loop continues if ordinary wakeup occurs
    CHECK(pthread_cond_wait(&changed, &mutex));
}
```
- worker has no normal completion condition since it is designed to finish through cancellation
  - request arriving before the worker reaches the wait can remain pendingf until the cancellation point

4. understand mutex behavior during cancellation
- when cancellation is acted on in wait
  - worker reacquires the mutex
  - cancellation cleanup handler returns
  - handler unlocks mutex
  - worker terminates
- complete worker is
```C
static void *worker(void *argument) {
    (void)argument;

    CHECK(pthread_cond_wait(&changed, &mutex));

    // register cleanup while worker owns mutex
    pthread_cleanup_push(release_mutex, &mutex);

    for(;;) {
        CHECK(pthread_cond_wait(&changed, &mutex));
    }

    // keep push and pop paired, if reached norally, pop(1) removes and executes handler 
    // intended cancellation path invokes handler directly, does not resume execution here
    pthread_cleanup_pop(1);

    return NULL;
}
```
- push/pop pair matters since interfaces may be macros that introduce scopes
  - without unlock handler, canceled worker would leave the mutex locked

5. join and inspect result
- main initializes objects and creates worker
```C
CHECK(pthread_mutex_init(&mutex, NULL));
CHECK(pthread_cond_init(&changed, NULL));

pthread_t thread;

CHECK(pthread_create(&thread, NULL, worker, NULL));
```
- then it requests cancellation and waits
```C
CHECK(pthread_cancel(thread));

void *result;

// wait until cancellation and cleanup is finished
CHECK(pthread_join(thread, &result));
// canceled thread supplies distinguished result value
assert(result == PTHREAD_CANCELLED); // special status, NOT heap allocation
```

6. verify cleanup by acquiring mutex
```C
// worker terminated, lock operation can succeed because cleanup released it
CHECK(pthread_mutex_lock(&changed));
CHECK(pthread_mutex_destroy(&mutex));

printf("canceled; mutex released\n");

// not thread can still use these objects
CHECK(pthread_cond_destroy(&changed));
CHECK(pthread_mutex_destroy(&mutex));
```

## Problem 9
> Create three threads:
> A producer sends integers 1 through 6.
> A squarer receives each integer and sends its square.
> A collector prints the squares and returns their count and sum.
> 
> Use two one-slot channels: producer → squarer and squarer → collector. Senders wait when their channel is full. Receivers wait when it is empty.
> Propagate end-of-input through the pipeline, ensuring the final buffered value is processed before a receiver terminates.

1. model the two channels 
```C
typedef struct {
    long value; // single buffered value
    int full; // whether a value is waiting
    int closed; // whether any future value can arrive

    pthread_mutex_t mutex;
    pthread_cond_t can_read;
    pthread_cond_t can_write;
} Channel;

static Channel first_channel;
static Channel second_channel;
```
- connections are
    - first_channel
      - sender (producer) -> reciever (squarer)
    - second_channel
      - sender (squarer) -> reciever (collector)

2. send one value
```C
static void send_value(Channel *channel, long value) {
    CHECK(pthread_mutex_lock(&channel->mutex));

    // wait until previous value has been removed
    while(channel->full) {
        CHECK(pthread_cond_wait(
            &channel->can_write,
            &channel->mutex
        ));
    }
    // channel's sender must not send after closing it
    assert(!channel->closed);
    // store the valye and record that the slot is occupied
    channel->value = value;
    channel->full = 1;

    // reciever may now be able to proceed
    CHECK(pthread_cond_signal(&channel->can_read));
    CHECK(pthread_mutex_unlock(&channel->mutex));
}
```

3. recieve a value or detect drained closure
```C
static int recieve_value(Channeln*channel, long *value) {
    CHECK(pthread_mutex_lock(&channel->mutex));

    // wait only while no value is available AND another value could still arrive 
    while(!channel->full && !channel->closed) {
        CHECK(pthread_cond_wait(
            &channel->can_read,
            &channel->mutex
        ));
    }
    // if no value exists after loop, channel must be closed and is the permanent end of output
    if(!channel->full) {
        CHECK(pthread_mutex_unlock(&channel->mutex));
        return 0;
    }

    // copy out pending value even if channel is closed
    *value = channel->value;
    // removing the value frees slot
    channel->full = 0;

    CHECK(pthread_cond_signal(&channel->can_write));
    CHECK(pthread_mutex_unlock(&channel->mutex));

    return 1;
}
```

4. connect the stages and propagate closure
- closing channel records persistent state and notifies reciever
```C
static void close_channel(Channel *channel) {
    CHECK(pthread_mutex_lock(&channel->mutex));

    channel->closed = 1;

    // dont clear full here, reciever must drain any pending values
    CHECK(pthread_cond_broadcast(&channel->can_read));
    CHECK(pthread_mutex_unlock(&channel->mutex));
}
```
- producer sends its values and then closes first value
```C
for(long value = 1; value <= 6; ++values) {
    send_value(&first_channel, value);
}
close_channel(&first_channel);
```
- squarer then connects the two channels
```C
for(long value = 1; value <= 6)
```
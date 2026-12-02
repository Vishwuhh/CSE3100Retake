## FRQ Review
- Question 1
> Consider the following code. Does this lock prefer readers or writers, and why? w refers to writers and r refers to readers.
```C
status = pthread_mutex_lock(&rwl->mutex); // acquires the mutex and protects the shared state, but goes not establish reader/writer prefrrence
rwl->r_active = 0; // sets active reader state to zero (zero active readers)

if (rwl->r_wait > 0) { // first decision tree, if true, enters the readers branch
    status = pthread_cond_signal(&rwl->read); // signals readers conditional variable, and waking at lease on waiting reader

    if (status != 0) { // checks if signal fails
        pthread_mutex_unlock(&rwl->mutex); // unlocks mutex
        return status; // returns the error
    }
} else if (rwl->w_wait > 0) { // checks waiting writes only if the reader condition was false

    // this only happens when there is NO waiting readers, since even one being present would have it take priority
    status = pthread_cond_broadcast(&rwl->write);

    if (status != 0) {
        pthread_mutex_unlock(&rwl->mutex);
        return status;
    }
}

pthread_mutex_unlock(&rwl->mutex); // releases the mutex with no errors
```
- code favors readers because its checks **r_wait > 0 first** and signals a reader whenever any readers are waiting
  - writer notification is else if, and so is only considered when no readers are waiting so a continuous supply of waiting readers would lead to **writer starvation**

- Question 2
> When should you use a thread barrier?
- we should use it when every thread in a participating group needs to finish **before beginning the next phase of a program**

- Question 3
> Assume a thread is running thread(). Will the thread reurn or crash? Why? If it does return, what will it return?
```C
void task() {
    char *str = malloc(100); // allocates a pointer var str for a string the size of 100 bytes
    // writes the string with a max size of 100 bytes into the variable str
    snprintf(str, 100,
             "No amount of money every bought a second of time !!");
    pthread_exit(str); // terminates the calling thread and makes value in str available to thread that joins it
}

void *thread() {
    int *c = malloc(4); // creates pointer var c (holds address) and allocates 4 bytes in the heap for the thing c points to (an integer)
    task(); // enters executing the helper function

    // THESE DO NOT EXECUTE
    *c = 420;
    return c;
}
```
- if allocation succeeds, thread terminates at pthread_exit(str) in the helper function, and supplies the pointer to the heap-allocated message as the result
  - the last two lines of thread() is not read because it was exited after the helper was done 
  - string is valid unitl freed, while the allocation pointed to by c is leaked
## Coding Problem
> Write a C program from scratch that simulates a professor’s office hours using threads and synchronization.
> 
> The office has two student chairs. The professor helps one student at a time, while one other student may wait. A student who arrives when both chairs are occupied leaves for the day.
> 
> The professor can hold at most \(p\) consultations. Students who arrive after the available consultations are exhausted must leave.
>

Your program must:
  - Accept command-line arguments in the sample’s order: seed, \(n\), \(p\).
  - Call srand(seed).
  - Create one professor thread and \(n\) student threads.
  - Give students IDs from 1 through \(n\).
  - Simulate arrival delays using sleep(rand() % 5 + 1).
  - Use the two chairs as a buffer holding student IDs.
  - Have the professor wait when the office is empty.
  - Have admitted students notify the professor.
  - Simulate each consultation using sleep(3).
  - Print arrivals, departures, consultation starts and finishes, and the professor’s completion.
  - Move the waiting student forward when the current consultation ends.
  - Use mutexes and condition variables and free resources afterward.
  - Preserve arrival and consultation order.

### Solution
- use two elemenet FIFO buffer and reserve consultation for every admitted student 

- model chairs correctly
```C
chairs[0] // student being helped or is the next to be helped
chairs[1] // student that is waiting 
```
- would lead to 
  - removing the first student from buffer *before consultation ends* woudl allow two waiting students in addition to the student recieving help to be present
```C
occupied == 0 // empty office
occupied == 1 // one student is present
occupied == 2 // both chairs taken
```

- track completed and reserved consultations
```C
int completed = 0;
int occupied = 0;
int limit = p;
```
- students can only enter when **(completed + occupied) < limit**
  - we include occupied because every seated student already needs a consultation

- implement the student admissions decision
```C
pthread_mutex_lock(&mutex); // creates the mutex lock

if (completed + occupied >= limit) { // no more slots for visits
    printf("Student %d leaves because no more consultations today\n",
           id);
} else if (occupied == 2) { // all chairs are occupied
    printf("Student %d leaves because no chairs left to wait\n", id);
} else { // slots for vists AND unoccupied chairs
    chairs[occupied++] = id;
    printf("Student %d is waiting in the chair\n", id);

    pthread_cond_signal(&student_available); // signals that there is students available 

    while (!finished[id]) {
        pthread_cond_wait(&changed, &mutex);
    }
}

pthread_mutex_unlock(&mutex); // unlocks
```

- implement professor loop
```C
pthread_mutex_lock(&mutex);

while (completed < limit) {
    // waits for a student while arrivals remain possible
    while (occupied == 0 && !all_arrived) { // finshes when no more consultations are possible 
        pthread_cond_wait(&student_available, &mutex);
    }

    if (occupied == 0 && all_arrived) {
        break;
    }

    int id = chairs[0]; // selects the first student in the chair 

    printf("Professor is talking to student %d, consultation %d\n",
           id, completed + 1);

    pthread_mutex_unlock(&mutex); // allows student to arrive during the consultion
    sleep(3);
    pthread_mutex_lock(&mutex);

    printf("Professor is done talking to %d\n", id);

    ++completed;
    finished[id] = 1; // records the first student as finished with consultation

    --occupied;
    chairs[0] = occupied ? chairs[1] : 0;
    chairs[1] = 0; // preserves the FIFO order

    pthread_cond_broadcast(&changed); // allows students to recheck their own completion flags 
}

pthread_mutex_unlock(&mutex);
```
- **why should there be an all_arived flag?**
  - without end of arrivals condition, professor could wait for students that would never arrive

- give every student stable argument storage
```C
// in main

int *ids = malloc(n * sizeof *ids);

for (int i = 0; i < n; ++i) {
    ids[i] = i + 1;
    pthread_create(&students[i], NULL, student, &ids[i]);
}

int id = *(int*)arg; // each thread reads its own ID
```

- join before cleaning up
```C
for (int i = 0; i < n; ++i) {
    pthread_join(students[i], NULL);
}

pthread_join(professor_id, NULL);

free(ids);
free(students);
free(finished);

pthread_cond_destroy(&student_available);
pthread_cond_destroy(&changed);
pthread_mutex_destroy(&mutex);
```
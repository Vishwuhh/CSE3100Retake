#include <limits.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>

#define INITIAL_CAPACITY 100

typedef struct list {
    int64_t *values;
    int count;
    int capacity;

    pthread_mutex_t mutex; // lock
} list;

list *init(void) {
    list *l = malloc(sizeof(*l));
    if(l == NULL) {
        return NULL;
    }

    l->values = malloc(INITIAL_CAPACITY*sizeof(*l->values));
    if(l->values == NULL) {
        free(l);
        return NULL;
    }

    l->count = 0;
    l->capacity = INITIAL_CAPACITY;

    if(pthread_mutex_init(&l->mutex, NULL) != 0) {
        free(l->values);
        free(l);
        return NULL;
    }

    return l;
}

int append(list *l, int64_t value) {
    // error checking
    if(l == NULL) {
        return -1;
    }
    if(pthread_mutex_lock(&l->mutex) != 0) {
        return -1;
    }

    if(l->count == l->capacity) {
        if(l->capacity > INT_MAX / 2) {
            pthread_mutex_unlock(&l->mutex);
            return -1;
        }

        int new_capacity = l->capacity * 2;

        if((size_t)new_capacity > SIZE_MAX / sizeof(*l->values)) {
            pthread_mutex_unlock(&l->mutex);
            return -1;
        }

        int64_t *new_values = realloc(
            l->values, (size_t)new_capacity * sizeof(*l->values)
        );

        if(new_values == NULL) {
            pthread_mutex_unlock(&l->mutex);
            return -1;
        }

        l->values = new_values;
        l->capacity =new_capacity;
    }

    l->values[l->count] = value;
    l->count++;

    if (pthread_mutex_unlock(&l->mutex) == 0) {
        return 0;
    } else {
        return -1;
    }
}

static int resolve_index(const list *l, int index) {
    if (l->count == 0){
        return -1;
    }

    if (index < 0){
        index += l->count;
    }

    if (index < 0) {
        return -1;
    }

    if (index >= l->count){
        index = l->count - 1;
    }
    return index;
}

int get(list *l, int64_t index, int *out)
{
    if(l == NULL || out == NULL){
        return -1;
    }

    if(pthread_mutex_lock(&l->mutex) != 0){
        return -1;
    }

    index = resolve_index(l, index);
    
    int status = -1;

    if(index >= 0) {
        *out = l->values[index];
        status = 0;
    }

    if(pthread_mutex_unlock(&l->mutex) != 0){
        return -1;
    }

    return status;
}

int length(list *l) {
    if(l == NULL) {
        return -1;
    }

    if(pthread_mutex_lock(&l->mutex) != 0) {
        return -1;
    }

    int count = l->count;

    if(pthread_mutex_unlock(&l->mutex) != 0) {
        return -1;
    }

    return count;
}

int destroy(list *l) {
    if(l == NULL) {
        return -1;
    }

    if(pthread_murtex_destroy(&l->mutex) != 0) {
        return -1;
    }

    free(l->values);
    free(l);
    return 0;
}
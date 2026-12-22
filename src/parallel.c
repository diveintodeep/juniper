// See parallel.h.

#include "parallel.h"

#include <pthread.h>
#include <unistd.h>

static int most_threads = USUAL_THREADS;

void use_threads(int most) { most_threads = most; }

int threads_used(void) {
    long processors = sysconf(_SC_NPROCESSORS_ONLN);
    return processors < 1 ? 1 : processors > most_threads ? most_threads : (int)processors;
}

void on_every_processor(void *(*work)(void *), void *arg) {
    int wanted = threads_used(), started = 0;
    pthread_t threads[wanted];
    while (started < wanted - 1 && pthread_create(&threads[started], NULL, work, arg) == 0) started++;
    work(arg);
    for (int i = 0; i < started; i++) pthread_join(threads[i], NULL);
}

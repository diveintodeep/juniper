// Sharing work out among the processors of the machine.
#ifndef JUNIPER_PARALLEL_H
#define JUNIPER_PARALLEL_H

// On how many threads at most work is shared out, unless use_threads() says:
// more of them finish a frame sooner, but together they take more of the
// processors' time.
enum { USUAL_THREADS = 8 };

// Share work out among `most` threads at most from now on. Call it before
// any work is shared out.
void use_threads(int most);

// How many threads on_every_processor() runs: as many as the machine has
// processors, at most as many as use_threads() said.
int threads_used(void);

// Call `work(arg)` on threads_used() threads at once, this thread being one
// of them, and return when all have come back. The calls share the work out
// among themselves through `arg`. A thread that cannot be started leaves its
// part to the others.
void on_every_processor(void *(*work)(void *), void *arg);

#endif

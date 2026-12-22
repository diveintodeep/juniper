// A deck of choices dealt in a random order that the world's seed sets:
// every choice comes up once before any comes up again.
#ifndef JUNIPER_DECK_H
#define JUNIPER_DECK_H

#include "world.h"

enum { MOST_CHOICES = 32 };
typedef struct {
    int count, salt;         // how many choices, and what tells this deck's order from another's
    int dealt;               // so far
    int order[MOST_CHOICES]; // of this round
} Deck;

// The next choice of this round; a new round begins, shuffled again, when
// all have come up. A round never begins with `current`, the one that ended
// the round before.
static inline int deal(const World *w, Deck *d, int current) {
    int place = d->dealt % d->count;
    if (place == 0) {
        for (int k = 0; k < d->count; k++) d->order[k] = k;
        for (int k = d->count - 1; k > 0; k--) { // Fisher-Yates
            int other = (int)(hash(w, d->dealt + k, d->salt) * (k + 1));
            int held = d->order[k];
            d->order[k] = d->order[other];
            d->order[other] = held;
        }
        if (d->order[0] == current && d->count > 1) {
            d->order[0] = d->order[d->count - 1];
            d->order[d->count - 1] = current;
        }
    }
    d->dealt++;
    return d->order[place];
}

// Whether a round has just been dealt out, so that the next deal begins one.
static inline int round_over(const Deck *d) { return d->dealt % d->count == 0; }

// Leave what is left of this round undealt: the next deal begins a round.
static inline void end_round(Deck *d) { d->dealt += (d->count - d->dealt % d->count) % d->count; }

#endif

/* tt.h -- table de transposition. */
#ifndef LF_TT_H
#define LF_TT_H

#include "types.h"

typedef enum { TT_EXACT = 0, TT_LOWER = 1, TT_UPPER = 2 } TTFlag;

typedef struct {
    uint64_t key;
    Move best_move;
    int16_t score;
    int8_t depth;
    uint8_t flag;
} TTEntry;

/* Alloue la table (seul malloc du moteur). false si echec. */
bool tt_init(size_t megabytes);
void tt_free(void);
void tt_clear(void);
bool tt_probe(uint64_t key, TTEntry *out);
void tt_store(uint64_t key, Move best, int score, int depth, TTFlag flag);

#endif /* LF_TT_H */

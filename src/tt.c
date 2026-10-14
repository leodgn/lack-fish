#include "tt.h"

#include <stdlib.h>
#include <string.h>

static TTEntry *table     = NULL;
static size_t entry_count = 0;

bool tt_init(size_t megabytes) {
    tt_free();
    size_t bytes = megabytes * 1024u * 1024u;
    entry_count  = bytes / sizeof(TTEntry);
    if (entry_count == 0) return false;
    table = calloc(entry_count, sizeof(TTEntry));
    if (table == NULL) {
        entry_count = 0;
        return false;
    }
    return true;
}

void tt_free(void) {
    free(table);
    table       = NULL;
    entry_count = 0;
}

void tt_clear(void) {
    if (table) memset(table, 0, entry_count * sizeof(TTEntry));
}

bool tt_probe(uint64_t key, TTEntry *out) {
    if (!table) return false;
    const TTEntry *e = &table[key % entry_count];
    if (e->key != key) return false;
    *out = *e;
    return true;
}

void tt_store(uint64_t key, Move best, int score, int depth, TTFlag flag) {
    if (!table) return;
    TTEntry *e = &table[key % entry_count];
    /* TODO(@dev-C2) phase 3 : politique de remplacement (profondeur, age). */
    e->key       = key;
    e->best_move = best;
    e->score     = (int16_t)score;
    e->depth     = (int8_t)depth;
    e->flag      = (uint8_t)flag;
}

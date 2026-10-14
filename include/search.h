/* search.h -- recherche alpha-beta. */
#ifndef LF_SEARCH_H
#define LF_SEARCH_H

#include "types.h"

typedef struct {
    int depth;            /* profondeur max, 0 = illimite  */
    uint64_t movetime_ms; /* budget temps, 0 = illimite     */
    uint64_t nodes_limit; /* 0 = illimite                   */
} SearchLimits;

typedef struct {
    Move best_move;
    int score; /* centipions, point de vue du trait */
    int depth;
    uint64_t nodes;
    uint64_t time_ms;
} SearchResult;

void search_init(void);
SearchResult search_run(const Position *pos, const SearchLimits *limits);
/* Demande l'arret de la recherche en cours (commande UCI "stop"). */
void search_stop(void);

#endif /* LF_SEARCH_H */

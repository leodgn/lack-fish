/* movegen.h -- generation des coups. */
#ifndef LF_MOVEGEN_H
#define LF_MOVEGEN_H

#include "types.h"

static inline void movelist_clear(MoveList *list) {
    list->count = 0;
}
static inline void movelist_add(MoveList *list, Move m) {
    if (list->count < MAX_MOVES) list->moves[list->count++] = m;
}

/* Tous les coups pseudo-legaux (le roi peut rester en echec : a filtrer
 * avec board_do_move, qui renvoie false dans ce cas). */
void movegen_pseudo_legal(const Position *pos, MoveList *list);

/* Uniquement les captures et promotions (pour la quiescence search). */
void movegen_captures(const Position *pos, MoveList *list);

/* Coups strictement legaux. Pratique pour les tests et l'UCI. */
void movegen_legal(const Position *pos, MoveList *list);

#endif /* LF_MOVEGEN_H */

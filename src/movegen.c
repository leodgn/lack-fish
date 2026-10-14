#include "movegen.h"

#include "bitboard.h"
#include "board.h"

void movegen_pseudo_legal(const Position *pos, MoveList *list) {
    (void)pos;
    movelist_clear(list); /* TODO(@dev-C1 / @dev-C2) phase 1 */
}

void movegen_captures(const Position *pos, MoveList *list) {
    (void)pos;
    movelist_clear(list); /* TODO phase 3 */
}

void movegen_legal(const Position *pos, MoveList *list) {
    MoveList pseudo;
    movegen_pseudo_legal(pos, &pseudo);
    movelist_clear(list);
    for (int i = 0; i < pseudo.count; i++) {
        Position next;
        if (board_do_move(pos, pseudo.moves[i], &next)) movelist_add(list, pseudo.moves[i]);
    }
}

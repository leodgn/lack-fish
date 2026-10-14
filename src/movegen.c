#include "movegen.h"

#include "attacks.h"
#include "board.h"

/* Squelette de la boucle de generation, a completer en phase 1.
 *
 * Le motif mailbox 10x12, pour toute piece non-pion :
 *
 *   for (int d = 0; d < DIR_COUNT[pt]; d++) {
 *       const int dir = DIR_TABLE[pt][d];
 *       for (Square to = square_offset(from, dir);; to = square_offset(to, dir)) {
 *           Piece target = pos->board[to];
 *           if (target == OFFBOARD) break;             <-- LE test de bord
 *           if (target == EMPTY) {
 *               movelist_add(list, move_make(from, to, MF_QUIET));
 *               if (!PIECE_SLIDES[pt]) break;          <-- cavalier, roi
 *               continue;
 *           }
 *           if (piece_color(target) != us)
 *               movelist_add(list, move_make(from, to, MF_CAPTURE));
 *           break;                                     <-- rayon bloque
 *       }
 *   }
 */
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

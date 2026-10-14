#include "eval.h"

#include "types.h"

/* Valeurs materielles en centipions. TODO(@echecs) a affiner. */
static const int piece_value[NB_PIECE_TYPES] = {100, 320, 330, 500, 900, 0};

int eval_position(const Position *pos) {
    int score = 0;

    for (int rank = 0; rank < 8; rank++) {
        for (int file = 0; file < 8; file++) {
            Piece p = pos->board[square_make(file, rank)];
            if (!piece_is_real(p)) continue;
            int v = piece_value[piece_type(p)];
            score += piece_color(p) == WHITE ? v : -v;
        }
    }

    /* TODO(@echecs) phase 2 : tables piece-case, structure de pions,
     * securite du roi, mobilite. */
    return pos->side_to_move == WHITE ? score : -score;
}

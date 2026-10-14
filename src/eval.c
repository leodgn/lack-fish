#include "eval.h"

#include "bitboard.h"

/* Valeurs materielles en centipions. TODO(@dev-echecs) a affiner. */
static const int piece_value[NB_PIECE_TYPES] = {100, 320, 330, 500, 900, 0};

int eval_position(const Position *pos) {
    int score = 0;
    for (int pt = 0; pt < NB_PIECE_TYPES; pt++) {
        score += piece_value[pt] * bb_popcount(pos->pieces[WHITE][pt]);
        score -= piece_value[pt] * bb_popcount(pos->pieces[BLACK][pt]);
    }
    /* TODO(@dev-echecs) phase 2 : tables piece-case, structure de pions,
     * securite du roi, mobilite. */
    return pos->side_to_move == WHITE ? score : -score;
}

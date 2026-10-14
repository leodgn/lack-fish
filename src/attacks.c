#include "attacks.h"

const int DIR_KNIGHT[8] = {-21, -19, -12, -8, 8, 12, 19, 21};
const int DIR_KING[8]   = {-11, -10, -9, -1, 1, 9, 10, 11};
const int DIR_BISHOP[4] = {-11, -9, 9, 11};
const int DIR_ROOK[4]   = {-10, -1, 1, 10};
const int DIR_QUEEN[8]  = {-11, -10, -9, -1, 1, 9, 10, 11};

const int DIR_COUNT[NB_PIECE_TYPES] = {
    [PAWN] = 0, [KNIGHT] = 8, [BISHOP] = 4, [ROOK] = 4, [QUEEN] = 8, [KING] = 8,
};

const int *const DIR_TABLE[NB_PIECE_TYPES] = {
    [PAWN] = NULL,     [KNIGHT] = DIR_KNIGHT, [BISHOP] = DIR_BISHOP,
    [ROOK] = DIR_ROOK, [QUEEN] = DIR_QUEEN,   [KING] = DIR_KING,
};

const bool PIECE_SLIDES[NB_PIECE_TYPES] = {
    [PAWN] = false, [KNIGHT] = false, [BISHOP] = true,
    [ROOK] = true,  [QUEEN] = true,   [KING] = false,
};

const int DIR_PAWN_CAPTURE[NB_COLORS][2] = {
    [WHITE] = {9, 11},
    [BLACK] = {-11, -9},
};

Square attacks_king_square(const Position *pos, Color c) {
    const Piece king = piece_make(c, KING);
    for (int rank = 0; rank < 8; rank++)
        for (int file = 0; file < 8; file++) {
            Square sq = square_make(file, rank);
            if (pos->board[sq] == king) return sq;
        }
    return SQ_NONE;
}

bool attacks_square(const Position *pos, Square sq, Color by) {
    /* Pions : on remonte les directions de capture a l'envers. Si un pion
     * blanc attaque sq, il se trouve en sq - 9 ou sq - 11. */
    for (int i = 0; i < 2; i++) {
        Square from = square_offset(sq, -DIR_PAWN_CAPTURE[by][i]);
        if (pos->board[from] == piece_make(by, PAWN)) return true;
    }

    /* Cavalier et roi : destinations directes. */
    for (int i = 0; i < 8; i++) {
        if (pos->board[square_offset(sq, DIR_KNIGHT[i])] == piece_make(by, KNIGHT)) return true;
        if (pos->board[square_offset(sq, DIR_KING[i])] == piece_make(by, KING)) return true;
    }

    /* Glissantes : on suit chaque rayon depuis sq jusqu'a rencontrer une
     * piece ou la bordure. La premiere piece rencontree attaque sq si elle
     * est du bon camp et du bon type. */
    for (int i = 0; i < 8; i++) {
        const int dir       = DIR_QUEEN[i];
        const bool diagonal = (dir == -11 || dir == -9 || dir == 9 || dir == 11);
        for (Square to = square_offset(sq, dir);; to = square_offset(to, dir)) {
            Piece p = pos->board[to];
            if (p == OFFBOARD) break;
            if (p == EMPTY) continue;
            if (piece_color(p) == by) {
                PieceType pt = piece_type(p);
                if (pt == QUEEN) return true;
                if (diagonal && pt == BISHOP) return true;
                if (!diagonal && pt == ROOK) return true;
            }
            break; /* une piece bloque le rayon, quelle qu'elle soit */
        }
    }

    return false;
}

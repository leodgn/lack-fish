/* bitboard.h -- primitives sur les Bitboard et tables d'attaque. */
#ifndef LF_BITBOARD_H
#define LF_BITBOARD_H

#include "types.h"

#define FILE_A_BB 0x0101010101010101ULL
#define RANK_1_BB 0x00000000000000FFULL

static inline Bitboard bb_square(Square sq) {
    return 1ULL << sq;
}
static inline bool bb_test(Bitboard b, Square s) {
    return (b >> s) & 1ULL;
}
static inline Bitboard bb_set(Bitboard b, Square s) {
    return b | (1ULL << s);
}
static inline Bitboard bb_clear(Bitboard b, Square s) {
    return b & ~(1ULL << s);
}
static inline int bb_popcount(Bitboard b) {
    return __builtin_popcountll(b);
}
/* Indice du bit de poids faible. b doit etre non nul. */
static inline Square bb_lsb(Bitboard b) {
    return (Square)__builtin_ctzll(b);
}
/* Retire et renvoie le bit de poids faible. Boucle typique :
 *   while (bb) { Square sq = bb_pop_lsb(&bb); ... }
 */
static inline Square bb_pop_lsb(Bitboard *b) {
    Square sq = bb_lsb(*b);
    *b &= *b - 1;
    return sq;
}

static inline Square square_make(int file, int rank) {
    return (Square)(rank * 8 + file);
}
static inline int square_file(Square sq) {
    return sq & 7;
}
static inline int square_rank(Square sq) {
    return sq >> 3;
}

/* A appeler une fois au demarrage : remplit les tables d'attaque. */
void bitboard_init(void);

/* Attaques, sans tenir compte du camp occupant la case d'arrivee. */
Bitboard bb_pawn_attacks(Color c, Square sq);
Bitboard bb_knight_attacks(Square sq);
Bitboard bb_king_attacks(Square sq);
Bitboard bb_bishop_attacks(Square sq, Bitboard occupied);
Bitboard bb_rook_attacks(Square sq, Bitboard occupied);
Bitboard bb_queen_attacks(Square sq, Bitboard occupied);

void bb_print(Bitboard b);

#endif /* LF_BITBOARD_H */

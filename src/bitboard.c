#include "bitboard.h"

#include <stdio.h>

/* TODO(@dev-C1) phase 1 : remplir ces tables dans bitboard_init(). */
static Bitboard pawn_attacks[NB_COLORS][NB_SQUARES];
static Bitboard knight_attacks[NB_SQUARES];
static Bitboard king_attacks[NB_SQUARES];

void bitboard_init(void) {
    /* TODO : pour chaque case, calculer les cases atteintes en verifiant
     * qu'on ne depasse pas sur la colonne opposee (clipping fichier). */
}

Bitboard bb_pawn_attacks(Color c, Square sq) {
    return pawn_attacks[c][sq];
}
Bitboard bb_knight_attacks(Square sq) {
    return knight_attacks[sq];
}
Bitboard bb_king_attacks(Square sq) {
    return king_attacks[sq];
}

Bitboard bb_bishop_attacks(Square sq, Bitboard occupied) {
    (void)sq;
    (void)occupied;
    return 0ULL; /* TODO : rayons glissants, puis magic bitboards */
}

Bitboard bb_rook_attacks(Square sq, Bitboard occupied) {
    (void)sq;
    (void)occupied;
    return 0ULL; /* TODO */
}

Bitboard bb_queen_attacks(Square sq, Bitboard occupied) {
    return bb_bishop_attacks(sq, occupied) | bb_rook_attacks(sq, occupied);
}

void bb_print(Bitboard b) {
    for (int rank = 7; rank >= 0; rank--) {
        printf("%d  ", rank + 1);
        for (int file = 0; file < 8; file++)
            putchar(bb_test(b, square_make(file, rank)) ? 'X' : '.');
        putchar('\n');
    }
    printf("\n   abcdefgh\n");
}

/* attacks.h -- directions de deplacement et detection d'attaque.
 *
 * Toute la geometrie du plateau est ici : en mailbox 10x12 il n'y a pas de
 * table d'attaque a precalculer, les offsets suffisent.
 *
 *   +1  = une colonne a droite      +10 = une rangee vers le haut
 *   +11 = diagonale haut-droite     +9  = diagonale haut-gauche
 */
#ifndef LF_ATTACKS_H
#define LF_ATTACKS_H

#include "types.h"

/* Pieces sautantes : destinations a tester une par une. */
extern const int DIR_KNIGHT[8]; /* +-8, +-12, +-19, +-21 */
extern const int DIR_KING[8];   /* +-1, +-9, +-10, +-11  */

/* Pieces glissantes : directions a suivre jusqu'a OFFBOARD ou une piece. */
extern const int DIR_BISHOP[4]; /* +-9, +-11   */
extern const int DIR_ROOK[4];   /* +-1, +-10   */
extern const int DIR_QUEEN[8];  /* les deux    */

/* Nombre de directions par type de piece ; 0 pour le pion, qui a ses
 * propres regles (poussee != capture). */
extern const int DIR_COUNT[NB_PIECE_TYPES];
/* Table indexee par PieceType, NULL pour le pion. */
extern const int *const DIR_TABLE[NB_PIECE_TYPES];
/* true si la piece glisse (fou, tour, dame). */
extern const bool PIECE_SLIDES[NB_PIECE_TYPES];

/* Sens de la poussee des pions : +10 pour les blancs, -10 pour les noirs. */
static inline int pawn_push_dir(Color c) {
    return c == WHITE ? 10 : -10;
}
/* Les deux directions de capture d'un pion. */
extern const int DIR_PAWN_CAPTURE[NB_COLORS][2];

/* Rangee de depart des pions (pour la poussee double) et rangee de
 * promotion, exprimees en rank 0..7. */
static inline int pawn_start_rank(Color c) {
    return c == WHITE ? 1 : 6;
}
static inline int pawn_promo_rank(Color c) {
    return c == WHITE ? 7 : 0;
}

/* true si sq est attaquee par au moins une piece du camp `by`.
 * Ne tient pas compte du trait ni de la legalite : c'est une question
 * purement geometrique. */
bool attacks_square(const Position *pos, Square sq, Color by);

/* Case du roi du camp c, SQ_NONE s'il n'y en a pas (positions de test). */
Square attacks_king_square(const Position *pos, Color c);

#endif /* LF_ATTACKS_H */

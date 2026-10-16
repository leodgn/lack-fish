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

/* Les tables ci-dessous sont des DIRECTIONS, pas des destinations : un fou
 * a 4 directions et jusqu'a 13 cases. C'est PIECE_SLIDES qui dit s'il faut
 * repeter l'offset ou s'arreter apres un cran.
 *
 * Elles sont `extern` parce qu'un header est inclus par plusieurs .c : une
 * definition ici donnerait "multiple definition" au link. La definition est
 * dans attacks.c, avec des initialiseurs constants, donc elles sont remplies
 * avant le demarrage du programme -- il n'y a aucun init a appeler.
 *
 * Pieces sautantes : les offsets sont directement les destinations. */
extern const int DIR_KNIGHT[8]; /* +-8, +-12, +-19, +-21 */
extern const int DIR_KING[8];   /* +-1, +-9, +-10, +-11  */

/* Pieces glissantes : offsets a repeter jusqu'a OFFBOARD ou une piece. */
extern const int DIR_BISHOP[4]; /* +-9, +-11   */
extern const int DIR_ROOK[4];   /* +-1, +-10   */
extern const int DIR_QUEEN[8];  /* les deux    */

/* Les trois tables suivantes s'indexent par PieceType et repondent aux
 * trois questions de la boucle de generation, pour la meme piece :
 *
 *     const PieceType pt = piece_type(pos->board[from]);
 *     DIR_TABLE[pt]    ou aller
 *     DIR_COUNT[pt]    combien de directions
 *     PIECE_SLIDES[pt] un cran, ou un rayon entier
 *
 * Le PION vaut 0 / NULL / false dans les trois : il n'a pas de table car
 * sa poussee et sa capture ne vont pas dans les memes directions. Il se
 * traite a part, et dereferencer DIR_TABLE[PAWN] est un crash. */
extern const int DIR_COUNT[NB_PIECE_TYPES];
extern const int *const DIR_TABLE[NB_PIECE_TYPES];
extern const bool PIECE_SLIDES[NB_PIECE_TYPES];

/* ---- Pions : geometrie dependante de la couleur ----------------------
 *
 * Sens de la poussee : +10 pour les blancs (une rangee vers le haut), -10
 * pour les noirs. Une poussee double est donc 2 * pawn_push_dir(c). */
static inline int pawn_push_dir(Color c) {
  return c == WHITE ? 10 : -10;
}
/* Les deux diagonales de capture d'un pion, a prendre dans le sens de la
 * marche : {9, 11} pour les blancs, {-11, -9} pour les noirs.
 *
 * Une case d'arrivee hors plateau vaut OFFBOARD, donc aucun test de colonne
 * n'est necessaire : un pion en a2 qui tente la diagonale gauche tombe sur
 * la bordure, pas en h2.
 *
 * Pour savoir si un pion ATTAQUE une case donnee, on remonte l'offset :
 * attacks_square applique -DIR_PAWN_CAPTURE[by][i] depuis la case cible. */
extern const int DIR_PAWN_CAPTURE[NB_COLORS][2];

/* Rangee de depart (seule rangee d'ou la poussee double est permise) et
 * rangee de promotion, en rank 0..7 comme square_rank. Rangee 1 et 7 pour
 * les blancs, 6 et 0 pour les noirs. */
static inline int pawn_start_rank(Color c) {
  return c == WHITE ? 1 : 6;
}
static inline int pawn_promo_rank(Color c) {
  return c == WHITE ? 7 : 0;
}

/* ---- Detection d'attaque --------------------------------------------- */

/* true si au moins une piece du camp `by` attaque la case sq.
 *
 * Purement geometrique : ne tient compte ni du trait, ni du fait que la
 * piece attaquante serait clouee, ni de la legalite de quoi que ce soit.
 * "Attaquer" inclut une case occupee par n'importe quel camp, y compris une
 * piece du camp `by` lui-meme (c'est ce qu'on veut pour la defense).
 *
 * sq peut etre n'importe quelle case reelle, occupee ou vide. Methode : on
 * part de sq et on remonte chaque geometrie a l'envers, ce qui coute 8
 * rayons et une poignee de tests au lieu d'un parcours des 64 cases.
 *
 * Les trois usages :
 *   - echec            : attacks_square(pos, case_du_roi, camp_adverse)
 *   - legalite du roque : aucune des cases traversees ne doit etre attaquee
 *   - securite du roi (eval) */
bool attacks_square(const Position *pos, Square sq, Color by);

/* Case du roi du camp c, en parcourant les 64 cases.
 * Renvoie SQ_NONE s'il n'y a pas de roi -- ca n'arrive pas dans une vraie
 * partie (board_is_valid l'interdit), mais les tests construisent des
 * positions partielles. board[SQ_NONE] vaut OFFBOARD, donc un resultat non
 * verifie reste inoffensif si on le passe a attacks_square.
 *
 * Si deux rois du meme camp sont presents, renvoie le premier trouve. */
Square attacks_king_square(const Position *pos, Color c);

#endif /* LF_ATTACKS_H */

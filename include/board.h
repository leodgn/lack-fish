/* board.h -- construction, affichage et mise a jour d'une Position. */
#ifndef LF_BOARD_H
#define LF_BOARD_H

#include "types.h"

#define FEN_START "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

void board_clear(Position *pos);

/* Renvoie true si la FEN est valide ; pos n'est pas modifiee sinon. */
bool board_from_fen(Position *pos, const char *fen);

/* Ecrit la FEN de pos dans buf (taille >= 100). */
void board_to_fen(const Position *pos, char *buf, size_t size);

void board_print(const Position *pos);

/* Type de piece sur sq pour le camp c, NO_PIECE_TYPE si vide. */
PieceType board_piece_on(const Position *pos, Color c, Square sq);

/* True si sq est attaquee par au moins une piece du camp by. */
bool board_is_square_attacked(const Position *pos, Square sq, Color by);

/* True si le camp c a son roi en echec. */
bool board_in_check(const Position *pos, Color c);

/* Ecrit un coup en notation UCI ("e2e4", "e7e8q") dans buf (taille >= 6). */
void move_to_uci(Move m, char *buf);

/* Recalcule occupancy[] et all a partir de pieces[][]. */
void board_refresh_occupancy(Position *pos);

/* COPY-MAKE : ecrit dans *out la position apres m, sans toucher a *pos.
 * Renvoie false si le coup laisse son propre roi en echec (coup illegal). */
bool board_do_move(const Position *pos, Move m, Position *out);

#endif /* LF_BOARD_H */

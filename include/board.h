/* board.h -- construction, affichage et mise a jour d'une Position. */
#ifndef LF_BOARD_H
#define LF_BOARD_H

#include "types.h"

#define FEN_START "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

/* Vide le plateau : bordure a OFFBOARD, 64 cases reelles a EMPTY.
 * A appeler avant toute construction manuelle d'une Position. */
void board_clear(Position *pos);

/* Renvoie true si la FEN est valide ; pos n'est pas modifiee sinon. */
bool board_from_fen(Position *pos, const char *fen);

/* Ecrit la FEN de pos dans buf. Renvoie la longueur de la FEN sans le
 * '\0' final, selon la convention de snprintf : une valeur >= size
 * signifie que le resultat a ete tronque. Un buffer de 100 suffit
 * toujours. */
int board_to_fen(const Position *pos, char *buf, size_t size);

void board_print(const Position *pos);

/* Ecrit un coup en notation UCI ("e2e4", "e7e8q") dans buf (taille >= 6). */
void move_to_uci(Move m, char *buf);

/* True si le camp c a son roi en echec. */
bool board_in_check(const Position *pos, Color c);

/* COPY-MAKE : ecrit dans *out la position apres m, sans toucher a *pos.
 * Renvoie false si le coup laisse son propre roi en echec (coup illegal),
 * auquel cas le contenu de *out n'est pas exploitable. */
bool board_do_move(const Position *pos, Move m, Position *out);

/* Verification de coherence interne (bordure intacte, un roi par camp).
 * Utilisee par les tests et les assertions de debug. */
bool board_is_valid(const Position *pos);

#endif /* LF_BOARD_H */

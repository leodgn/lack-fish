#ifndef LF_GUI_BRIDGE_H
#define LF_GUI_BRIDGE_H

#include <stdbool.h>

/* file et rank de 0 a 7, comme dans types.h. Aucun type du moteur ici :
 * ce header est inclus a cote de raylib.h. */

void bridge_init(void);                        /* zobrist_init, search_init, position de depart */

/* Piece sur une case, en lettre FEN ('P', 'n'...), ou '\0' si vide. */
char bridge_piece_at(int file, int rank);

#endif
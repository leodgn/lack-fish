/* perft.h -- compte les feuilles de l'arbre a profondeur fixe.
 * C'est LE test de correction de la generation de coups. */
#ifndef LF_PERFT_H
#define LF_PERFT_H

#include "types.h"

uint64_t perft(const Position *pos, int depth);

/* Affiche le compte par coup de la racine ("divide"), comme
 * `go perft N` de Stockfish. Renvoie le total. */
uint64_t perft_divide(const Position *pos, int depth);

#endif /* LF_PERFT_H */

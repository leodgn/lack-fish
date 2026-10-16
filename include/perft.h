/* perft.h -- compte les feuilles de l'arbre a profondeur fixe.
 * C'est LE test de correction de la generation de coups.
 *
 * Perft(profondeur) est le nombre de positions legales atteignables en
 * exactement ce nombre de demi-coups. La valeur ne depend que des regles
 * des echecs, donc elle est comparable aux tables de reference et au
 * `go perft N` de n'importe quel autre moteur. Un seul coup genere en trop
 * ou en moins, et le total differe : aucune erreur de generation ne passe
 * inapercue.
 *
 * Valeurs de reference : <https://www.chessprogramming.org/Perft_Results>.
 * Elles sont dans tests/ et ON NE LES MODIFIE JAMAIS pour faire passer un
 * test -- c'est le test qui a raison.
 *
 * Methode de debug quand un total est faux : comparer perft_divide avec
 * celui d'un moteur de reference sur la MEME position, reperer le coup dont
 * le compte differe, descendre dedans, recommencer. Trois niveaux suffisent
 * presque toujours a isoler la regle mal implementee.
 *
 * PRECONDITION : zobrist_init() appele (voir board.h).
 */
#ifndef LF_PERFT_H
#define LF_PERFT_H

#include "types.h"

/* Nombre de feuilles legales a la profondeur donnee. depth == 0 renvoie 1
 * (la position elle-meme). Ne compte pas les noeuds internes, et ne s'arrete
 * pas sur un mat : une position sans coup legal contribue simplement 0.
 *
 * Croissance exponentielle : environ x30 par niveau depuis la position de
 * depart (depth 6 = 119 060 324). Au-dela de 6 ou 7, prevoir le temps. */
uint64_t perft(const Position *pos, int depth);

/* Affiche sur stdout le compte par coup de la racine ("divide"), un coup
 * UCI par ligne, puis le total -- le meme format que `go perft N` de
 * Stockfish, pour pouvoir comparer les deux sorties directement.
 * Renvoie le total. */
uint64_t perft_divide(const Position *pos, int depth);

#endif /* LF_PERFT_H */

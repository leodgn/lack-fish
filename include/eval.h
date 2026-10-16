/* eval.h -- evaluation statique.
 *
 * Donne un score a une position SANS jouer de coup : c'est la feuille de
 * l'arbre de recherche. Ne detecte donc ni mat ni pat, qui sont l'affaire
 * de la recherche (une position sans coup legal).
 */
#ifndef LF_EVAL_H
#define LF_EVAL_H

#include "types.h"

/* Score d'un mat. Un mat a la distance d est note EVAL_MATE - d, pour qu'un
 * mat en 2 soit prefere a un mat en 5 : sans ca le moteur voit le mat et ne
 * le joue jamais. */
#define EVAL_MATE 30000
/* Borne au-dela de tout score reel, pour initialiser une fenetre
 * alpha-beta. Choisi strictement superieur a EVAL_MATE, et assez bas pour
 * que -EVAL_INFINITE ne deborde pas. */
#define EVAL_INFINITE 31000

/* Score en centipions (100 = un pion) du point de vue de pos->side_to_move :
 * positif = le camp AU TRAIT est mieux. Cette convention est ce qui permet
 * au negamax de se contenter d'une negation a chaque niveau ; evaluer "du
 * point de vue des blancs" casserait la recherche.
 *
 * Fonction pure : ne modifie pas *pos et ne depend d'aucun etat global. */
int eval_position(const Position *pos);

#endif /* LF_EVAL_H */

/* movegen.h -- generation des coups.
 *
 * Trois generateurs, qui se distinguent par ce qu'ils filtrent :
 *
 *   movegen_pseudo_legal   tout, sans verifier l'echec    -> code chaud
 *   movegen_captures       captures et promotions         -> quiescence
 *   movegen_legal          uniquement les coups legaux    -> tests, UCI
 *
 * Tous les trois ecrasent le contenu de `list` (movelist_clear en entree) et
 * ne generent que pour pos->side_to_move. L'ordre des coups produits n'est
 * pas specifie : le tri est le travail de la recherche (phase 3).
 */
#ifndef LF_MOVEGEN_H
#define LF_MOVEGEN_H

#include "types.h"

/* Vide la liste. A appeler avant d'y ajouter quoi que ce soit : une
 * MoveList declaree sur la pile n'est pas initialisee. */
static inline void movelist_clear(MoveList *list) {
  list->count = 0;
}
/* Ajoute un coup. Au-dela de MAX_MOVES (256) les coups sont SILENCIEUSEMENT
 * ignores plutot que de deborder du tableau : ca ne peut pas arriver aux
 * echecs (maximum connu 218), et si ca arrivait on prefere perdre des coups
 * qu'ecraser la pile. */
static inline void movelist_add(MoveList *list, Move m) {
  if (list->count < MAX_MOVES) list->moves[list->count++] = m;
}

/* Tous les coups PSEUDO-LEGAUX du camp au trait : les coups corrects du
 * point de vue de la geometrie et des regles de deplacement, sans verifier
 * que le roi ne reste pas en echec. Contient donc des coups illegaux :
 * piece clouee qui bouge, roi qui ne pare pas un echec.
 *
 * Ce filtre-la est le travail de board_do_move, qui renvoie false sur un
 * coup illegal. Le motif d'appel :
 *
 *     movegen_pseudo_legal(pos, &list);
 *     for (int i = 0; i < list.count; i++) {
 *         Position next;
 *         if (!board_do_move(pos, list.moves[i], &next)) continue;
 *         ... exploiter next ...
 *     }
 *
 * C'est la fonction du code chaud (perft, recherche) precisement parce
 * qu'elle ne filtre pas : l'appelant a de toute facon besoin du
 * board_do_move pour descendre d'un niveau, donc il ne le paie qu'une
 * fois. Et sous alpha-beta, une coupure fait abandonner la position apres
 * quelques coups : trier les 30 autres par legalite serait perdu.
 *
 * EN REVANCHE, deux regles ne sont PAS verifiables apres coup et doivent
 * etre traitees ici, car board_do_move ne regarde que la position finale :
 *   - on ne roque pas en etant en echec ;
 *   - on ne roque pas en traversant une case attaquee.
 * Le reste de la legalite du roque (droits, cases vides) est aussi ici. */
void movegen_pseudo_legal(const Position *pos, MoveList *list);

/* Uniquement les captures et les promotions, pseudo-legales au meme titre
 * que ci-dessus. Les promotions sans capture sont incluses : elles changent
 * le materiel, donc la recherche de quiescence doit les voir.
 * Sous-ensemble strict de movegen_pseudo_legal. */
void movegen_captures(const Position *pos, MoveList *list);

/* Coups STRICTEMENT legaux : les pseudo-legaux filtres par board_do_move.
 *
 * Pratique, mais pas gratuit : il genere les pseudo-legaux dans une liste
 * temporaire, appelle board_do_move sur chacun et JETTE les positions
 * obtenues. Un appelant qui a besoin des positions filles les recalculera,
 * soit deux fois le do_move et deux MoveList sur la pile. A reserver aux
 * tests, a l'UCI et au debug ; dans la recherche et dans perft on utilise
 * movegen_pseudo_legal.
 *
 * list.count == 0 signifie mat ou pat ; board_in_check departage. */
void movegen_legal(const Position *pos, MoveList *list);

#endif /* LF_MOVEGEN_H */

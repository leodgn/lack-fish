/* tt.h -- table de transposition.
 *
 * Cache des positions deja analysees, indexe par cle de Zobrist : le meme
 * materiel atteint par des ordres de coups differents donne la meme
 * position, donc le meme travail, qu'on evite de refaire.
 *
 * Etat global, une seule table par processus. Toutes les fonctions sont
 * SANS EFFET (et tt_probe renvoie false) si tt_init n'a pas reussi : le
 * moteur tourne alors plus lentement sans planter. Il ne joue pas
 * forcement pareil pour autant -- a budget de temps egal, moins de cache
 * veut dire moins de profondeur, donc un autre coup.
 */
#ifndef LF_TT_H
#define LF_TT_H

#include "types.h"

/* Nature du score stocke, qui depend de la fenetre alpha-beta au moment ou
 * il a ete trouve :
 *   TT_EXACT  score exact, la recherche a vu tous les coups
 *   TT_LOWER  borne inferieure (coupure beta) : le vrai score est >= score
 *   TT_UPPER  borne superieure (aucun coup n'a ameliore alpha) : vrai <=
 * Utiliser un score sans regarder son flag fait jouer des coups absurdes :
 * une borne n'est pas une evaluation. */
typedef enum { TT_EXACT = 0, TT_LOWER = 1, TT_UPPER = 2 } TTFlag;

/* 16 octets, pour que plusieurs entrees tiennent dans une ligne de cache.
 * D'ou les types reduits : le score est tronque en int16_t (suffisant,
 * EVAL_INFINITE vaut 31000) et la profondeur en int8_t. */
typedef struct {
  uint64_t key;   /* cle complete : sert a detecter les collisions d'index */
  Move best_move; /* meilleur coup trouve, utile meme si le score est
                   * inutilisable -- c'est le premier a essayer au tri */
  int16_t score;
  int8_t depth; /* profondeur a laquelle le score a ete obtenu : un score
                 * trouve moins profond que la recherche en cours ne peut
                 * pas etre reutilise tel quel */
  uint8_t flag; /* un TTFlag */
} TTEntry;

/* Alloue la table (le seul malloc du moteur). Renvoie false si l'allocation
 * echoue ou si la taille demandee est trop petite pour une entree.
 * Libere la table precedente s'il y en avait une : appelable plusieurs fois
 * (commande UCI "setoption name Hash"), au prix de tout le contenu. */
bool tt_init(size_t megabytes);

/* Libere la table. Appelable sans tt_init prealable, et deux fois de suite,
 * sans rien casser. */
void tt_free(void);

/* Remet toutes les entrees a zero en gardant la table allouee. Entre deux
 * parties : les scores d'une autre partie ne sont pas faux, mais ils
 * encombrent. */
void tt_clear(void);

/* Cherche la position de cle `key`. Renvoie true et recopie l'entree dans
 * *out si elle est presente, false sinon (sans toucher a *out).
 *
 * true signifie seulement "cette position a deja ete analysee, a une
 * profondeur quelconque". Il reste a verifier out->depth (un score trouve
 * moins profond que la recherche en cours ne vaut pas) et out->flag (une
 * borne n'est pas un score exact) avant d'exploiter out->score.
 * out->best_move, lui, est utilisable pour le tri dans tous les cas. */
bool tt_probe(uint64_t key, TTEntry *out);

/* Enregistre un resultat. Le nombre d'entrees etant fini, ecrire peut
 * ECRASER une autre position (index identique) : c'est normal et sans
 * danger, la cle complete stockee empeche de lire l'entree d'autrui. */
void tt_store(uint64_t key, Move best, int score, int depth, TTFlag flag);

#endif /* LF_TT_H */

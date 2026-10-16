/* search.h -- recherche alpha-beta.
 *
 * Point d'entree unique : search_run. Le module est a etat global (un seul
 * moteur par processus, comme le veut l'UCI), d'ou search_init / search_stop
 * sans parametre.
 */
#ifndef LF_SEARCH_H
#define LF_SEARCH_H

#include "types.h"

/* Limites de la recherche. Toutes les bornes a 0 valent "illimite", et les
 * champs renseignes se cumulent : la recherche s'arrete au PREMIER critere
 * atteint. Les trois a 0 = recherche infinie, qui ne rend la main que sur
 * search_stop (le "go infinite" de l'UCI). */
typedef struct {
  int depth;            /* profondeur max, 0 = illimite  */
  uint64_t movetime_ms; /* budget temps, 0 = illimite     */
  uint64_t nodes_limit; /* 0 = illimite                   */
} SearchLimits;

/* Resultat d'une recherche terminee. */
typedef struct {
  Move best_move; /* MOVE_NONE si aucun coup legal (mat ou pat) */
  int score;      /* centipions, du point de vue du camp AU TRAIT :
                   * positif = le camp au trait est mieux, quelle que soit
                   * sa couleur. Un mat vaut +-EVAL_MATE moins la distance,
                   * pour qu'un mat proche soit prefere a un mat lointain. */
  int depth;      /* profondeur effectivement atteinte, qui peut etre
                   * inferieure a limits->depth si le temps a manque */
  uint64_t nodes;
  uint64_t time_ms;
} SearchResult;

/* Remet l'etat de recherche a zero, dont la demande d'arret laissee par un
 * search_stop precedent. A appeler une fois au demarrage, et entre deux
 * parties. */
void search_init(void);

/* Lance la recherche et rend la main quand une limite est atteinte ou que
 * search_stop a ete appele. Bloquant. Ne modifie pas *pos.
 * PRECONDITIONS : search_init() et zobrist_init() appeles (voir board.h). */
SearchResult search_run(const Position *pos, const SearchLimits *limits);

/* Demande l'arret de la recherche en cours (commande UCI "stop").
 * Ne bloque pas : positionne un drapeau que search_run consulte entre deux
 * noeuds. Un appel hors recherche laisse le drapeau leve jusqu'au prochain
 * search_init, qui le remet a zero.
 *
 * Le drapeau est `volatile`, ce qui suffit tant que tout est dans le meme
 * fil (aujourd'hui l'UCI est mono-fil, donc "stop" n'est lu qu'apres le
 * retour de search_run). `volatile` ne donne NI atomicite NI ordonnancement
 * entre fils : le jour ou la recherche passera dans un fil separe, il
 * faudra un atomic_bool, et sig_atomic_t pour un gestionnaire de signal. */
void search_stop(void);

#endif /* LF_SEARCH_H */

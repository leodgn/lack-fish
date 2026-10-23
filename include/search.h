/* search.h -- recherche alpha-beta.
 *
 * Point d'entree unique : search_run. Le module est a etat global (un seul
 * moteur par processus, comme le veut l'UCI), d'ou search_init / search_stop
 * sans parametre.
 */
#ifndef LF_SEARCH_H
#define LF_SEARCH_H

#include "types.h"
#include <stdint.h>

/* Longueur maximale d'une variante principale. Taille fixe : la recherche
 * n'alloue rien, le seul malloc du moteur reste celui de la table de
 * transposition. */
#define MAX_PV 64
#define MAX_GAME_PLY 1024
#define MAX_REP_HISTORY 128
#define MAX_SEARCH_PLY (MAX_REP_HISTORY + MAX_PV + 1)

/* Etat d'une iteration TERMINEE de l'approfondissement iteratif, passe au
 * rappel on_iteration ci-dessous.
 *
 * Une iteration INTERROMPUE par le temps ne doit pas etre rapportee : son
 * score est faux, puisque tous les coups n'ont pas ete vus.
 *
 * Cette struct existe pour que la recherche n'ait rien a savoir du
 * protocole UCI : elle decrit ce qui a ete trouve, et c'est l'appelant qui
 * decide quoi en faire (l'afficher, l'ignorer, le journaliser). */
typedef struct {
  int depth; /* profondeur de l'iteration qui vient de se terminer */

  /* Score en centipions, du point de vue du camp AU TRAIT, comme partout
   * ailleurs dans le moteur. N'a de sens que si mate_in vaut 0. */
  int score;

  /* Distance de mat, en COUPS et non en demi-coups :
   *     0   ce n'est pas un mat -> lire `score`
   *   > 0   le camp au trait mate en mate_in coups
   *   < 0   le camp au trait est mate dans -mate_in coups
   *
   * La conversion demi-coups -> coups se fait ICI, dans la recherche, seule
   * a connaitre la profondeur a laquelle le mat a ete trouve. L'appelant se
   * contente de choisir entre "score cp" et "score mate", sans refaire le
   * calcul ni connaitre la convention EVAL_MATE - distance. */
  int mate_in;

  uint64_t nodes;   /* noeuds explores depuis le debut de la recherche */
  uint64_t time_ms; /* millisecondes ecoulees depuis le debut          */

  /* Variante principale : la suite de coups que la recherche compte jouer,
   * pv[0] etant le coup choisi. pv_len vaut 0 si elle est indisponible, et
   * ne depasse jamais MAX_PV.
   *
   * DUREE DE VIE : ce pointeur vise la memoire interne de la recherche et
   * n'est valide QUE PENDANT l'appel au rappel. L'appelant lit ce dont il a
   * besoin et ne conserve jamais le pointeur. */
  const Move *pv;
  int pv_len;
} SearchInfo;

/* Limites de la recherche. Toutes les bornes a 0 valent "illimite", et les
 * champs renseignes se cumulent : la recherche s'arrete au PREMIER critere
 * atteint. Les trois a 0 = recherche infinie, qui ne rend la main que sur
 * search_stop (le "go infinite" de l'UCI). */
typedef struct {
  int depth;            /* profondeur max, 0 = illimite  */
  uint64_t movetime_ms; /* budget temps, 0 = illimite     */
  uint64_t nodes_limit; /* 0 = illimite                   */
  const uint64_t *history;
  int history_len;
  /* Appele a la fin de chaque iteration TERMINEE de l'approfondissement.
   *
   * NULL = ne rien rapporter, et c'est le defaut attendu : les tests et
   * perft laissent ce champ a NULL, et la recherche reste muette sans
   * qu'aucun drapeau global ne soit necessaire. La recherche DOIT donc
   * tester le pointeur avant de l'appeler.
   *
   * Le SearchInfo recu n'est valide que pendant l'appel. */
  void (*on_iteration)(const SearchInfo *info);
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

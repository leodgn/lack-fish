/* uci.h -- protocole UCI (dialogue avec une interface graphique).
 *
 * Protocole texte, une commande par ligne sur stdin, les reponses sur
 * stdout. L'interface est le maitre : le moteur ne parle que pour repondre.
 * Reference : <https://backscattering.de/chess/uci/>
 */
#ifndef LF_UCI_H
#define LF_UCI_H

#include "search.h"
#include "types.h"

#define ENGINE_NAME "lack-fish"
#define ENGINE_AUTHOR "equipe lack-fish"

/* Boucle principale : lit stdin ligne par ligne et traite les commandes
 * jusqu'a "quit" ou la fin du flux. Bloquant, ne rend la main qu'a la fin.
 * Initialise les modules dont elle depend (zobrist, recherche).
 *
 * Une commande inconnue est IGNOREE, comme l'exige le protocole : une
 * interface envoie des commandes qu'un moteur donne ne connait pas, et
 * mourir dessus est un bug classique.
 *
 * PRECONDITION : stdout en mode non bufferise (setvbuf dans main). Sans ca
 * les reponses restent dans le buffer quand stdout est un tuyau, et
 * l'interface attend indefiniment -- voir docs/c-primer.md section 7. */
void uci_loop(void);

/* ---- Gestion du temps -------------------------------------------------
 * Ces deux fonctions sont publiques UNIQUEMENT pour etre testables sans
 * lancer de processus : ce sont les seules parties de l'UCI qui portent une
 * logique, le reste est de l'affichage. Elles ne sont pas destinees a etre
 * appelees ailleurs que dans uci.c et dans les tests. */

/* Combien de millisecondes s'autoriser pour ce coup-ci.
 *
 *   remaining_ms : ce qu'il reste a TA pendule (wtime si tu es blanc)
 *   inc_ms       : TON increment par coup, 0 s'il n'y en a pas
 *   movestogo    : TES coups avant le prochain controle de temps ; 0 en
 *                  mort subite, ou le protocole ne l'envoie pas du tout
 *
 * Garanties : le resultat est toujours >= 10 ms (on rend toujours un coup)
 * et, des que la pendule depasse la marge de securite, strictement
 * inferieur a remaining_ms (on ne perd pas au temps). Sur une pendule plus
 * petite que la marge, c'est le plancher qui s'applique. */
uint64_t uci_time_budget(uint64_t remaining_ms, uint64_t inc_ms, int movestogo);

/* Traduit les parametres de la commande "go" en limites de recherche.
 *
 *   args : le texte APRES "go", par exemple "wtime 300000 movestogo 38".
 *          ATTENTION : la chaine est DETRUITE (strtok y ecrit des '\0'),
 *          donc elle doit etre modifiable -- jamais un litteral -- et ne
 *          plus etre relue ensuite.
 *   us   : le camp au trait, qui decide entre wtime/winc et btime/binc.
 *   out  : entierement reecrit, jamais lu.
 *
 * Les mots-cles inconnus sont ignores, ainsi que les coups de
 * "searchmoves" et les parametres sans valeur ("go wtime" tout seul), comme
 * l'exige le protocole. Un "movetime" explicite prime sur la pendule.
 * Si l'interface ne donne AUCUNE limite, une profondeur de repli est
 * posee ; "infinite" en est exclu, puisqu'il demande l'inverse. */
void uci_parse_go(char *args, Color us, SearchLimits *out);

#endif /* LF_UCI_H */

/* uci.h -- protocole UCI (dialogue avec une interface graphique).
 *
 * Protocole texte, une commande par ligne sur stdin, les reponses sur
 * stdout. L'interface est le maitre : le moteur ne parle que pour repondre.
 * Reference : <https://backscattering.de/chess/uci/>
 */
#ifndef LF_UCI_H
#define LF_UCI_H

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

#endif /* LF_UCI_H */

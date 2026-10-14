/* uci.h -- protocole UCI (dialogue avec une interface graphique). */
#ifndef LF_UCI_H
#define LF_UCI_H

#define ENGINE_NAME "lack-fish"
#define ENGINE_AUTHOR "equipe lack-fish"

/* Boucle principale : lit stdin jusqu'a "quit". */
void uci_loop(void);

#endif /* LF_UCI_H */

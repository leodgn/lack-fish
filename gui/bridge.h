#ifndef LF_GUI_BRIDGE_H
#define LF_GUI_BRIDGE_H

#include <stdbool.h>

/* file et rank de 0 a 7, comme dans types.h. Aucun type du moteur ici :
 * ce header est inclus a cote de raylib.h. */

void bridge_init(void);                        /* zobrist_init, search_init, position de depart */

/* Piece sur une case, en lettre FEN ('P', 'n'...), ou '\0' si vide. */
char bridge_piece_at(int file, int rank);

/* true si c'est aux blancs de jouer. */
bool bridge_white_to_move(void);

/* Remplit targets[file][rank] = true pour chaque case ou la piece en
 * (from_file, from_rank) peut aller legalement. Renvoie le nombre de cases. */
int bridge_targets(int from_file, int from_rank, bool targets[8][8]);

/* Joue le coup (from -> to) s'il est legal. Renvoie false sinon.
 * Promotion : dame par defaut, pour l'instant. */
bool bridge_play(int from_file, int from_rank, int to_file, int to_rank,char promo);

/* Fait jouer le moteur a la profondeur donnee. false s'il n'a aucun coup. */
bool bridge_engine_move(int depth);

/* Etat de la partie, pour savoir si elle est finie. */
typedef enum { GAME_ON, GAME_CHECKMATE, GAME_STALEMATE } GameState;
GameState bridge_game_state(void);

/* Dernier coup joue (par le joueur ou par le moteur). Renvoie false en debut
 * de partie, quand aucun coup n'a encore ete joue ; sinon ecrit les cases de
 * depart et d'arrivee dans les quatre pointeurs. */
bool bridge_last_move(int *from_file, int *from_rank, int *to_file, int *to_rank);


/* True si le camp au trait est en echec ; ecrit alors la case de son roi
 * dans *file et *rank. Sinon les pointeurs ne sont pas modifies. */
bool bridge_king_in_check(int *file, int *rank);

/* True si le coup (from -> to) est une promotion legale. Sert a savoir s'il
 * faut demander au joueur de choisir une piece avant d'appeler bridge_play. */
bool bridge_is_promotion(int from_file, int from_rank, int to_file, int to_rank);

#endif


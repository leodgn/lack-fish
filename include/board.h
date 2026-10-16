/* board.h -- construction, affichage et mise a jour d'une Position.
 *
 * PRECONDITION DE MODULE : zobrist_init() doit avoir ete appele avant tout
 * board_from_fen, car celui-ci calcule pos->key. Sans ca la position est
 * correcte mais toutes les cles valent 0, donc la table de transposition
 * confond toutes les positions et renvoie les resultats des autres.
 * uci_loop() et les deux mains de test s'en chargent ; un nouveau binaire
 * ou un nouveau test doit le faire aussi, en premiere ligne.
 */
#ifndef LF_BOARD_H
#define LF_BOARD_H

#include "types.h"

/* Position de depart d'une partie, en FEN. */
#define FEN_START "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

/* Vide le plateau : bordure a OFFBOARD, 64 cases reelles a EMPTY, trait aux
 * blancs, pas de roque, pas de prise en passant, compteurs a 0 / 1.
 *
 * A appeler avant toute construction manuelle d'une Position : une Position
 * declaree sur la pile a une bordure remplie d'ordures, et c'est la bordure
 * qui fait tenir tous les tests de depassement du moteur. */
void board_clear(Position *pos);

/* Construit une Position a partir d'une FEN a 6 champs : placement, trait,
 * droits de roque, case de prise en passant, demi-coups, numero de coup.
 *
 * Renvoie false si la FEN est invalide (champ manquant, caractere inconnu,
 * rangee incomplete, position incoherente au sens de board_is_valid). Dans
 * ce cas *pos n'est PAS modifiee : le parsing se fait dans une Position
 * temporaire, donc une FEN refusee ne laisse jamais de position a moitie
 * construite. Renseigne aussi pos->key (voir la precondition en tete). */
bool board_from_fen(Position *pos, const char *fen);

/* Ecrit la FEN de pos dans buf. Renvoie la longueur de la FEN sans le
 * '\0' final, selon la convention de snprintf : une valeur >= size
 * signifie que le resultat a ete tronque. Un buffer de 100 suffit
 * toujours.
 *
 * Aller-retour garanti : board_from_fen puis board_to_fen redonne la FEN
 * d'origine, a la normalisation pres. C'est ce qu'exercent les tests. */
int board_to_fen(const Position *pos, char *buf, size_t size);

/* Affiche le plateau sur stdout, rangee 8 en haut, les cases vides en '.',
 * suivi des colonnes et du camp au trait. Pour l'oeil humain uniquement
 * (commande de debug "d" de l'UCI) : le format n'est pas stable, ne pas
 * parser sa sortie. Utiliser board_to_fen pour une sortie exploitable. */
void board_print(const Position *pos);

/* Ecrit un coup en notation UCI dans buf : "e2e4", ou "e7e8q" pour une
 * promotion. buf doit faire AU MOINS 6 octets (4 ou 5 caracteres plus le
 * '\0'). Un roque s'ecrit comme le deplacement du roi, "e1g1".
 *
 * Ne pas appeler sur MOVE_NONE : les cases valent SQ_NONE, et le resultat
 * serait une chaine absurde plutot qu'une erreur. */
void move_to_uci(Move m, char *buf);

/* true si le roi du camp c est en echec, c'est-a-dire
 * attacks_square(pos, attacks_king_square(pos, c), color_opposite(c)).
 *
 * Ignore le trait : on peut interroger les deux camps. Renvoie false si le
 * camp n'a pas de roi, ce qui arrive sur les positions partielles des
 * tests : "pas en echec" plutot qu'une erreur. */
bool board_in_check(const Position *pos, Color c);

/* COPY-MAKE : ecrit dans *out la position apres le coup m, sans toucher a
 * *pos. Pas de make/unmake, donc rien a annuler et aucun etat a restaurer
 * en cas de sortie anticipee.
 *
 * Renvoie false si m laisse le roi du camp qui joue en echec -- c'est le
 * filtre de legalite du moteur, et la raison pour laquelle le generateur
 * peut se contenter du pseudo-legal. Quand il renvoie false, *out a ete
 * ecrite mais son contenu n'est PAS exploitable : il faut l'ignorer, pas la
 * reutiliser.
 *
 * ATTENTION : la verification porte sur la position FINALE. Les deux regles
 * du roque qui concernent les cases de depart et de transit (ne pas roquer
 * en echec, ne pas traverser une case attaquee) ne peuvent pas etre vues
 * ici : elles sont a la charge de movegen_pseudo_legal.
 *
 * *out et *pos doivent etre deux Position DISTINCTES. Passer la meme deux
 * fois n'est pas supporte, y compris si l'implementation actuelle s'en
 * tire : la position de depart doit rester lisible pour pouvoir examiner
 * les autres coups, donc le motif est toujours une variable `next` a
 * part.
 *
 * Se fie au flag du coup (MoveFlag) pour savoir quoi mettre a jour : tour
 * du roque, pion capture en passant, piece de promotion. Un flag faux
 * produit silencieusement une position fausse. Met a jour le plateau, le
 * trait, les droits de roque, la case de prise en passant, les deux
 * compteurs et la cle de Zobrist. */
bool board_do_move(const Position *pos, Move m, Position *out);

/* Verification de coherence interne : bordure entierement OFFBOARD, 64
 * cases reelles jamais OFFBOARD, exactement un roi par camp.
 *
 * Ne verifie PAS la legalite de la position au sens des regles (pions sur
 * la 1ere rangee, roi adverse en echec alors qu'on a le trait, droits de
 * roque sans tour...). Utilisee par board_from_fen, les tests et les
 * assertions de debug. */
bool board_is_valid(const Position *pos);

#endif /* LF_BOARD_H */

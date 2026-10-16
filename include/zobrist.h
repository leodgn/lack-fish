/* zobrist.h -- hachage incremental des positions.
 *
 * A chaque caracteristique d'une position (telle piece sur telle case, tels
 * droits de roque, telle colonne de prise en passant, trait aux noirs) est
 * associe un nombre aleatoire de 64 bits ; la cle est leur XOR. Le XOR
 * etant son propre inverse, ajouter ou retirer une piece est la MEME
 * operation : la cle se met donc a jour en quelques XOR par coup, au lieu
 * d'etre recalculee.
 *
 * C'est ce qui rend la table de transposition possible : deux positions
 * identiques atteintes par des chemins differents ont la meme cle.
 */
#ifndef LF_ZOBRIST_H
#define LF_ZOBRIST_H

#include "types.h"

/* Remplit les tables de nombres aleatoires. A APPELER UNE FOIS AU DEMARRAGE,
 * avant tout zobrist_key et donc avant tout board_from_fen (qui calcule la
 * cle). L'oublier ne provoque aucune erreur : les cles valent toutes 0, la
 * table de transposition confond toutes les positions, et le moteur joue
 * n'importe quoi de facon reproductible.
 *
 * Le generateur est deterministe (xorshift64 a graine fixe) : les cles sont
 * les memes d'une execution a l'autre, ce qui rend les bugs reproductibles.
 * Rappeler la fonction regenere les memes tables ; les cles deja stockees
 * restent donc valides. */
void zobrist_init(void);

/* Recalcule la cle de pos a partir de zero, en parcourant les 64 cases.
 *
 * Sert a l'initialisation (board_from_fen) et a la VERIFICATION : en debug,
 * comparer cette valeur a pos->key apres une suite de coups detecte une
 * mise a jour incrementale fausse, qui sinon ne se manifesterait que par
 * des coups bizarres tres loin de la cause. */
uint64_t zobrist_key(const Position *pos);

#endif /* LF_ZOBRIST_H */

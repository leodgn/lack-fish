/* test_search.c -- contrat de search_run face au drapeau d'arret.
 *
 * On ne teste pas ici la qualite de la recherche (c'est le role de perft et
 * des parties), mais la seule chose que l'UCI exige d'elle sans condition :
 * rendre un coup legal des qu'il en existe un. Un MOVE_NONE devient un
 * "bestmove 0000" que l'arbitre compte comme coup illegal, donc partie
 * perdue.
 */
#include "tests.h"

#include "board.h"
#include "search.h"
#include "tt.h"
#include "types.h"

/* Recherche courte sur la position de depart, sans rappel ni historique. */
static Move search_startpos(void) {
  Position pos;
  CHECK(board_from_fen(&pos, FEN_START));

  SearchLimits limits = {0};
  limits.depth        = 2;

  return search_run(&pos, &limits).best_move;
}

void test_search(void) {
  tt_init(1);
  search_init();

  CHECK(search_startpos() != MOVE_NONE);

  /* LE cas qui rendait "bestmove 0000" a tous les coups suivants : l'UCI est
   * mono-fil, donc un "stop" envoye pendant un "go movetime" n'est lu
   * qu'APRES le retour de search_run, hors recherche. Le drapeau se levait
   * alors pour de bon, et la recherche suivante abandonnait des le premier
   * noeud, avant meme d'avoir un coup a proposer.
   *
   * Chaque search_run part donc d'un drapeau neuf : un arret demande entre
   * deux recherches ne concerne pas la suivante. */
  search_stop();
  CHECK(search_startpos() != MOVE_NONE);

  /* Et le drapeau ne reste pas colle d'une recherche a l'autre. */
  search_stop();
  CHECK(search_startpos() != MOVE_NONE);
  CHECK(search_startpos() != MOVE_NONE);

  tt_free();
}

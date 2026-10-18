/* test_uci.c -- gestion du temps et parsing de la commande "go".
 *
 * On teste uci_time_budget et uci_parse_go directement, sans lancer de
 * processus : ce sont les deux seules parties de l'UCI qui portent une
 * logique. Le reste (affichage, boucle de lecture) est verifie par
 * tests/uci_session.sh, qui rejoue une session sur le vrai binaire.
 *
 * PIEGE : uci_parse_go DETRUIT la chaine qu'on lui passe (strtok y ecrit
 * des '\0'). D'ou les `char x[] = "..."` partout, et jamais un
 * `const char *` : un litteral est en lecture seule, l'ecrire est un
 * segfault. Et une meme variable ne peut pas servir a deux appels.
 */
#include "tests.h"

#include "search.h"
#include "types.h"
#include "uci.h"

/* ---- uci_time_budget -------------------------------------------------- */

static void test_time_budget(void) {
  /* Periode a nombre de coups connu : on repartit la pendule dessus.
   * 300000 / 40 = 7500. */
  CHECK(uci_time_budget(300000, 0, 40) == 7500);
  /* Avec increment : + 3/4 de 2000 = 1500. */
  CHECK(uci_time_budget(300000, 2000, 40) == 9000);

  /* Mort subite (movestogo == 0) : on suppose 30 coups restants. */
  CHECK(uci_time_budget(300000, 0, 0) == 10000);
  CHECK(uci_time_budget(180000, 2000, 0) == 6000 + 1500);

  /* Zeitnot : le budget reste strictement sous la pendule. */
  CHECK(uci_time_budget(1000, 0, 0) < 1000);
  CHECK(uci_time_budget(10000, 0, 1) < 10000);

  /* LE cas qui debordait : remaining < marge. En non signe, 20 - 50
   * vaudrait 18446744073709551586 et le moteur perdrait au temps. */
  CHECK(uci_time_budget(20, 0, 0) == 10);
  CHECK(uci_time_budget(0, 0, 0) == 10);
  CHECK(uci_time_budget(49, 0, 0) == 10);

  /* Pendule sous la marge de securite MAIS avec un gros increment : le
   * plafond doit quand meme s'appliquer. Sans saturation, le terme
   * d'increment passait tout droit et on engageait 1500 ms avec 20 ms au
   * compteur. */
  CHECK(uci_time_budget(20, 2000, 0) == 10);
  CHECK(uci_time_budget(49, 5000, 0) == 10);
  CHECK(uci_time_budget(10, 100000, 0) == 10);
  CHECK(uci_time_budget(51, 2000, 0) <= 51);

  /* Les deux garanties du contrat, sur un balayage large. */
  for (uint64_t rem = 0; rem < 400000; rem = rem * 3 + 7) {
    for (int mtg = 0; mtg <= 40; mtg += 8) {
      const uint64_t b = uci_time_budget(rem, 1000, mtg);
      CHECK(b >= 10);
      /* Au-dela du plancher, on n'engage jamais toute la pendule. */
      if (rem > 10) CHECK(b < rem);
    }
  }
}

/* ---- uci_parse_go ----------------------------------------------------- */

static void test_parse_limits(void) {
  SearchLimits l;

  char depth[] = "depth 7";
  uci_parse_go(depth, WHITE, &l);
  CHECK(l.depth == 7);
  CHECK(l.movetime_ms == 0);
  CHECK(l.nodes_limit == 0);

  char movetime[] = "movetime 250";
  uci_parse_go(movetime, WHITE, &l);
  CHECK(l.movetime_ms == 250);
  CHECK(l.depth == 0);

  char nodes[] = "nodes 5000";
  uci_parse_go(nodes, WHITE, &l);
  CHECK(l.nodes_limit == 5000);
  CHECK(l.depth == 0); /* une limite a ete donnee : pas de repli */

  /* "infinite" : aucune limite, et surtout PAS de profondeur de repli. */
  char infinite[] = "infinite";
  uci_parse_go(infinite, WHITE, &l);
  CHECK(l.depth == 0);
  CHECK(l.movetime_ms == 0);
  CHECK(l.nodes_limit == 0);

  /* Rien du tout : il faut un repli, sinon la recherche ne rend pas la main. */
  char empty[] = "";
  uci_parse_go(empty, WHITE, &l);
  CHECK(l.depth > 0);
}

static void test_parse_clock(void) {
  SearchLimits l;

  /* 300000 / 38 = 7894, + 3/4 de 2000 = 1500 -> 9394. */
  char white[] = "wtime 300000 btime 200000 winc 2000 binc 1000 movestogo 38";
  uci_parse_go(white, WHITE, &l);
  CHECK(l.movetime_ms == 9394);

  /* Le MEME texte vu par les noirs doit lire btime/binc : 200000 / 38 =
   * 5263, + 750 -> 6013. C'est le test qui attrape l'inversion. */
  char black[] = "wtime 300000 btime 200000 winc 2000 binc 1000 movestogo 38";
  uci_parse_go(black, BLACK, &l);
  CHECK(l.movetime_ms == 6013);

  /* Mort subite : pas de movestogo. */
  char sudden[] = "wtime 300000 btime 300000";
  uci_parse_go(sudden, WHITE, &l);
  CHECK(l.movetime_ms == 10000);

  /* Un movetime explicite est un ordre : il prime sur la pendule. */
  char both[] = "wtime 300000 btime 300000 movetime 250";
  uci_parse_go(both, WHITE, &l);
  CHECK(l.movetime_ms == 250);

  /* Pendule minuscule : pas de debordement, et on rend quand meme un coup. */
  char tiny[] = "wtime 30 btime 30";
  uci_parse_go(tiny, WHITE, &l);
  CHECK(l.movetime_ms == 10);
}

static void test_parse_robustness(void) {
  SearchLimits l;

  /* L'ordre des parametres est libre. */
  char shuffled[] = "movestogo 38 binc 1000 btime 200000 winc 2000 wtime 300000";
  uci_parse_go(shuffled, WHITE, &l);
  CHECK(l.movetime_ms == 9394);

  /* Les mots-cles inconnus sont ignores, y compris les coups de
   * searchmoves, sans faire perdre les parametres qui suivent. */
  char search[] = "searchmoves e2e4 d2d4 depth 5";
  uci_parse_go(search, WHITE, &l);
  CHECK(l.depth == 5);

  char ponder[] = "ponder wtime 300000 btime 300000";
  uci_parse_go(ponder, WHITE, &l);
  CHECK(l.movetime_ms == 10000);

  char mate[] = "mate 2 depth 3";
  uci_parse_go(mate, WHITE, &l);
  CHECK(l.depth == 3);

  /* Parametre sans valeur en fin de ligne : ne doit pas lire hors chaine. */
  char truncated[] = "wtime";
  uci_parse_go(truncated, WHITE, &l);
  CHECK(l.movetime_ms == 0);
  CHECK(l.depth > 0); /* aucune limite lue -> repli */

  /* Separateurs multiples et tabulations. */
  char spaced[] = "  depth \t 6  ";
  uci_parse_go(spaced, WHITE, &l);
  CHECK(l.depth == 6);

  /* out est entierement reecrit, jamais lu : un residu ne doit pas fuir. */
  l.depth = 99, l.movetime_ms = 99, l.nodes_limit = 99;
  char clean[] = "depth 2";
  uci_parse_go(clean, WHITE, &l);
  CHECK(l.depth == 2);
  CHECK(l.movetime_ms == 0);
  CHECK(l.nodes_limit == 0);
}

void test_uci(void) {
  test_time_budget();
  test_parse_limits();
  test_parse_clock();
  test_parse_robustness();
}

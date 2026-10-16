/* test_movegen.c -- generation pseudo-legale.
 *
 * POURQUOI movegen_pseudo_legal ET PAS movegen_legal : ce dernier filtre par
 * board_do_move, encore un stub qui renvoie toujours false en phase 1. Il
 * renverrait donc 0 coup quoi qu'on fasse. Le vrai test de correction est
 * perft, dans `make perft`, qui deviendra vert avec le copy-make.
 *
 * POURQUOI ON COMPTE PAR CASE DE DEPART : un compte global change des qu'une
 * famille de coups est ajoutee, et casserait un test pourtant juste. Les
 * comptes par case, eux, survivent aux PR suivantes.
 */
#include "tests.h"

#include "board.h"
#include "movegen.h"
#include "types.h"

/* Charge une FEN et genere les pseudo-legaux. Echoue bruyamment si la FEN
 * est refusee, pour qu'une faute de frappe ne passe pas pour un bug. */
static void gen(MoveList *list, const char *fen) {
  Position pos;
  if (!board_from_fen(&pos, fen)) {
    printf("  FAIL FEN refusee : %s\n", fen);
    tests_failed++;
    tests_run++;
    movelist_clear(list);
    return;
  }
  movegen_pseudo_legal(&pos, list);
}

/* Nombre de coups partant de `from`. */
static int count_from(const MoveList *list, Square from) {
  int n = 0;
  for (int i = 0; i < list->count; i++)
    if (move_from(list->moves[i]) == from) n++;
  return n;
}

/* Nombre de coups portant ce flag. */
static int count_flag(const MoveList *list, MoveFlag flag) {
  int n = 0;
  for (int i = 0; i < list->count; i++)
    if (move_flag(list->moves[i]) == flag) n++;
  return n;
}

/* true si le coup exact (depart, arrivee, flag) est present. */
static bool has(const MoveList *list, Square from, Square to, MoveFlag flag) {
  for (int i = 0; i < list->count; i++)
    if (move_from(list->moves[i]) == from && move_to(list->moves[i]) == to &&
        move_flag(list->moves[i]) == flag)
      return true;
  return false;
}

/* ---- Pieces glissantes et sautantes ---------------------------------- */

static void test_pieces(void) {
  MoveList l;
  const Square d4 = square_make(3, 3);
  const Square a4 = square_make(0, 3);

  /* Les comptes classiques sur plateau vide. Le roi est relegue en h1 pour
   * qu'il ne gene pas la piece testee ; le roi noir en h8 est capturable
   * par la dame et le fou, d'ou une capture dans leur compte. */
  gen(&l, "7k/8/8/8/3B4/8/8/7K w - - 0 1");
  CHECK(count_from(&l, d4) == 13);
  gen(&l, "7k/8/8/8/3R4/8/8/7K w - - 0 1");
  CHECK(count_from(&l, d4) == 14);
  gen(&l, "7k/8/8/8/3Q4/8/8/7K w - - 0 1");
  CHECK(count_from(&l, d4) == 27);
  gen(&l, "7k/8/8/8/3N4/8/8/7K w - - 0 1");
  CHECK(count_from(&l, d4) == 8);
  gen(&l, "8/8/8/8/3K4/8/8/7k w - - 0 1");
  CHECK(count_from(&l, d4) == 8);

  /* La bordure du mailbox : un cavalier sur la colonne a n'a que 4 coups,
   * il ne reapparait pas sur la colonne h. */
  gen(&l, "7k/8/8/8/N7/8/8/7K w - - 0 1");
  CHECK(count_from(&l, a4) == 4);

  /* Rayon bloque par une piece amie, capture d'une piece ennemie : la tour
   * a1 s'arrete avant le pion a3 et prend le fou e1. */
  gen(&l, "7k/8/8/8/8/P7/8/R3b2K w - - 0 1");
  CHECK(count_from(&l, SQ_A1) == 5); /* a2, b1, c1, d1, xe1 */
  CHECK(has(&l, SQ_A1, SQ_E1, MF_CAPTURE));
  CHECK(!has(&l, SQ_A1, square_make(0, 2), MF_QUIET)); /* a3 : piece amie */

  /* On ne genere que pour le camp au trait. */
  gen(&l, "7K/8/8/8/3b4/8/8/7k b - - 0 1");
  CHECK(count_from(&l, d4) == 13);
  gen(&l, "7K/8/8/8/3b4/8/8/7k w - - 0 1");
  CHECK(count_from(&l, d4) == 0);
}

/* ---- Pions ------------------------------------------------------------ */

static void test_pawns(void) {
  MoveList l;

  /* Position de depart : 8 poussees simples + 8 doubles + 4 cavaliers, et
   * aucun roque (les droits sont la, mais les cases sont occupees). */
  gen(&l, FEN_START);
  CHECK(l.count == 20);
  CHECK(count_flag(&l, MF_DOUBLE_PUSH) == 8);
  CHECK(has(&l, square_make(4, 1), square_make(4, 3), MF_DOUBLE_PUSH)); /* e2e4 */
  CHECK(has(&l, square_make(4, 1), square_make(4, 2), MF_QUIET));       /* e2e3 */

  /* Poussee double bloquee : la case intermediaire ET la case d'arrivee
   * doivent etre vides. */
  gen(&l, "7k/8/8/8/8/4n3/4P3/7K w - - 0 1"); /* e3 occupee */
  CHECK(count_from(&l, square_make(4, 1)) == 0);
  gen(&l, "7k/8/8/8/4n3/8/4P3/7K w - - 0 1"); /* e4 occupee */
  CHECK(count_from(&l, square_make(4, 1)) == 1);

  /* Un pion ne capture pas devant lui, et ne prend pas une piece amie. */
  gen(&l, "7k/8/8/8/8/3PpP2/4P3/7K w - - 0 1");
  CHECK(count_from(&l, square_make(4, 1)) == 0); /* e3 noir devant, amis en d3/f3 */

  /* Promotion : 4 coups par case d'arrivee, avec et sans capture. */
  gen(&l, "8/P6k/8/8/8/8/8/7K w - - 0 1");
  CHECK(count_from(&l, square_make(0, 6)) == 4);
  CHECK(has(&l, square_make(0, 6), square_make(0, 7), MF_PROMO_Q));
  CHECK(has(&l, square_make(0, 6), square_make(0, 7), MF_PROMO_N));
  gen(&l, "1n5k/P7/8/8/8/8/8/7K w - - 0 1"); /* a7 peut pousser ou prendre en b8 */
  CHECK(count_from(&l, square_make(0, 6)) == 8);
  CHECK(has(&l, square_make(0, 6), square_make(1, 7), MF_PROMO_CAP_Q));

  /* Promotion noire, dans l'autre sens. */
  gen(&l, "7K/8/8/8/8/8/p7/7k b - - 0 1");
  CHECK(count_from(&l, square_make(0, 1)) == 4);
  CHECK(has(&l, square_make(0, 1), square_make(0, 0), MF_PROMO_Q));

  /* Prise en passant : la case d'arrivee est VIDE, d'ou son propre flag. */
  gen(&l, "k7/8/8/3pP3/8/8/8/7K w - d6 0 1");
  CHECK(has(&l, square_make(4, 4), square_make(3, 5), MF_EP_CAPTURE));
  CHECK(count_flag(&l, MF_EP_CAPTURE) == 1);
  /* Sans case ep renseignee, le meme placement ne donne aucune prise. */
  gen(&l, "k7/8/8/3pP3/8/8/8/7K w - - 0 1");
  CHECK(count_flag(&l, MF_EP_CAPTURE) == 0);
  /* Prise en passant noire. */
  gen(&l, "k7/8/8/8/3pP3/8/8/7K b - e3 0 1");
  CHECK(has(&l, square_make(3, 3), square_make(4, 2), MF_EP_CAPTURE));
}

/* ---- Roque ------------------------------------------------------------ */

static void test_castling(void) {
  MoveList l;

  /* Les deux roques disponibles. */
  gen(&l, "4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1");
  CHECK(has(&l, SQ_E1, SQ_G1, MF_CASTLE_KING));
  CHECK(has(&l, SQ_E1, SQ_C1, MF_CASTLE_QUEEN));

  /* Cases occupees : chaque case bloque le roque de son cote. */
  gen(&l, "4k3/8/8/8/8/8/8/R3K1nR w KQ - 0 1"); /* g1 */
  CHECK(!has(&l, SQ_E1, SQ_G1, MF_CASTLE_KING));
  CHECK(has(&l, SQ_E1, SQ_C1, MF_CASTLE_QUEEN));
  gen(&l, "4k3/8/8/8/8/8/8/R2nK2R w KQ - 0 1"); /* d1 */
  CHECK(!has(&l, SQ_E1, SQ_C1, MF_CASTLE_QUEEN));
  gen(&l, "4k3/8/8/8/8/8/8/Rn2K2R w KQ - 0 1"); /* b1, cote dame seulement */
  CHECK(!has(&l, SQ_E1, SQ_C1, MF_CASTLE_QUEEN));
  CHECK(has(&l, SQ_E1, SQ_G1, MF_CASTLE_KING));

  /* Case de transit attaquee. */
  gen(&l, "4k3/8/8/8/8/8/5r2/R3K2R w KQ - 0 1"); /* f1 */
  CHECK(!has(&l, SQ_E1, SQ_G1, MF_CASTLE_KING));
  gen(&l, "4k3/8/8/8/8/8/3r4/R3K2R w KQ - 0 1"); /* d1 */
  CHECK(!has(&l, SQ_E1, SQ_C1, MF_CASTLE_QUEEN));

  /* b1 attaquee n'empeche RIEN : le roi ne la traverse pas. C'est l'erreur
   * classique, et le test qui l'attrape. */
  gen(&l, "4k3/8/8/8/8/8/1r6/R3K2R w KQ - 0 1");
  CHECK(has(&l, SQ_E1, SQ_C1, MF_CASTLE_QUEEN));
  CHECK(has(&l, SQ_E1, SQ_G1, MF_CASTLE_KING));

  /* Roi en echec : aucun roque. */
  gen(&l, "4k3/8/8/8/8/8/4r3/R3K2R w KQ - 0 1");
  CHECK(count_flag(&l, MF_CASTLE_KING) == 0);
  CHECK(count_flag(&l, MF_CASTLE_QUEEN) == 0);

  /* Une piece clouee attaque quand meme (FIDE 3.1.3) : le cavalier g3 est
   * cloue par le fou f2 sur le roi noir h4, et interdit pourtant le roque. */
  gen(&l, "8/8/8/8/7k/6n1/5B2/4K2R w K - 0 1");
  CHECK(!has(&l, SQ_E1, SQ_G1, MF_CASTLE_KING));

  /* Droits retires. */
  gen(&l, "4k3/8/8/8/8/8/8/R3K2R w K - 0 1");
  CHECK(has(&l, SQ_E1, SQ_G1, MF_CASTLE_KING));
  CHECK(!has(&l, SQ_E1, SQ_C1, MF_CASTLE_QUEEN));
  gen(&l, "4k3/8/8/8/8/8/8/R3K2R w - - 0 1");
  CHECK(count_flag(&l, MF_CASTLE_KING) == 0);
  CHECK(count_flag(&l, MF_CASTLE_QUEEN) == 0);

  /* Les noirs, en miroir. */
  gen(&l, "r3k2r/8/8/8/8/8/8/4K3 b kq - 0 1");
  CHECK(has(&l, SQ_E8, SQ_G8, MF_CASTLE_KING));
  CHECK(has(&l, SQ_E8, SQ_C8, MF_CASTLE_QUEEN));
}

/* ---- Position de reference ------------------------------------------- */

static void test_kiwipete(void) {
  /* Kiwipete : roques, prise en passant, clouages. Sa valeur perft(1) est
   * 48 (tests/perft_suite.c), et tous ses coups sont legaux, donc le compte
   * pseudo-legal doit deja tomber dessus. C'est le test le plus serre de
   * cette suite : il croise toutes les familles d'un coup. */
  MoveList l;
  gen(&l, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
  CHECK(l.count == 48);
  CHECK(count_flag(&l, MF_CASTLE_KING) == 1);
  CHECK(count_flag(&l, MF_CASTLE_QUEEN) == 1);
}

void test_movegen(void) {
  test_pieces();
  test_pawns();
  test_castling();
  test_kiwipete();
}

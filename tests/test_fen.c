/* test_fen.c -- board_from_fen.
 *
 * Un parseur a deux moities : accepter ce qui est valide, et REJETER ce
 * qui ne l'est pas. La seconde est au moins aussi importante que la
 * premiere, et c'est celle qu'on oublie.
 *
 * Chaque bloc indique le bug precis qu'il attrape.
 */
#include "tests.h"

#include <string.h>

#include "board.h"

#define FEN_KIWIPETE "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R b KQkq - 0 1"
/* Position de depart apres 1. e4 : il y a une case de prise en passant. */
#define FEN_AFTER_E4 "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1"

/* Une FEN invalide doit etre rejetee SANS modifier la position fournie
 * (c'est le contrat documente dans board.h). On pose un marqueur avant
 * l'appel et on verifie qu'il a survecu. */
static void reject(const char *fen) {
  Position pos;
  board_clear(&pos);
  pos.board[SQ_D4] = W_ROOK;

  CHECK(!board_from_fen(&pos, fen));
  CHECK(pos.board[SQ_D4] == W_ROOK);
}

static void accept_startpos(void) {
  Position pos;
  board_clear(&pos);
  CHECK(board_from_fen(&pos, FEN_START));

  /* On compare des Piece completes, PAS seulement piece_type() : un
   * plateau retourne verticalement aurait bien une dame en d1, mais une
   * dame NOIRE. Tester le type seul laisse passer l'inversion. */
  CHECK(pos.board[SQ_E1] == W_KING);
  CHECK(pos.board[SQ_E8] == B_KING);
  CHECK(pos.board[SQ_D1] == W_QUEEN);
  CHECK(pos.board[SQ_D8] == B_QUEEN);

  /* Asymetrie horizontale : les cavaliers et les fous se suivent, donc
   * une rangee lue a l'envers (h vers a) les echangerait. */
  CHECK(pos.board[SQ_B1] == W_KNIGHT);
  CHECK(pos.board[SQ_C1] == W_BISHOP);
  CHECK(pos.board[SQ_F1] == W_BISHOP);
  CHECK(pos.board[SQ_G1] == W_KNIGHT);
  CHECK(pos.board[SQ_A1] == W_ROOK);
  CHECK(pos.board[SQ_H1] == W_ROOK);

  /* Les 16 pions, et les 32 cases vides du milieu. */
  for (int file = 0; file < 8; file++) {
    CHECK(pos.board[square_make(file, 1)] == W_PAWN);
    CHECK(pos.board[square_make(file, 6)] == B_PAWN);
  }
  for (int rank = 2; rank <= 5; rank++)
    for (int file = 0; file < 8; file++)
      CHECK(pos.board[square_make(file, rank)] == EMPTY);

  CHECK(pos.side_to_move == WHITE);
  CHECK(pos.castling == CASTLE_ALL);
  CHECK(pos.ep_square == SQ_NONE);
  CHECK(pos.halfmove_clock == 0);
  CHECK(pos.fullmove_number == 1);

  /* La bordure doit avoir survecu au parsing. */
  CHECK(board_is_valid(&pos));
  CHECK(pos.board[SQ_A1 - 1] == OFFBOARD);
  CHECK(pos.board[SQ_H8 + 10] == OFFBOARD);

  /* La cle de Zobrist doit etre calculee, et coherente avec la position. */
  CHECK(pos.key != 0);
}

static void accept_kiwipete(void) {
  Position pos;
  board_clear(&pos);
  CHECK(board_from_fen(&pos, FEN_KIWIPETE));

  /* Trait aux noirs : attrape un parseur qui ignore le champ 2. */
  CHECK(pos.side_to_move == BLACK);

  CHECK(pos.board[SQ_E1] == W_KING);
  CHECK(pos.board[SQ_E8] == B_KING);
  CHECK(pos.board[SQ_A1] == W_ROOK);
  CHECK(pos.board[SQ_H8] == B_ROOK);
  CHECK(pos.board[SQ_D1] == EMPTY); /* la dame blanche est en f3 */
  CHECK(pos.board[square_make(5, 2)] == W_QUEEN);
  CHECK(pos.board[square_make(3, 4)] == W_PAWN);   /* d5 */
  CHECK(pos.board[square_make(4, 4)] == W_KNIGHT); /* e5 */
  CHECK(board_is_valid(&pos));
}

static void accept_counters(void) {
  /* Compteurs non triviaux : attrape un parseur qui les ecrit en dur
   * (avec "0 1", une valeur codee en dur passe le test par hasard). */
  Position pos;
  board_clear(&pos);
  CHECK(board_from_fen(&pos, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 13 42"));
  CHECK(pos.halfmove_clock == 13);
  CHECK(pos.fullmove_number == 42);
}

static void accept_castling_subsets(void) {
  Position pos;

  /* Sous-ensemble : attrape un parseur qui met CASTLE_ALL des qu'il voit
   * quelque chose, ou qui melange les bits. */
  board_clear(&pos);
  CHECK(board_from_fen(&pos, "r3k2r/8/8/8/8/8/8/R3K2R w Kq - 0 1"));
  CHECK(pos.castling == (CASTLE_WK | CASTLE_BQ));
  CHECK((pos.castling & CASTLE_WQ) == 0);
  CHECK((pos.castling & CASTLE_BK) == 0);

  /* Aucun droit de roque. */
  board_clear(&pos);
  CHECK(board_from_fen(&pos, "r3k2r/8/8/8/8/8/8/R3K2R w - - 0 1"));
  CHECK(pos.castling == 0);

  /* Les quatre, dans un ordre inhabituel : l'ordre ne doit pas compter. */
  board_clear(&pos);
  CHECK(board_from_fen(&pos, "r3k2r/8/8/8/8/8/8/R3K2R w qKQk - 0 1"));
  CHECK(pos.castling == CASTLE_ALL);
}

static void accept_en_passant(void) {
  Position pos;
  board_clear(&pos);
  CHECK(board_from_fen(&pos, FEN_AFTER_E4));

  /* "e3" -> colonne e (4), rangee 3 (index 2). */
  CHECK(pos.ep_square == square_make(4, 2));
  CHECK(pos.ep_square != SQ_NONE);
  CHECK(square_file(pos.ep_square) == 4);
  CHECK(square_rank(pos.ep_square) == 2);
  /* Le pion est bien monte en e4 et a quitte e2. */
  CHECK(pos.board[SQ_E4] == W_PAWN);
  CHECK(pos.board[SQ_E1 + 10] == EMPTY);
}

static void reject_malformed(void) {
  /* Structure : il manque des champs. */
  reject("");
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR");
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w");
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq -");
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0");

  /* Placement : rangee trop courte, trop longue. */
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBN w KQkq - 0 1");
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNRR w KQkq - 0 1");
  reject("rnbqkbnr/ppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");

  /* Placement : trop de rangees, pas assez. */
  reject("rnbqkbnr/pppppppp/8/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  reject("rnbqkbnr/pppppppp/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR/ w KQkq - 0 1");

  /* Placement : caracteres invalides. */
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBxR w KQkq - 0 1");
  reject("rnbqkbnr/pppppppp/9/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
  reject("rnbqkbnr/pppppppp/0/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");

  /* Trait invalide. */
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR x KQkq - 0 1");
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR W KQkq - 0 1");

  /* Droits de roque invalides. */
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KXkq - 0 1");
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w kqKQz - 0 1");

  /* Prise en passant invalide : colonne, rangee. */
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq z3 0 1");
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq e9 0 1");
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq 3e 0 1");

  /* Numero de coup : une FEN valide commence a 1. */
  reject("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 0");

  /* Positions impossibles : aucun roi, deux rois du meme camp. */
  reject("8/8/8/8/8/8/8/8 w - - 0 1");
  reject("4k3/8/8/8/8/8/8/8 w - - 0 1");
  reject("4k3/8/8/8/8/8/8/4K2K w - - 0 1");
  reject("4k1k1/8/8/8/8/8/8/4K3 w - - 0 1");
}

void test_fen(void) {
  accept_startpos();
  accept_kiwipete();
  accept_counters();
  accept_castling_subsets();
  accept_en_passant();
  reject_malformed();
}

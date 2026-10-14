#include "tests.h"

#include <string.h>

#include "board.h"

void test_board(void) {
    Position pos;
    board_clear(&pos);
    CHECK(pos.ep_square == SQ_NONE);
    CHECK(pos.side_to_move == WHITE);
    CHECK(pos.fullmove_number == 1);
    /* Plateau vide : pas de roi, donc invalide. */
    CHECK(!board_is_valid(&pos));

    char buf[6];
    move_to_uci(move_make(SQ_E1 + 10, SQ_E4, MF_DOUBLE_PUSH), buf);
    CHECK(strcmp(buf, "e2e4") == 0);
    move_to_uci(move_make(SQ_A8 - 10, SQ_A8, MF_PROMO_Q), buf);
    CHECK(strcmp(buf, "a7a8q") == 0);

    /* TODO(@toi) phase 1 : decommenter quand board_from_fen est ecrit.
    CHECK(board_from_fen(&pos, FEN_START));
    CHECK(board_is_valid(&pos));
    CHECK(pos.side_to_move == WHITE);
    CHECK(pos.castling == CASTLE_ALL);
    CHECK(pos.board[SQ_E1] == W_KING);
    CHECK(pos.board[SQ_D8] == B_QUEEN);
    CHECK(pos.board[SQ_D4] == EMPTY);
    CHECK(!board_from_fen(&pos, "n'importe quoi"));

    char fen[100];
    board_to_fen(&pos, fen, sizeof fen);
    CHECK(strcmp(fen, FEN_START) == 0);
    */
}

#include "tests.h"

#include "board.h"

void test_board(void) {
    Position pos;
    board_clear(&pos);
    CHECK(pos.ep_square == SQ_NONE);
    CHECK(pos.all == 0ULL);

    /* TODO(@toi) phase 1 : decommenter quand board_from_fen est ecrit.
    CHECK(board_from_fen(&pos, FEN_START));
    CHECK(pos.side_to_move == WHITE);
    CHECK(pos.castling == CASTLE_ALL);
    CHECK(bb_popcount(pos.all) == 32);
    CHECK(board_piece_on(&pos, WHITE, square_make(4, 0)) == KING);
    CHECK(!board_from_fen(&pos, "n'importe quoi"));
    */
}

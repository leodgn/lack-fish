/* test_squares.c -- la geometrie du mailbox 10x12.
 *
 * Ces tests valident la representation elle-meme. Ils doivent passer
 * AVANT que la generation de coups existe : si l'un d'eux echoue, tout
 * ce qui est construit par-dessus sera faux.
 */
#include "tests.h"

#include "attacks.h"
#include "board.h"

void test_squares(void) {
    /* Correspondance case <-> (colonne, rangee). */
    CHECK(square_make(0, 0) == SQ_A1);
    CHECK(square_make(7, 0) == SQ_H1);
    CHECK(square_make(0, 7) == SQ_A8);
    CHECK(square_make(7, 7) == SQ_H8);
    CHECK(SQ_A1 == 21);
    CHECK(SQ_H8 == 98);

    /* Aller-retour sur les 64 cases reelles. */
    for (int rank = 0; rank < 8; rank++) {
        for (int file = 0; file < 8; file++) {
            Square sq = square_make(file, rank);
            CHECK(square_file(sq) == file);
            CHECK(square_rank(sq) == rank);
        }
    }

    /* La case "aucune" est une case de bordure. */
    Position pos;
    board_clear(&pos);
    CHECK(pos.board[SQ_NONE] == OFFBOARD);

    /* board_clear doit poser une bordure intacte : c'est elle qui rend
     * tous les tests de depassement valides. */
    CHECK(pos.board[SQ_A1] == EMPTY);
    CHECK(pos.board[SQ_H8] == EMPTY);
    CHECK(pos.board[SQ_A1 - 1] == OFFBOARD); /* colonne de gauche  */
    CHECK(pos.board[SQ_H1 + 1] == OFFBOARD); /* colonne de droite  */
    CHECK(pos.board[SQ_A1 - 10] == OFFBOARD);
    CHECK(pos.board[SQ_A8 + 10] == OFFBOARD);
    CHECK(pos.board[0] == OFFBOARD);
    CHECK(pos.board[BOARD_SIZE - 1] == OFFBOARD);

    /* Encodage/decodage des coups (Move sur 32 bits en 10x12). */
    Move m = move_make(SQ_E1, SQ_H8, MF_CAPTURE);
    CHECK(move_from(m) == SQ_E1);
    CHECK(move_to(m) == SQ_H8);
    CHECK(move_flag(m) == MF_CAPTURE);
    CHECK(move_is_capture(m));
    CHECK(!move_is_promotion(m));

    Move promo = move_make(SQ_A8 - 10, SQ_A8, MF_PROMO_CAP_Q);
    CHECK(move_promo_type(promo) == QUEEN);
    CHECK(move_is_promotion(promo));
    CHECK(move_is_capture(promo));

    /* Encodage des pieces. */
    CHECK(piece_make(WHITE, KING) == W_KING);
    CHECK(piece_make(BLACK, PAWN) == B_PAWN);
    CHECK(piece_color(B_ROOK) == BLACK);
    CHECK(piece_type(B_ROOK) == ROOK);
    CHECK(piece_type(W_QUEEN) == QUEEN);
    CHECK(!piece_is_real(EMPTY));
    CHECK(!piece_is_real(OFFBOARD));
    CHECK(piece_is_color(W_PAWN, WHITE));
    CHECK(!piece_is_color(W_PAWN, BLACK));
}

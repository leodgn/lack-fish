/* test_attacks.c -- la bordure attrape-t-elle vraiment les debordements ?
 *
 * C'est tout l'interet du mailbox 10x12 : un cavalier en h1 ne doit pas
 * reapparaitre en b3. En 8x8 ce bug passe inapercu (b3 est un index
 * valide) ; ici la case visee doit valoir OFFBOARD.
 */
#include "tests.h"

#include "attacks.h"
#include "board.h"

/* Compte les destinations d'un saut qui restent sur le plateau. */
static int count_jumps(const Position *pos, Square from, const int *dirs) {
    int n = 0;
    for (int i = 0; i < 8; i++)
        if (pos->board[square_offset(from, dirs[i])] != OFFBOARD) n++;
    return n;
}

void test_attacks(void) {
    Position pos;
    board_clear(&pos);

    /* Cavalier : 2 coups dans un coin, 8 au centre, 4 au bord. */
    CHECK(count_jumps(&pos, SQ_A1, DIR_KNIGHT) == 2);
    CHECK(count_jumps(&pos, SQ_H1, DIR_KNIGHT) == 2);
    CHECK(count_jumps(&pos, SQ_A8, DIR_KNIGHT) == 2);
    CHECK(count_jumps(&pos, SQ_H8, DIR_KNIGHT) == 2);
    CHECK(count_jumps(&pos, SQ_D4, DIR_KNIGHT) == 8);
    CHECK(count_jumps(&pos, SQ_A1 + 30, DIR_KNIGHT) == 4); /* a4, sur le bord */

    /* Le cas precis qui pique en 8x8 : depuis h1, le saut "+1 rangee,
     * +2 colonnes" doit sortir du plateau. */
    CHECK(pos.board[square_offset(SQ_H1, 12)] == OFFBOARD);
    CHECK(pos.board[square_offset(SQ_H1, 21)] == OFFBOARD);
    /* ... alors que les deux vrais coups, f2 et g3, restent dedans. */
    CHECK(square_offset(SQ_H1, 8) == square_make(5, 1));  /* f2 */
    CHECK(square_offset(SQ_H1, 19) == square_make(6, 2)); /* g3 */

    /* Roi : 3 coups dans un coin, 8 au centre. */
    CHECK(count_jumps(&pos, SQ_A1, DIR_KING) == 3);
    CHECK(count_jumps(&pos, SQ_H8, DIR_KING) == 3);
    CHECK(count_jumps(&pos, SQ_D4, DIR_KING) == 8);

    /* Detection d'attaque sur un plateau quasi vide. */
    pos.board[SQ_D4] = W_ROOK;
    pos.board[SQ_E1] = W_KING;
    pos.board[SQ_E8] = B_KING;
    CHECK(attacks_square(&pos, SQ_D1, WHITE));               /* la tour descend la colonne d */
    CHECK(attacks_square(&pos, SQ_H8 - 10, WHITE) == false); /* h7 : hors des rayons */
    CHECK(attacks_square(&pos, SQ_A1 + 30, WHITE));          /* a4 : rangee 4 */
    CHECK(!attacks_square(&pos, SQ_D4, BLACK));

    /* Un bloqueur arrete le rayon. Plateau reduit a la tour et au
     * bloqueur : avec le roi en e1, d1 resterait attaquee par le roi. */
    board_clear(&pos);
    pos.board[SQ_D4] = W_ROOK;
    CHECK(attacks_square(&pos, SQ_D1, WHITE));
    pos.board[SQ_D1 + 10] = B_PAWN; /* d2 */
    CHECK(!attacks_square(&pos, SQ_D1, WHITE));
    CHECK(attacks_square(&pos, SQ_D1 + 10, WHITE)); /* la tour prend en d2 */

    /* Roi en echec. */
    board_clear(&pos);
    pos.board[SQ_E1] = W_KING;
    pos.board[SQ_E8] = B_KING;
    CHECK(board_is_valid(&pos));
    CHECK(!board_in_check(&pos, WHITE));
    pos.board[SQ_E4] = B_ROOK;
    CHECK(board_in_check(&pos, WHITE));
    CHECK(attacks_king_square(&pos, WHITE) == SQ_E1);
}

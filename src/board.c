#include "board.h"

#include <stdio.h>
#include <string.h>

#include "bitboard.h"

void board_clear(Position *pos) {
    memset(pos, 0, sizeof *pos);
    pos->ep_square       = SQ_NONE;
    pos->fullmove_number = 1;
}

void board_refresh_occupancy(Position *pos) {
    for (int c = 0; c < NB_COLORS; c++) {
        Bitboard occ = 0ULL;
        for (int pt = 0; pt < NB_PIECE_TYPES; pt++)
            occ |= pos->pieces[c][pt];
        pos->occupancy[c] = occ;
    }
    pos->all = pos->occupancy[WHITE] | pos->occupancy[BLACK];
}

bool board_from_fen(Position *pos, const char *fen) {
    (void)pos;
    (void)fen;
    return false; /* TODO(@toi) phase 1 */
}

void board_to_fen(const Position *pos, char *buf, size_t size) {
    (void)pos;
    if (size > 0) buf[0] = '\0'; /* TODO */
}

PieceType board_piece_on(const Position *pos, Color c, Square sq) {
    for (int pt = 0; pt < NB_PIECE_TYPES; pt++)
        if (bb_test(pos->pieces[c][pt], sq)) return (PieceType)pt;
    return NO_PIECE_TYPE;
}

void move_to_uci(Move m, char *buf) {
    static const char promo_char[] = "  nbrq";
    Square from = move_from(m), to = move_to(m);
    int i           = 0;
    buf[i++]        = (char)('a' + square_file(from));
    buf[i++]        = (char)('1' + square_rank(from));
    buf[i++]        = (char)('a' + square_file(to));
    buf[i++]        = (char)('1' + square_rank(to));
    PieceType promo = move_promo_type(m);
    if (promo != NO_PIECE_TYPE) buf[i++] = promo_char[promo];
    buf[i] = '\0';
}

void board_print(const Position *pos) {
    static const char *symbols[NB_COLORS] = {"PNBRQK", "pnbrqk"};
    for (int rank = 7; rank >= 0; rank--) {
        printf("%d  ", rank + 1);
        for (int file = 0; file < 8; file++) {
            Square sq = square_make(file, rank);
            char ch   = '.';
            for (int c = 0; c < NB_COLORS; c++) {
                PieceType pt = board_piece_on(pos, (Color)c, sq);
                if (pt != NO_PIECE_TYPE) ch = symbols[c][pt];
            }
            putchar(ch);
        }
        putchar('\n');
    }
    printf("\n   abcdefgh\n");
    printf("trait: %s\n", pos->side_to_move == WHITE ? "blancs" : "noirs");
}

bool board_is_square_attacked(const Position *pos, Square sq, Color by) {
    (void)pos;
    (void)sq;
    (void)by;
    return false; /* TODO(@dev-C1) phase 1 */
}

bool board_in_check(const Position *pos, Color c) {
    Bitboard king = pos->pieces[c][KING];
    if (king == 0ULL) return false;
    return board_is_square_attacked(pos, bb_lsb(king), (Color)(1 - c));
}

bool board_do_move(const Position *pos, Move m, Position *out) {
    (void)m;
    *out = *pos;
    return false; /* TODO(@dev-C1) phase 1 */
}

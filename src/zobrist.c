#include "zobrist.h"

/* Tables dimensionnees sur tout le mailbox (120 cases) : les entrees de
 * bordure sont inutilisees, ce qui evite toute conversion d'index. */
static uint64_t rnd_pieces[13][BOARD_SIZE]; /* indexe par Piece */
static uint64_t rnd_castling[16];
static uint64_t rnd_ep_file[8];
static uint64_t rnd_side;

/* xorshift64 : PRNG deterministe, pas besoin de rand(). */
static uint64_t xorshift64(uint64_t *state) {
    uint64_t x = *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    return *state = x;
}

void zobrist_init(void) {
    uint64_t s = 0x9E3779B97F4A7C15ULL;
    for (int p = 0; p < 13; p++)
        for (int sq = 0; sq < BOARD_SIZE; sq++)
            rnd_pieces[p][sq] = xorshift64(&s);
    for (int i = 0; i < 16; i++)
        rnd_castling[i] = xorshift64(&s);
    for (int i = 0; i < 8; i++)
        rnd_ep_file[i] = xorshift64(&s);
    rnd_side = xorshift64(&s);
}

uint64_t zobrist_key(const Position *pos) {
    uint64_t key = 0;

    for (int rank = 0; rank < 8; rank++) {
        for (int file = 0; file < 8; file++) {
            Square sq = square_make(file, rank);
            Piece p   = pos->board[sq];
            if (piece_is_real(p)) key ^= rnd_pieces[p][sq];
        }
    }

    key ^= rnd_castling[pos->castling & CASTLE_ALL];
    if (pos->ep_square != SQ_NONE) key ^= rnd_ep_file[square_file(pos->ep_square)];
    if (pos->side_to_move == BLACK) key ^= rnd_side;
    return key;
}

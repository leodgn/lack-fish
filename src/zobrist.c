#include "zobrist.h"

#include "bitboard.h"

static uint64_t rnd_pieces[NB_COLORS][NB_PIECE_TYPES][NB_SQUARES];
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
    for (int c = 0; c < NB_COLORS; c++)
        for (int pt = 0; pt < NB_PIECE_TYPES; pt++)
            for (int sq = 0; sq < NB_SQUARES; sq++)
                rnd_pieces[c][pt][sq] = xorshift64(&s);
    for (int i = 0; i < 16; i++)
        rnd_castling[i] = xorshift64(&s);
    for (int i = 0; i < 8; i++)
        rnd_ep_file[i] = xorshift64(&s);
    rnd_side = xorshift64(&s);
}

uint64_t zobrist_key(const Position *pos) {
    uint64_t key = 0;
    for (int c = 0; c < NB_COLORS; c++) {
        for (int pt = 0; pt < NB_PIECE_TYPES; pt++) {
            Bitboard bb = pos->pieces[c][pt];
            while (bb)
                key ^= rnd_pieces[c][pt][bb_pop_lsb(&bb)];
        }
    }
    key ^= rnd_castling[pos->castling & CASTLE_ALL];
    if (pos->ep_square != SQ_NONE) key ^= rnd_ep_file[square_file(pos->ep_square)];
    if (pos->side_to_move == BLACK) key ^= rnd_side;
    return key;
}

#include "perft.h"

#include <stdio.h>

#include "bitboard.h"
#include "board.h"
#include "movegen.h"

uint64_t perft(const Position *pos, int depth) {
    if (depth == 0) return 1;

    MoveList list;
    movegen_pseudo_legal(pos, &list);

    uint64_t nodes = 0;
    for (int i = 0; i < list.count; i++) {
        Position next;
        if (!board_do_move(pos, list.moves[i], &next)) continue;
        nodes += (depth == 1) ? 1 : perft(&next, depth - 1);
    }
    return nodes;
}

uint64_t perft_divide(const Position *pos, int depth) {
    MoveList list;
    movegen_pseudo_legal(pos, &list);

    uint64_t total = 0;
    for (int i = 0; i < list.count; i++) {
        Position next;
        Move m = list.moves[i];
        if (!board_do_move(pos, m, &next)) continue;
        uint64_t n = (depth <= 1) ? 1 : perft(&next, depth - 1);
        total += n;
        printf("%c%c%c%c: %llu\n", 'a' + square_file(move_from(m)),
               '1' + square_rank(move_from(m)), 'a' + square_file(move_to(m)),
               '1' + square_rank(move_to(m)), (unsigned long long)n);
    }
    printf("\nNodes searched: %llu\n", (unsigned long long)total);
    return total;
}

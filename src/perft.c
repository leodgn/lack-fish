#include "perft.h"

#include <stdio.h>

#include "attacks.h"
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
    char buf[6];
    move_to_uci(m, buf);
    printf("%s: %llu\n", buf, (unsigned long long)n);
  }
  printf("\nNodes searched: %llu\n", (unsigned long long)total);
  return total;
}

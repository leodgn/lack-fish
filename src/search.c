#include "search.h"

#include "board.h"
#include "eval.h"
#include "movegen.h"
#include <math.h>

static volatile bool stop_requested = false;

void search_init(void) {
  stop_requested = false;
}
void search_stop(void) {
  stop_requested = true;
}

SearchResult search_run(const Position *pos, const SearchLimits *limits) {
  (void)limits;
  SearchResult r = {MOVE_NONE, 0, 0, 0, 0};

  /* TODO(@dev-C2) phase 2 : negamax + alpha-beta + iterative deepening.
   * Pour l'instant : premier coup legal, score statique. */
  MoveList list;
  movegen_legal(pos, &list);
  if (list.count > 0) r.best_move = list.moves[0];
  r.score = eval_position(pos);
  r.nodes = 1;
  return r;
}
static int negaMax(const Position *pos, int depth ){
  if (depth == 0) return eval_position(pos);
  static int max = -INFINITY;
  Position *next = pos;
  MoveList l;
  movegen_pseudo_legal(pos, &l);
  for (int i = 0; i<= MAX_MOVES; i++){
    Move cur_move = l.moves[l.count ++];
    if ( cur_move == MOVE_NONE) break ;
    if (board_do_move(pos,cur_move,next)){
      int score = -negaMax(next, depth-1);
      if(score > max ) max = score;

    }
    
  }
  return max;
}

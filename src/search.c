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
  Move best_move;
  int score = negaMax(pos,limits->depth, &best_move);
  r.best_move  = best_move;
}
static int negaMax(const Position *pos, int depth, Move *best_move){
  if (depth == 0) return eval_position(pos);
  int max = -INFINITY;
  MoveList l;
  movegen_pseudo_legal(pos, &l);
  for (int i = 0; i<= MAX_MOVES; i++){
    Move cur_move = l.moves[l.count ++];
    if ( cur_move == MOVE_NONE) break ;
    Position next;
    if (board_do_move(pos,cur_move,&next)){
      int score = -negaMax(&next, depth-1, NULL);
      if(score > max ){
        max = score;
        if (best_move) *best_move = l.moves[i];
      }

    }
  }
  return max;
}

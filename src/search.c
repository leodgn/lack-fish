#include "search.h"

#include "board.h"
#include "eval.h"
#include "movegen.h"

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

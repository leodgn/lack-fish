#include "search.h"

#include "board.h"
#include "eval.h"
#include "movegen.h"
#include "types.h"
#include <stdio.h>

/* Profondeur fixe quand l'interface n'en impose pas. Une partie se joue a la
 * pendule : l'interface envoie wtime/btime et PAS de depth, donc
 * limits->depth vaut 0, ce qui signifie "illimite" (voir search.h). Faute de
 * gestion du temps, on se fixe une profondeur en dur plutot que de chercher
 * a l'infini. A remplacer par l'approfondissement iteratif + movetime_ms. */
#define SEARCH_FIXED_DEPTH 4

static volatile bool stop_requested = false;

void search_init(void) {
  stop_requested = false;
}
void search_stop(void) {
  stop_requested = true;
}

static int nega_max(const Position *pos, int depth, int alpha, int beta, Move *best_move) {
  if (depth == 0) return eval_position(pos);
  int max = -EVAL_INFINITE;
  MoveList l;

  movegen_pseudo_legal(pos, &l);
  bool has_legal = false;

  for (int i = 0; i < l.count; i++) {
    Move cur_move = l.moves[i];
    Position next;

    if (!board_do_move(pos, cur_move, &next)) continue;
    has_legal = true;

    int score = -nega_max(&next, depth - 1, -beta, -alpha, NULL);
    if (score > max) {
      max = score;
      if (score > alpha) alpha = score;
      if (best_move != NULL) *best_move = l.moves[i];
    }
    if (score >= beta) return max;
  }

  /* Aucun coup legal : mat ou pat. Rendre max (-EVAL_INFINITE) serait faux,
   * ce n'est pas un score mais une borne. Pas de distance de mat ici : un mat
   * proche et un mat lointain se valent, ce qui suffit pour l'instant. */
  if (!has_legal) return board_in_check(pos, pos->side_to_move) ? -EVAL_MATE : 0;

  return max;
}

SearchResult search_run(const Position *pos, const SearchLimits *limits) {
  SearchResult r = {MOVE_NONE, 0, 0, 0, 0};

  /* TODO(@dev-C2) phase 2 : alpha-beta, approfondissement iteratif et respect
   * de limits->movetime_ms. Pour l'instant : negamax a profondeur fixe. */
  const int depth = (limits->depth > 0) ? limits->depth : SEARCH_FIXED_DEPTH;

  /* MOVE_NONE et pas 1 : si negaMax ne trouve aucun coup, uci_loop sait
   * traduire MOVE_NONE en "bestmove 0000", alors que 1 est un coup bidon. */
  Move best_move = MOVE_NONE;
  int score      = nega_max(pos, depth, -EVAL_INFINITE, EVAL_INFINITE, &best_move);

  r.best_move = best_move;
  r.score     = score;
  r.depth     = depth;
  return r;
}

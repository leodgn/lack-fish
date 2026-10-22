#include "search.h"

#include "board.h"
#include "eval.h"
#include "movegen.h"
#include "types.h"
#include <stdint.h>
#include <stdio.h>
#include <time.h>

/* Profondeur fixe quand l'interface n'en impose pas. Une partie se joue a la
 * pendule : l'interface envoie wtime/btime et PAS de depth, donc
 * limits->depth vaut 0, ce qui signifie "illimite" (voir search.h). Faute de
 * gestion du temps, on se fixe une profondeur en dur plutot que de chercher
 * a l'infini. A remplacer par l'approfondissement iteratif + movetime_ms. */
#define MAX_PV 64

static volatile bool stop_requested = false;

typedef struct {
  uint64_t deadline;
  uint64_t nodes;
  bool aborted;
} SearchCtx;

static uint64_t now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

void search_init(void) {
  stop_requested = false;
}
void search_stop(void) {
  stop_requested = true;
}

static int nega_max(const Position *pos, int depth, int alpha, int beta, Move *best_move,
                    SearchCtx *s) {
  s->nodes++;
  if ((s->nodes & 2047) == 0 && now_ms() >= s->deadline) s->aborted = true;
  if (stop_requested || s->aborted) return 0;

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

    int score = -nega_max(&next, depth - 1, -beta, -alpha, NULL, s);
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
  SearchResult r = {MOVE_NONE, -EVAL_INFINITE, 0, 0, 0};
  SearchCtx ctx  = {(limits->movetime_ms > 0) ? now_ms() + limits->movetime_ms : UINT64_MAX, 0,
                    false};

  const int max_depth = (limits->depth > 0) ? limits->depth : MAX_PV;

  for (int d = 1; d <= max_depth; d++) {
    Move iter_move = MOVE_NONE;
    int score      = nega_max(pos, d, -EVAL_INFINITE, EVAL_INFINITE, &iter_move, &ctx);

    if (ctx.aborted || stop_requested) break;

    r.best_move = iter_move;
    r.score     = score;
    r.depth     = d;
    r.nodes     = ctx.nodes;
  }
  return r;
}

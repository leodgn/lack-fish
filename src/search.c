#include "search.h"

#include "board.h"
#include "eval.h"
#include "movegen.h"
#include "tt.h"
#include "types.h"
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <string.h>

#define MAX_PV 64

static volatile bool stop_requested = false;

typedef struct {
  uint64_t start, deadline, nodes;
  bool aborted;
  uint64_t keys[MAX_SEARCH_PLY];
  int root_len;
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

static int nega_max(const Position *pos, int depth, int alpha, int beta, int ply,
                    Move *best_move, SearchCtx *s) {
  s->nodes++;
  if ((s->nodes & 2047) == 0 && now_ms() >= s->deadline) s->aborted = true;
  if (stop_requested || s->aborted) return 0;

  const int idx = s->root_len + ply;
  s->keys[idx]  = pos->key;
  if (ply != 0) {
    // Règle des 50 coups (à modifier plus tard pour le cas ou le coup d'après est un mat)
    if (pos->halfmove_clock >= 100) return 0;

    int lo = idx - pos->halfmove_clock;
    if (lo < 0) lo = 0;
    for (int i = idx - 2; i >= lo; i -= 2) {
      if (s->keys[i] == pos->key) return 0;
    }
  }

  if (depth == 0) return eval_position(pos);
  int max = -EVAL_INFINITE;
  MoveList l;

  movegen_pseudo_legal(pos, &l);
  bool has_legal = false;

  Move tt_move = MOVE_NONE;
  TTEntry e;
  if (tt_probe(pos->key, &e)) tt_move = e.best_move;

  if (tt_move != MOVE_NONE) {
    for (int i = 0; i < l.count; i++) {
      if (l.moves[i] != tt_move) continue;
      Move t     = l.moves[0];
      l.moves[0] = tt_move;
      l.moves[i] = t;
      break;
    }
  }

  const int alpha_orig = alpha;
  Move local_best      = MOVE_NONE;

  for (int i = 0; i < l.count; i++) {
    Move cur_move = l.moves[i];
    Position next;

    if (!board_do_move(pos, cur_move, &next)) continue;
    has_legal = true;

    int score = -nega_max(&next, depth - 1, -beta, -alpha, ply + 1, NULL, s);
    if (score > max) {
      max        = score;
      local_best = l.moves[i];
      if (score > alpha) alpha = score;
      if (best_move != NULL) *best_move = l.moves[i];
    }
    if (score >= beta) {
      tt_store(pos->key, local_best, max, depth, TT_LOWER);
      return max;
    }
  }

  /* Aucun coup legal : mat ou pat. Rendre max (-EVAL_INFINITE) serait faux,
   * ce n'est pas un score mais une borne. Le mat est note -EVAL_MATE + ply :
   * plus il est loin de la racine, moins il est grave, donc le moteur donne
   * le mat le plus court et retarde celui qu'il subit. */
  if (!has_legal) return board_in_check(pos, pos->side_to_move) ? -EVAL_MATE + ply : 0;

  const TTFlag flag = (max > alpha_orig) ? TT_EXACT : TT_UPPER;
  tt_store(pos->key, local_best, max, depth, flag);
  return max;
}

SearchResult search_run(const Position *pos, const SearchLimits *limits) {
  SearchResult r = {MOVE_NONE, -EVAL_INFINITE, 0, 0, 0};
  SearchCtx ctx  = {
      .start    = now_ms(),
      .deadline = (limits->movetime_ms > 0) ? now_ms() + limits->movetime_ms : UINT64_MAX,
      .nodes    = 0,
      .aborted  = false,
      .root_len = 0,
  };

  int k = limits->history_len - 1;
  if (k > pos->halfmove_clock) k = pos->halfmove_clock;
  if (k > MAX_REP_HISTORY) k = MAX_REP_HISTORY;
  if (k < 0) k = 0;
  if (limits->history != NULL && k > 0)
    memcpy(ctx.keys, limits->history + (limits->history_len - 1 - k),
           (size_t)k * sizeof(uint64_t));
  ctx.root_len = k;

  int max_depth = (limits->depth > 0) ? limits->depth : MAX_PV;
  if (max_depth > MAX_PV) max_depth = MAX_PV;

  for (int d = 1; d <= max_depth; d++) {
    Move iter_move = MOVE_NONE;
    int score      = nega_max(pos, d, -EVAL_INFINITE, EVAL_INFINITE, 0, &iter_move, &ctx);

    if (ctx.aborted || stop_requested) break;

    if (limits->on_iteration != NULL) {
      int mate_in = 0;
      if (score > EVAL_MATE - MAX_PV)
        mate_in = (EVAL_MATE - score + 1) / 2;
      else if (score < -EVAL_MATE + MAX_PV)
        mate_in = -(EVAL_MATE + score + 1) / 2;
      const SearchInfo info = {.depth   = d,
                               .score   = score,
                               .mate_in = mate_in,
                               .nodes   = ctx.nodes,
                               .time_ms = now_ms() - ctx.start,
                               .pv      = NULL,
                               .pv_len  = 0};
      limits->on_iteration(&info);
    }

    r.best_move = iter_move;
    r.score     = score;
    r.depth     = d;
    r.nodes     = ctx.nodes;
  }
  return r;
}

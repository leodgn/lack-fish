#include "search.h"

#include "board.h"
#include "eval.h"
#include "movegen.h"
#include "tt.h"
#include "types.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static volatile bool stop_requested = false;

/* Etat d'UNE recherche, detruit avec elle. Tout ce qui doit survivre d'un go
 * au suivant vit ailleurs (la table de transposition), et tout ce qui est
 * ecrit depuis l'exterieur reste global (stop_requested). */
typedef struct {
  uint64_t start, deadline, nodes;
  bool aborted;

  /* Cles des positions : la fenetre reversible d'AVANT la racine en tete
   * (root_len entrees), puis le chemin courant, a l'indice root_len + ply.
   *
   * Indexe par ply et non par halfmove_clock : ply augmente de 1 a chaque
   * niveau, donc un noeud ne relit que des cases ecrites par ses propres
   * ancetres. halfmove_clock, lui, retombe a 0 sur une capture, et une
   * branche soeur ecraserait alors les cases basses. */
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

/* Compte le noeud et dit s'il faut rendre la main. La pendule n'est lue qu'un
 * noeud sur 2048 : clock_gettime coute bien plus cher qu'un noeud. */
static bool count_node_and_stop(SearchCtx *s) {
  s->nodes++;
  if ((s->nodes & 2047) == 0 && now_ms() >= s->deadline) s->aborted = true;
  return stop_requested || s->aborted;
}

/* Nulle par repetition ou par la regle des 50 coups. `idx` est l'indice de la
 * position courante dans s->keys, deja ecrit par l'appelant.
 *
 * JAMAIS appelee a la racine : y renvoyer 0 laisserait best_move a MOVE_NONE,
 * donc un "bestmove 0000" que l'arbitre compte comme coup illegal. */
static bool is_draw_by_rule(const SearchCtx *s, const Position *pos, int idx) {
  /* 50 coups = 100 demi-coups. TODO: un mat au 100e demi-coup reste un mat. */
  if (pos->halfmove_clock >= 100) return true;

  /* On remonte de 2 en 2 : a distance impaire ce n'est pas le meme camp au
   * trait, la position ne peut pas etre identique. halfmove_clock borne la
   * remontee, au-dela une capture ou une poussee rend toute repetition
   * impossible. La PREMIERE repetition suffit : le cycle est forcable, donc
   * la nulle est acquise, et attendre la troisieme couterait de la
   * profondeur pour rien. */
  int lo = idx - pos->halfmove_clock;
  if (lo < 0) lo = 0;
  for (int i = idx - 2; i >= lo; i -= 2)
    if (s->keys[i] == pos->key) return true;

  return false;
}

#define TT_MOVE_SCORE (1 << 20)
#define BASE_SCORE (1000)

typedef struct {
  MoveList l;
  int scores[MAX_MOVES];
  int index;
} MovePicker;

static const int order_value[NB_PIECE_TYPES] = {1, 3, 3, 5, 9, 10};

static inline int capture_score(const PieceType victim, const PieceType agressor) {
  return order_value[victim] * 10 - order_value[agressor];
}

static int score_move(const Position *pos, Move m) {
  if (!move_is_capture(m) && !move_is_promotion(m)) return 0;

  if (move_flag(m) == MF_EP_CAPTURE) return BASE_SCORE + capture_score(PAWN, PAWN);

  int total_score = 0;
  if (move_is_promotion(m))
    total_score = 10 * (order_value[move_promo_type(m)] - order_value[PAWN]);

  if (move_is_capture(m)) {
    const PieceType victim    = piece_type(pos->board[move_to(m)]);
    const PieceType aggressor = piece_type(pos->board[move_from(m)]);
    total_score += capture_score(victim, aggressor);
  }

  return total_score + BASE_SCORE;
}

static void picker_init(MovePicker *mp, const Position *pos, bool captures_only, Move tt_move) {
  if (captures_only) {
    movegen_captures(pos, &mp->l);
  } else {
    movegen_pseudo_legal(pos, &mp->l);
  }

  for (int i = 0; i < mp->l.count; i++) {
    mp->scores[i] = score_move(pos, mp->l.moves[i]);
  }

  // Put a big score off the tt_move (eval first)
  if (tt_move != MOVE_NONE) {
    for (int i = 0; i < mp->l.count; i++) {
      if (mp->l.moves[i] == tt_move) mp->scores[i] = TT_MOVE_SCORE;
    }
  }

  mp->index = 0;
}

static Move picker_next(MovePicker *mp) {
  const int idx = mp->index;
  if (mp->index >= mp->l.count) return MOVE_NONE;

  int best = mp->index;
  for (int i = mp->index + 1; i < mp->l.count; i++)
    if (mp->scores[i] > mp->scores[best]) best = i;

  // Swap the actuel move on index and the found best
  Move tmp_m        = mp->l.moves[idx];
  int tmp_score     = mp->scores[idx];
  mp->l.moves[idx]  = mp->l.moves[best];
  mp->scores[idx]   = mp->scores[best];
  mp->l.moves[best] = tmp_m;
  mp->scores[best]  = tmp_score;
  return mp->l.moves[mp->index++];
}

static int quiesce(const Position *pos, int alpha, int beta, SearchCtx *s) {
  if (count_node_and_stop(s)) return 0;

  const int stand_pat = eval_position(pos);

  if (stand_pat >= beta) return stand_pat;

  int max = stand_pat;
  if (stand_pat > alpha) alpha = stand_pat;
  MovePicker mp;
  picker_init(&mp, pos, true, MOVE_NONE);

  for (Move m = picker_next(&mp); m != MOVE_NONE; m = picker_next(&mp)) {
    Position next;
    if (!board_do_move(pos, m, &next)) continue;
    const int score = -quiesce(&next, -beta, -alpha, s);

    if (score > max) {
      max = score;
      if (score > alpha) alpha = score;
    }
    if (score >= beta) return max;
  }
  return max;
}

static int nega_max(const Position *pos, int depth, int alpha, int beta, int ply,
                    Move *best_move, SearchCtx *s) {
  if (count_node_and_stop(s)) return 0;

  const int idx = s->root_len + ply;
  s->keys[idx]  = pos->key;
  if (ply != 0 && is_draw_by_rule(s, pos, idx)) return 0;

  if (depth == 0) return quiesce(pos, alpha, beta, s);

  const int alpha_orig = alpha;
  int max              = -EVAL_INFINITE;
  Move local_best      = MOVE_NONE;
  bool has_legal       = false;

  TTEntry e;
  const bool hit = tt_probe(pos->key, &e);

  MovePicker mp;
  picker_init(&mp, pos, false, hit ? e.best_move : MOVE_NONE);

  for (Move m = picker_next(&mp); m != MOVE_NONE; m = picker_next(&mp)) {
    Position next;
    if (!board_do_move(pos, m, &next)) continue;
    has_legal = true;

    const int score = -nega_max(&next, depth - 1, -beta, -alpha, ply + 1, NULL, s);
    if (score > max) {
      max        = score;
      local_best = m;
      if (score > alpha) alpha = score;
      if (best_move != NULL) *best_move = m;
    }
    if (score >= beta) {
      tt_store(pos->key, local_best, max, depth, TT_LOWER);
      return max;
    }
  }

  if (!has_legal) return board_in_check(pos, pos->side_to_move) ? -EVAL_MATE + ply : 0;

  tt_store(pos->key, local_best, max, depth, (max > alpha_orig) ? TT_EXACT : TT_UPPER);
  return max;
}

/* Score de mat -> distance EN COUPS pour SearchInfo.mate_in, 0 si ce n'est pas
 * un mat. La conversion demi-coups -> coups se fait ici, l'appelant n'a pas a
 * connaitre la convention EVAL_MATE - distance. */
static int mate_distance(int score) {
  if (score > EVAL_MATE - MAX_PV) return (EVAL_MATE - score + 1) / 2;
  if (score < -EVAL_MATE + MAX_PV) return -(EVAL_MATE + score + 1) / 2;
  return 0;
}

/* Recopie en tete de s->keys la fenetre reversible qui precede la racine, et
 * renvoie sa taille (le root_len du contexte). */
static int load_history(SearchCtx *s, const Position *pos, const SearchLimits *limits) {
  /* La derniere entree de l'historique est la racine elle-meme : nega_max la
   * reecrira a root_len + 0, on ne garde donc que ce qui la precede. */
  int k = limits->history_len - 1;
  if (k > pos->halfmove_clock) k = pos->halfmove_clock; /* au-dela : irreversible */
  if (k > MAX_REP_HISTORY) k = MAX_REP_HISTORY;         /* borne la taille de keys[] */
  if (k < 0) k = 0;

  if (limits->history != NULL && k > 0)
    memcpy(s->keys, limits->history + (limits->history_len - 1 - k),
           (size_t)k * sizeof(uint64_t));

  return k;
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
  ctx.root_len = load_history(&ctx, pos, limits);

  stop_requested = false;

  int max_depth = (limits->depth > 0) ? limits->depth : MAX_PV;
  if (max_depth > MAX_PV) max_depth = MAX_PV;

  Move first_move = MOVE_NONE;

  for (int d = 1; d <= max_depth; d++) {
    Move iter_move  = MOVE_NONE;
    const int score = nega_max(pos, d, -EVAL_INFINITE, EVAL_INFINITE, 0, &iter_move, &ctx);

    if (ctx.aborted || stop_requested) {
      if (iter_move != MOVE_NONE) first_move = iter_move;
      break;
    }

    if (limits->on_iteration != NULL) {
      const SearchInfo info = {.depth   = d,
                               .score   = score,
                               .mate_in = mate_distance(score),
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

  if (r.best_move == MOVE_NONE && first_move != MOVE_NONE) {
    r.best_move = first_move;
    r.nodes     = ctx.nodes;
  }
  return r;
}

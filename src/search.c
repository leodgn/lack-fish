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
  /* 50 coups = 100 demi-coups. TODO : un mat au 100e demi-coup reste un mat. */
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

/* Met le coup de la table de transposition en tete de liste. Seul tri pour
 * l'instant : ni MVV-LVA, ni killer moves, ni history. */
static void order_moves(MoveList *l, uint64_t key) {
  TTEntry e;
  if (!tt_probe(key, &e) || e.best_move == MOVE_NONE) return;

  for (int i = 0; i < l->count; i++) {
    if (l->moves[i] != e.best_move) continue;
    Move first  = l->moves[0];
    l->moves[0] = e.best_move;
    l->moves[i] = first;
    return;
  }
}

static int nega_max(const Position *pos, int depth, int alpha, int beta, int ply,
                    Move *best_move, SearchCtx *s) {
  if (count_node_and_stop(s)) return 0;

  /* Ecrite meme a la racine : les descendants la relisent pour detecter
   * qu'ils y reviennent. */
  const int idx = s->root_len + ply;
  s->keys[idx]  = pos->key;
  if (ply != 0 && is_draw_by_rule(s, pos, idx)) return 0;

  if (depth == 0) return eval_position(pos);

  MoveList l;
  movegen_pseudo_legal(pos, &l);
  order_moves(&l, pos->key);

  const int alpha_orig = alpha;
  int max              = -EVAL_INFINITE;
  Move local_best      = MOVE_NONE;
  bool has_legal       = false;

  for (int i = 0; i < l.count; i++) {
    Position next;
    if (!board_do_move(pos, l.moves[i], &next)) continue;
    has_legal = true;

    const int score = -nega_max(&next, depth - 1, -beta, -alpha, ply + 1, NULL, s);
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

  /* MAX_PV borne ply, donc l'indice dans ctx.keys : une profondeur venue de
   * l'exterieur ("go depth 200") ecrirait hors du tableau. */
  int max_depth = (limits->depth > 0) ? limits->depth : MAX_PV;
  if (max_depth > MAX_PV) max_depth = MAX_PV;

  for (int d = 1; d <= max_depth; d++) {
    Move iter_move  = MOVE_NONE;
    const int score = nega_max(pos, d, -EVAL_INFINITE, EVAL_INFINITE, 0, &iter_move, &ctx);

    /* Une iteration interrompue est jetee : tous les coups n'ont pas ete vus,
     * son score est faux. */
    if (ctx.aborted || stop_requested) break;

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
  return r;
}

/* search.c -- recherche alpha-beta a approfondissement iteratif.
 *
 * Trois etages : search_run enchaine les profondeurs croissantes, nega_max
 * explore l'arbre, quiesce prolonge l'exploration sur les captures pour ne pas
 * evaluer une position en pleine bataille.
 */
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

/* Score du coup venant de la table : assez grand pour passer devant toutes les
 * captures. */
#define TT_MOVE_SCORE (1 << 20)

/* Plancher des captures et des promotions, qui les place devant les coups
 * calmes, notes 0. */
#define BASE_SCORE (1000)

/* Au-dela, un score n'est plus une evaluation mais une annonce de mat, dont la
 * valeur encode une distance. */
#define MATE_BOUND (EVAL_MATE - MAX_PV)

/* Pose de l'exterieur par search_stop, relu entre deux noeuds. */
static volatile bool stop_requested = false;

/* Valeurs approximatives servant au tri des coups, pas a l'evaluation. */
static const int order_value[NB_PIECE_TYPES] = {1, 3, 3, 5, 9, 10};

/* Coups d'un noeud et leur score de tri. Ils en sortent un par un, du mieux
 * note au moins bien note. */
typedef struct {
  MoveList l;
  int scores[MAX_MOVES];
  int index;
} MovePicker;

/* Ce que la table de transposition sait d'un noeud. */
typedef struct {
  bool is_cutoff;
  int score;
  Move move;
} TTLookup;

/* Etat d'une seule recherche. Ce qui doit survivre d'un coup au suivant vit
 * dans la table de transposition, pas ici. */
typedef struct {
  uint64_t start, deadline, nodes;
  bool aborted;
  uint64_t keys[MAX_SEARCH_PLY];
  int root_len;
} SearchCtx;

void search_init(void) {
  stop_requested = false;
}

void search_stop(void) {
  stop_requested = true;
}

/* MVV-LVA : prendre la piece la plus forte avec la plus faible d'abord. */
static inline int capture_score(const PieceType victim, const PieceType agressor) {
  return order_value[victim] * 10 - order_value[agressor];
}

/* Score de tri d'un coup. Les coups calmes valent tous 0 : il manque encore
 * les killers et l'historique pour les departager. */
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

/* Genere les coups du noeud et calcule leur score de tri. Le coup venant de la
 * table, s'il y en a un, passe devant tous les autres. */
static void picker_init(MovePicker *mp, const Position *pos, bool captures_only, Move tt_move) {
  if (captures_only) {
    movegen_captures(pos, &mp->l);
  } else {
    movegen_pseudo_legal(pos, &mp->l);
  }

  for (int i = 0; i < mp->l.count; i++) {
    mp->scores[i] = score_move(pos, mp->l.moves[i]);
  }

  if (tt_move != MOVE_NONE) {
    for (int i = 0; i < mp->l.count; i++) {
      if (mp->l.moves[i] == tt_move) mp->scores[i] = TT_MOVE_SCORE;
    }
  }

  mp->index = 0;
}

/* Rend le meilleur coup restant, ou MOVE_NONE s'il n'en reste aucun.
 *
 * La selection se fait a la demande plutot qu'en triant toute la liste : un
 * noeud qui coupe des le premier ou le deuxieme coup ne paie pas le tri des
 * autres, et c'est le cas le plus frequent. */
static Move picker_next(MovePicker *mp) {
  const int idx = mp->index;
  if (mp->index >= mp->l.count) return MOVE_NONE;

  int best = mp->index;
  for (int i = mp->index + 1; i < mp->l.count; i++)
    if (mp->scores[i] > mp->scores[best]) best = i;

  /* Echange le meilleur trouve avec la position courante. */
  Move tmp_m        = mp->l.moves[idx];
  int tmp_score     = mp->scores[idx];
  mp->l.moves[idx]  = mp->l.moves[best];
  mp->scores[idx]   = mp->scores[best];
  mp->l.moves[best] = tmp_m;
  mp->scores[best]  = tmp_score;
  return mp->l.moves[mp->index++];
}

/* Horloge monotone, en millisecondes. */
static uint64_t now_ms(void);

/* Compte le noeud et dit s'il faut rendre la main. L'horloge n'est lue qu'un
 * noeud sur 2048, un appel systeme coutant bien plus cher qu'un noeud. */
static bool count_node_and_stop(SearchCtx *s);

/* Nulle par repetition ou par la regle des 50 coups. `idx` est l'indice de la
 * position courante dans s->keys, que l'appelant a deja renseigne.
 *
 * A ne pas appeler a la racine : ce noeud doit designer un coup a jouer, et
 * rendre un score sans explorer le laisserait vide. */
static bool is_draw_by_rule(const SearchCtx *s, const Position *pos, int idx);

/* Les annonces de mat comptent une distance : depuis la racine dans la
 * recherche, depuis le noeud dans la table. Ces deux fonctions passent d'une
 * convention a l'autre, sans quoi un mat relu a un autre ply serait annonce a
 * une distance fausse. Les scores ordinaires passent inchanges. */
static int score_to_tt(int score, int ply);
static int score_from_tt(int score, int ply);

/* Consulte la table pour ce noeud, sans rien y ecrire.
 *
 * La coupure demande deux conditions : une entree obtenue au moins aussi
 * profond que la recherche en cours, et un contenu concluant face a la fenetre
 * courante. Un score exact l'est toujours ; une borne inferieure seulement si
 * elle atteint deja beta ; une borne superieure seulement si elle reste sous
 * alpha.
 *
 * Pas de coupure a la racine, ce noeud devant designer un coup a jouer. */
static TTLookup consult_tt(const Position *pos, int depth, int alpha, int beta, int ply);

/* Unique chemin d'ecriture vers la table.
 *
 * N'ecrit rien si la recherche a ete interrompue : un noeud abandonne rend 0
 * par convention, et comme la table n'est pas videe entre deux coups, ce 0
 * servirait plus tard de vraie borne.
 *
 * C'est aussi le seul endroit ou les scores de mat changent de convention,
 * donc aucun appelant ne risque de l'oublier. */
static void store_result(const SearchCtx *s, const Position *pos, Move best, int score,
                         int depth, int ply, TTFlag flag);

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

  const TTLookup tt = consult_tt(pos, depth, alpha, beta, ply);
  if (tt.is_cutoff) return tt.score;

  MovePicker mp;
  picker_init(&mp, pos, false, tt.move);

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
      store_result(s, pos, local_best, max, depth, ply, TT_LOWER);
      return max;
    }
  }

  /* Aucun coup legal : mat si le roi est attaque, pat sinon. Retirer ply rend
   * un mat proche preferable a un mat lointain. */
  if (!has_legal) return board_in_check(pos, pos->side_to_move) ? -EVAL_MATE + ply : 0;

  store_result(s, pos, local_best, max, depth, ply, (max > alpha_orig) ? TT_EXACT : TT_UPPER);
  return max;
}

/* Traduit un score de mat en nombre de coups pour SearchInfo.mate_in, et rend 0
 * si ce n'est pas un mat. L'appelant n'a ainsi pas a savoir comment les mats
 * sont notes. */
static int mate_distance(int score);

/* Recopie en tete de s->keys les cles des demi-coups joues avant la racine, et
 * rend leur nombre.
 *
 * Seule la partie reversible est gardee : avant une capture ou une poussee de
 * pion, aucune position ne peut plus se repeter. La derniere cle de
 * l'historique est la racine elle-meme, que nega_max reecrira. */
static int load_history(SearchCtx *s, const Position *pos, const SearchLimits *limits);

SearchResult search_run(const Position *pos, const SearchLimits *limits) {
  SearchResult r = {MOVE_NONE, -EVAL_INFINITE, 0, 0, 0};
  SearchCtx ctx  = {
      .start    = now_ms(),
      .deadline = (limits->movetime_ms > 0) ? now_ms() + limits->movetime_ms : UINT64_MAX,
      .nodes    = 0,
      .aborted  = false,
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

  /* Le temps a manque avant la fin de la profondeur 1 : n'importe quel coup
   * legal vaut mieux que pas de coup du tout. */
  if (r.best_move == MOVE_NONE && first_move != MOVE_NONE) {
    r.best_move = first_move;
    r.nodes     = ctx.nodes;
  }
  return r;
}

static uint64_t now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static bool count_node_and_stop(SearchCtx *s) {
  s->nodes++;
  if ((s->nodes & 2047) == 0 && now_ms() >= s->deadline) s->aborted = true;
  return stop_requested || s->aborted;
}

static int score_to_tt(int score, int ply) {
  if (score > MATE_BOUND) return score + ply;
  if (score < -MATE_BOUND) return score - ply;
  return score;
}

static int score_from_tt(int score, int ply) {
  if (score > MATE_BOUND) return score - ply;
  if (score < -MATE_BOUND) return score + ply;
  return score;
}

static int mate_distance(int score) {
  if (score > EVAL_MATE - MAX_PV) return (EVAL_MATE - score + 1) / 2;
  if (score < -EVAL_MATE + MAX_PV) return -(EVAL_MATE + score + 1) / 2;
  return 0;
}

static TTLookup consult_tt(const Position *pos, int depth, int alpha, int beta, int ply) {
  TTLookup out = {.is_cutoff = false, .score = 0, .move = MOVE_NONE};

  TTEntry e;
  if (!tt_probe(pos->key, &e)) return out;

  out.move = e.best_move;
  if (e.depth < depth || ply == 0) return out;

  const int score = score_from_tt(e.score, ply);
  switch (e.flag) {
  case TT_EXACT:
    out.is_cutoff = true;
    break;
  case TT_LOWER:
    out.is_cutoff = score >= beta;
    break;
  case TT_UPPER:
    out.is_cutoff = score <= alpha;
    break;
  }
  if (out.is_cutoff) out.score = score;

  return out;
}

static void store_result(const SearchCtx *s, const Position *pos, Move best, int score,
                         int depth, int ply, TTFlag flag) {
  if (s->aborted || stop_requested) return;
  tt_store(pos->key, best, score_to_tt(score, ply), depth, flag);
}

static int load_history(SearchCtx *s, const Position *pos, const SearchLimits *limits) {
  int k = limits->history_len - 1;
  if (k > pos->halfmove_clock) k = pos->halfmove_clock;
  if (k > MAX_REP_HISTORY) k = MAX_REP_HISTORY;
  if (k < 0) k = 0;

  if (limits->history != NULL && k > 0)
    memcpy(s->keys, limits->history + (limits->history_len - 1 - k),
           (size_t)k * sizeof(uint64_t));

  return k;
}

static bool is_draw_by_rule(const SearchCtx *s, const Position *pos, int idx) {
  /* 50 coups = 100 demi-coups. TODO: un mat au 100e demi-coup reste un mat. */
  if (pos->halfmove_clock >= 100) return true;

  int lo = idx - pos->halfmove_clock;
  if (lo < 0) lo = 0;
  for (int i = idx - 2; i >= lo; i -= 2)
    if (s->keys[i] == pos->key) return true;

  return false;
}

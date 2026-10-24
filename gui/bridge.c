#include "bridge.h"

#include "attacks.h"
#include "board.h"
#include "movegen.h"
#include "search.h"
#include "tt.h"
#include "zobrist.h"
#include "eval.h"

static Position g_pos;          /* la partie en cours : seul bridge.c la voit */
static Move g_last = MOVE_NONE; /* dernier coup joué */

/* Cles Zobrist de toutes les positions de la partie, la position actuelle en
 * dernier. Donnees a la recherche pour qu'elle evite les repetitions, et
 * utilisees par bridge_game_state pour la nulle par triple repetition. */
static uint64_t g_history[MAX_GAME_PLY];
static int g_hist_len = 0;

/* Score de la derniere recherche du moteur, point de vue des BLANCS.
 * Invalide tant que le moteur n'a pas joue. */
static int g_search_white  = 0;
static bool g_search_valid = false;

void bridge_init(void) {
  zobrist_init();
  search_init();
  tt_init(64); /* table de transposition : 64 Mo */
  board_from_fen(&g_pos, FEN_START);
  g_last                  = MOVE_NONE;
  g_search_valid          = false;
  g_hist_len              = 0;
  g_history[g_hist_len++] = g_pos.key; /* la position de depart compte aussi */
}

void bridge_shutdown(void) {
  tt_free();
}

/* Joue un coup deja verifie legal et met a jour tout l'etat de la partie. */
static void play_move(Move m) {
  Position next;
  board_do_move(&g_pos, m, &next);
  g_pos  = next;
  g_last = m;
  if (g_hist_len < MAX_GAME_PLY) g_history[g_hist_len++] = g_pos.key;
}

/* Nombre de fois ou la position actuelle est apparue dans la partie. */
static int repetition_count(void) {
  int n = 0;
  for (int i = 0; i < g_hist_len; i++)
    if (g_history[i] == g_pos.key) n++;
  return n;
}

char bridge_piece_at(int file, int rank) {
  static const char PIECE_CHARS[] = "PNBRQKpnbrqk";
  Piece p                         = g_pos.board[square_make(file, rank)];
  if (!piece_is_real(p)) return '\0';
  return PIECE_CHARS[p - 1];
}

bool bridge_white_to_move(void) {
  return g_pos.side_to_move == WHITE;
}

int bridge_targets(int from_file, int from_rank, bool targets[8][8]) {
  MoveList list;
  movegen_legal(&g_pos, &list);
  const Square from = square_make(from_file, from_rank);
  int n             = 0;
  for (int f = 0; f < 8; f++) {
    for (int r = 0; r < 8; r++) {
      targets[f][r] = false;
    }
  }
  for (int i = 0; i < list.count; i++) {
    Move m = list.moves[i];
    if (move_from(m) != from) continue;
    Square to = move_to(m);
    int f     = square_file(to);
    int r     = square_rank(to);
    if (!targets[f][r]) {
      targets[f][r] = true;
      n++;
    }
  }
  return n;
}
static PieceType promo_type(char c) {
  switch (c) {
  case 'r':
    return ROOK;
  case 'b':
    return BISHOP;
  case 'n':
    return KNIGHT;
  default:
    return QUEEN;
  }
}

bool bridge_play(int from_file, int from_rank, int to_file, int to_rank, char promo) {
  MoveList list;
  movegen_legal(&g_pos, &list);
  const Square from = square_make(from_file, from_rank);
  const Square to   = square_make(to_file, to_rank);

  for (int i = 0; i < list.count; i++) {
    Move m = list.moves[i];
    if (move_from(m) != from || move_to(m) != to) continue;
    if (move_is_promotion(m) && move_promo_type(m) != promo_type(promo))
      continue; // par defaut dame à modif plus tard
    play_move(m);
    return true;
  }
  return false;
}

bool bridge_engine_move(int movetime_ms) {
  /* Champs nommes : ceux qui ne sont pas cites valent 0 (depth = illimitee,
   * on_iteration = NULL). C'est le temps qui arrete la recherche. */
  SearchLimits limits = {
      .movetime_ms = (uint64_t)movetime_ms,
      .history     = g_history,
      .history_len = g_hist_len,
  };
  SearchResult r = search_run(&g_pos, &limits);
  if (r.best_move == MOVE_NONE) return false;
  /* r.score est du point de vue du camp qui a cherche : a convertir AVANT
   * play_move, qui change le camp au trait. */
  g_search_white = (g_pos.side_to_move == WHITE) ? r.score : -r.score;
  g_search_valid = true;
  play_move(r.best_move);
  return true;
}

bool bridge_search_eval(int *white_cp, int *mate_in) {
  if (!g_search_valid) return false;
  *white_cp = g_search_white;
  *mate_in  = 0;

  int a = g_search_white < 0 ? -g_search_white : g_search_white;
  if (a > EVAL_MATE - MAX_PV) { /* meme seuil que search.c */
    /* Le score vaut EVAL_MATE - (demi-coups jusqu'au mat), compte AVANT le
     * coup du moteur. Ce coup est joue : il en reste plies - 1, et le camp
     * qui mate y joue ((plies - 1) + 1) / 2 = plies / 2 coups. */
    int moves = (EVAL_MATE - a) / 2;
    if (moves < 1) moves = 1; /* le moteur vient de mater : c'est la fin */
    *mate_in = (g_search_white > 0) ? moves : -moves;
  }
  return true;
}

GameState bridge_game_state(void) {
  MoveList list;
  movegen_legal(&g_pos, &list);
  if (list.count == 0)
    return board_in_check(&g_pos, g_pos.side_to_move) ? GAME_CHECKMATE : GAME_STALEMATE;
  /* Les nulles apres le mat : un mat compte meme sur une position repetee. */
  if (repetition_count() >= 3) return GAME_REPETITION;
  if (g_pos.halfmove_clock >= 100) return GAME_FIFTY;
  return GAME_ON;
}

bool bridge_last_move(int *from_file, int *from_rank, int *to_file, int *to_rank) {
  if (g_last == MOVE_NONE) return false;
  Square from = move_from(g_last);
  Square to   = move_to(g_last);
  *from_file  = square_file(from);
  *from_rank  = square_rank(from);
  *to_file    = square_file(to);
  *to_rank    = square_rank(to);
  return true;
}

bool bridge_king_in_check(int *file, int *rank) {
  Color us = g_pos.side_to_move;
  if (!board_in_check(&g_pos, us)) return false;
  Square k = attacks_king_square(&g_pos, us);
  *file    = square_file(k);
  *rank    = square_rank(k);
  return true;
}
bool bridge_is_promotion(int from_file, int from_rank, int to_file, int to_rank) {
  MoveList list;
  movegen_legal(&g_pos, &list);
  const Square from = square_make(from_file, from_rank);
  const Square to   = square_make(to_file, to_rank);

  for (int i = 0; i < list.count; i++) {
    Move m = list.moves[i];
    if (move_from(m) == from && move_to(m) == to) return move_is_promotion(m);
  }
  return false;
}

int bridge_static_eval(void) {
  int s = eval_position(&g_pos); /* point de vue du camp au trait */
  return g_pos.side_to_move == WHITE ? s : -s;
}

void bridge_piece_counts(int counts[12]) {
  for (int i = 0; i < 12; i++)
    counts[i] = 0;
  for (int rank = 0; rank < 8; rank++) {
    for (int file = 0; file < 8; file++) {
      Piece p = g_pos.board[square_make(file, rank)];
      if (piece_is_real(p)) counts[p - 1]++; /* W_PAWN = 1 -> 0, ..., B_KING = 12 -> 11 */
    }
  }
}

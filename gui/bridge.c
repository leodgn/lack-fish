#include "bridge.h"

#include "board.h"
#include "search.h"
#include "zobrist.h"
#include "movegen.h"
#include "attacks.h"

static Position g_pos;   /* la partie en cours : seul bridge.c la voit */
static Move g_last = MOVE_NONE; /* dernier coup joué */

void bridge_init(void) {
  zobrist_init();
  search_init();
  board_from_fen(&g_pos,FEN_START);
}

char bridge_piece_at(int file, int rank) {
  static const char PIECE_CHARS[] = "PNBRQKpnbrqk";
  Piece p = g_pos.board[square_make(file, rank)];
  if (!piece_is_real(p)) return '\0';
  return PIECE_CHARS[p - 1];
}

bool bridge_white_to_move(void){
    return g_pos.side_to_move == WHITE;
}

int bridge_targets(int from_file, int from_rank, bool targets[8][8]){
    MoveList list;
    movegen_legal(&g_pos, &list);
    const Square from = square_make(from_file,from_rank);
    int n = 0;
    for (int f = 0; f < 8; f++){
        for (int r = 0; r < 8; r++){
            targets[f][r]= false;
        }
    }
    for ( int i = 0; i < list.count; i++){
        Move m = list.moves[i];
        if ( move_from(m) != from) continue;
        Square to = move_to(m);
        int f = square_file(to);
        int r = square_rank(to);
        if (!targets[f][r]){
            targets[f][r] = true;
            n++;
        }
    }
    return n;
}
static PieceType promo_type(char c) {
  switch (c) {
  case 'r': return ROOK;
  case 'b': return BISHOP;
  case 'n': return KNIGHT;
  default:  return QUEEN;     
  }
}

bool bridge_play(int from_file, int from_rank, int to_file, int to_rank, char promo){
    MoveList list;
    movegen_legal(&g_pos, &list);
    const Square from = square_make(from_file, from_rank);
    const Square to   = square_make(to_file, to_rank);

    for (int i = 0; i < list.count; i++){
        Move m = list.moves[i];
        if (move_from(m) != from || move_to(m)!= to) continue;
        if (move_is_promotion(m) && move_promo_type(m) != promo_type(promo)) continue; //par defaut dame à modif plus tard
        Position next;
        board_do_move(&g_pos, m, &next);
        g_pos = next;
        g_last = m;
        return true;
    }   
    return false;
}

bool bridge_engine_move(int depth) {
  SearchLimits limits = {depth, 0, 0, NULL};   /* profondeur fixe, pas de temps, pas de callback */
  SearchResult r = search_run(&g_pos, &limits);
  if (r.best_move == MOVE_NONE) return false;
  Position next;
  board_do_move(&g_pos, r.best_move, &next);
  g_pos = next;
  g_last = r.best_move;
  return true;
}

GameState bridge_game_state(void) {
  MoveList list;
  movegen_legal(&g_pos, &list);
  if (list.count > 0) return GAME_ON;
  if (board_in_check(&g_pos, g_pos.side_to_move)) {
    return GAME_CHECKMATE;
  }
  return GAME_STALEMATE;
}

bool bridge_last_move(int *from_file, int *from_rank, int *to_file, int *to_rank) {
  if (g_last == MOVE_NONE) return false;
  Square from =  move_from(g_last);
  Square to = move_to(g_last);
  *from_file = square_file(from);
  *from_rank = square_rank(from);
  *to_file = square_file(to);
  *to_rank = square_rank(to);
  return true;
}

bool bridge_king_in_check(int *file, int *rank) {
  Color us = g_pos.side_to_move;
  if (!board_in_check(&g_pos, us)) return false;
  Square k = attacks_king_square(&g_pos, us);
  *file = square_file(k);
  *rank = square_rank(k);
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
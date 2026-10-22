#include "bridge.h"

#include "board.h"
#include "search.h"
#include "zobrist.h"

static Position g_pos;   /* la partie en cours : seul bridge.c la voit */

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
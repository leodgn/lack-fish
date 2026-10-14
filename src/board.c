#include "board.h"

#include <stdio.h>
#include <string.h>

#include "attacks.h"
#include "zobrist.h"

/* Caracteres FEN, indexes par Piece (EMPTY exclu). */
static const char PIECE_CHARS[] = "PNBRQKpnbrqk";

static bool parse_placement(Position *pos, const char *s) {
  const char *p = s;
  int file      = 0;
  int rank      = 7;

  while (*p) {
    switch (*p) {
    case '/':
      rank--;
      if (file != 8 || rank < 0) return false;
      file = 0;
      break;
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
      file += *p - '0';
      break;
    default: {
      const char *found = strchr(PIECE_CHARS, *p);
      if (found == NULL) return false;

      if (file < 0 || file > 7 || rank < 0 || rank > 7) return false;

      Piece piece                         = (Piece)(found - PIECE_CHARS + 1);
      pos->board[square_make(file, rank)] = piece;
      file++;

      break;
    }
    }
    p++;
  }

  if (file != 8 || rank != 0) return false;
  return true;
}

static bool parse_casteling(Position *pos, const char *s) {
  const char *r = s;
  if (*r == '-')
    pos->castling = 0;
  else
    while (*r) {
      switch (*r) {
      case 'K':
        pos->castling |= CASTLE_WK;
        break;
      case 'Q':
        pos->castling |= CASTLE_WQ;
        break;
      case 'k':
        pos->castling |= CASTLE_BK;
        break;
      case 'q':
        pos->castling |= CASTLE_BQ;
        break;
      default:
        return false;
      }
      r++;
    }
  return true;
}

static bool parse_side(Position *pos, const char *s) {
  if (s[0] == 'w')
    pos->side_to_move = WHITE;
  else if (s[0] == 'b')
    pos->side_to_move = BLACK;
  else
    return false;
  return true;
}

static bool parse_ep(Position *pos, const char *s) {
  if (s[0] == '-') {

  } else {
    if (s[0] < 'a' || s[0] > 'h') return false;
    if (s[1] < '1' || s[1] > '8') return false;
    pos->ep_square = square_make(s[0] - 'a', s[1] - '1');
  }
  return true;
}

void board_clear(Position *pos) {
  memset(pos, 0, sizeof *pos);

  /* Toute la grille est hors-plateau... */
  for (int i = 0; i < BOARD_SIZE; i++)
    pos->board[i] = OFFBOARD;
  /* ... sauf les 64 cases reelles. */
  for (int rank = 0; rank < 8; rank++)
    for (int file = 0; file < 8; file++)
      pos->board[square_make(file, rank)] = EMPTY;

  pos->side_to_move    = WHITE;
  pos->ep_square       = SQ_NONE;
  pos->fullmove_number = 1;
}

bool board_is_valid(const Position *pos) {
  /* La bordure doit etre intacte : c'est elle qui garantit que tous les
   * tests de depassement fonctionnent. */
  for (int i = 0; i < BOARD_SIZE; i++) {
    bool real = (i / 10 >= 2 && i / 10 <= 9) && (i % 10 >= 1 && i % 10 <= 8);
    if (!real && pos->board[i] != OFFBOARD) return false;
    if (real && pos->board[i] == OFFBOARD) return false;
  }
  /* Exactement un roi par camp. */
  for (int c = 0; c < NB_COLORS; c++) {
    int kings = 0;
    for (int rank = 0; rank < 8; rank++)
      for (int file = 0; file < 8; file++)
        if (pos->board[square_make(file, rank)] == piece_make((Color)c, KING)) kings++;
    if (kings != 1) return false;
  }
  return true;
}

bool board_from_fen(Position *pos, const char *fen) {
  Position tmp;
  board_clear(&tmp);

  char placement[80], trait[2], roques[5], ep[3];
  unsigned halfmove, fullmove;

  if (sscanf(fen, "%79s %1s %4s %2s %u %u", placement, trait, roques, ep, &halfmove,
             &fullmove) != 6)
    return false;

  if (!(parse_placement(&tmp, placement))) return false;
  if (!(parse_side(&tmp, trait))) return false;
  if (!(parse_casteling(&tmp, roques))) return false;
  if (!(parse_ep(&tmp, ep))) return false;

  tmp.halfmove_clock = halfmove;
  if (fullmove < 1) return false;
  tmp.fullmove_number = fullmove;

  tmp.key = zobrist_key(&tmp);

  if (!board_is_valid(&tmp)) return false;
  *pos = tmp;
  return true;
}

void board_to_fen(const Position *pos, char *buf, size_t size) {
  (void)pos;
  if (size > 0) buf[0] = '\0'; /* TODO(@toi) phase 1 */
}

void move_to_uci(Move m, char *buf) {
  static const char promo_char[] = " nbrq"; /* indexe par PieceType */
  Square from = move_from(m), to = move_to(m);
  int i           = 0;
  buf[i++]        = (char)('a' + square_file(from));
  buf[i++]        = (char)('1' + square_rank(from));
  buf[i++]        = (char)('a' + square_file(to));
  buf[i++]        = (char)('1' + square_rank(to));
  PieceType promo = move_promo_type(m);
  if (promo != NO_PIECE_TYPE) buf[i++] = promo_char[promo];
  buf[i] = '\0';
}

void board_print(const Position *pos) {
  for (int rank = 7; rank >= 0; rank--) {
    printf("%d  ", rank + 1);
    for (int file = 0; file < 8; file++) {
      Piece p = pos->board[square_make(file, rank)];
      putchar(piece_is_real(p) ? PIECE_CHARS[p - 1] : '.');
    }
    putchar('\n');
  }
  printf("\n   abcdefgh\n");
  printf("trait: %s\n", pos->side_to_move == WHITE ? "blancs" : "noirs");
}

bool board_in_check(const Position *pos, Color c) {
  Square king = attacks_king_square(pos, c);
  if (king == SQ_NONE) return false;
  return attacks_square(pos, king, color_opposite(c));
}

bool board_do_move(const Position *pos, Move m, Position *out) {
  (void)m;
  *out = *pos;
  return false; /* TODO(@dev-C1) phase 1 */
}

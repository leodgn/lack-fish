#include "movegen.h"

#include "attacks.h"
#include "board.h"

static void add_pawn_moves(MoveList *list, Color us, Square from, Square to, bool capture) {
  if (square_rank(to) == pawn_promo_rank(us)) {
    const MoveFlag base = capture ? MF_PROMO_CAP_N : MF_PROMO_N;
    for (int i = 0; i < 4; i++) {
      movelist_add(list, move_make(from, to, (MoveFlag)(base + i)));
    }
    return;
  }
  movelist_add(list, move_make(from, to, capture ? MF_CAPTURE : MF_QUIET));
}

static void gen_pawn(const Position *pos, MoveList *list, Color us, Square from) {
  const int up     = pawn_push_dir(us);
  const Square one = square_offset(from, up);

  if (pos->board[one] == EMPTY) {
    add_pawn_moves(list, us, from, one, false);
    if (square_rank(from) == pawn_start_rank(us)) {
      const Square two = square_offset(one, up);
      if (pos->board[two] == EMPTY) {
        movelist_add(list, move_make(from, two, MF_DOUBLE_PUSH));
      }
    }
  }

  for (int i = 0; i < 2; i++) {
    const Square to    = square_offset(from, DIR_PAWN_CAPTURE[us][i]);
    const Piece target = pos->board[to];
    if (piece_is_color(target, color_opposite(us)))
      add_pawn_moves(list, us, from, to, true);
    else if (to == pos->ep_square)
      movelist_add(list, move_make(from, to, MF_EP_CAPTURE));
  }
}

/* Coups d'une piece depuis `from`, par la geometrie de DIR_TABLE : cavalier,
 * fou, tour, dame, roi. Le roque n'est pas ici (c'est un coup par camp, pas
 * par case), et le pion non plus (poussee et capture ne vont pas dans les
 * memes directions) -- sur un PAWN, DIR_COUNT vaut 0 et la fonction ne fait
 * donc rien.
 *
 * C'est le motif mailbox 10x12 : la boucle exterieure prend une direction,
 * l'interieure la suit jusqu'a la bordure ou une piece. Le test de sortie du
 * plateau est la simple lecture `target == OFFBOARD`, identique pour toutes
 * les pieces et toutes les directions. */
static void gen_piece(const Position *pos, MoveList *list, Color us, PieceType pt,
                      Square from) {
  for (int d = 0; d < DIR_COUNT[pt]; d++) {
    const int dir = DIR_TABLE[pt][d];
    for (Square to = square_offset(from, dir);; to = square_offset(to, dir)) {
      const Piece target = pos->board[to];
      if (target == OFFBOARD) break;
      if (target == EMPTY) {
        movelist_add(list, move_make(from, to, MF_QUIET));
        if (!PIECE_SLIDES[pt]) break; /* cavalier, roi : une seule case */
        continue;                     /* glissante : on suit le rayon   */
      }
      /* target est forcement une vraie piece : EMPTY et OFFBOARD sont deja
       * ecartes, donc piece_color est valide ici. */
      if (piece_color(target) != us) movelist_add(list, move_make(from, to, MF_CAPTURE));
      break; /* rayon bloque, par un ami comme par un ennemi */
    }
  }
}

static void gen_castle(const Position *pos, MoveList *list, Color us) {
  const Color them = color_opposite(us);
  const bool white = (us == WHITE);

  /* Les cases concernees, cote roi et cote dame. */
  const Square e = white ? SQ_E1 : SQ_E8; /* case du roi      */
  const Square f = white ? SQ_F1 : SQ_F8; /* transit, petit   */
  const Square g = white ? SQ_G1 : SQ_G8; /* arrivee, petit   */
  const Square d = white ? SQ_D1 : SQ_D8; /* transit, grand   */
  const Square c = white ? SQ_C1 : SQ_C8; /* arrivee, grand   */
  const Square b = white ? SQ_B1 : SQ_B8; /* a vider seulement */

  /* Un roi en echec interdit les DEUX roques : on le teste une fois, et on
   * economise un attacks_square (qui coute 8 rayons). */
  if (attacks_square(pos, e, them)) return;

  if ((pos->castling & (white ? CASTLE_WK : CASTLE_BK)) && pos->board[f] == EMPTY &&
      pos->board[g] == EMPTY && !attacks_square(pos, f, them))
    movelist_add(list, move_make(e, g, MF_CASTLE_KING));

  if ((pos->castling & (white ? CASTLE_WQ : CASTLE_BQ)) && pos->board[d] == EMPTY &&
      pos->board[c] == EMPTY && pos->board[b] == EMPTY && !attacks_square(pos, d, them))
    movelist_add(list, move_make(e, c, MF_CASTLE_QUEEN));
}

void movegen_pseudo_legal(const Position *pos, MoveList *list) {
  movelist_clear(list);
  const Color us = pos->side_to_move;

  for (int rank = 0; rank < 8; rank++) {
    for (int file = 0; file < 8; file++) {
      const Square from = square_make(file, rank);
      const Piece p     = pos->board[from];
      if (!piece_is_color(p, us)) continue;
      const PieceType pt = piece_type(p);

      if (pt == PAWN)
        gen_pawn(pos, list, us, from);
      else
        gen_piece(pos, list, us, pt, from);
    }
  }
  gen_castle(pos, list, us);
}

void movegen_captures(const Position *pos, MoveList *list) {
  /* TODO: make a real generator, not just a sort */
  MoveList all;
  movegen_pseudo_legal(pos, &all);
  movelist_clear(list);
  for (int i = 0; i < all.count; i++)
    if (move_is_capture(all.moves[i]) || move_is_promotion(all.moves[i]))
      movelist_add(list, all.moves[i]);
}

void movegen_legal(const Position *pos, MoveList *list) {
  MoveList pseudo;
  movegen_pseudo_legal(pos, &pseudo);
  movelist_clear(list);
  for (int i = 0; i < pseudo.count; i++) {
    Position next;
    if (board_do_move(pos, pseudo.moves[i], &next)) movelist_add(list, pseudo.moves[i]);
  }
}

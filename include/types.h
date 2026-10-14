/* types.h -- types de base partages par tout le moteur.
 *
 * CONVENTIONS GELEES (ne pas changer sans accord de l'equipe) :
 *
 *  - Cases : 0..63, a1 = 0, b1 = 1, ..., h1 = 7, a2 = 8, ..., h8 = 63.
 *    square = rank * 8 + file     (rank 0 = 1ere rangee, file 0 = colonne a)
 *
 *  - Bitboard : uint64_t, le bit i correspond a la case i.
 *    TOUJOURS ecrire 1ULL << sq, JAMAIS 1 << sq (UB si sq >= 31).
 *
 *  - Move : uint16_t compacte -> voir move_make() plus bas.
 */
#ifndef LF_TYPES_H
#define LF_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint64_t Bitboard;
typedef uint8_t Square;
typedef uint16_t Move;

#define SQ_NONE 64
#define MOVE_NONE ((Move)0)

enum { NB_SQUARES = 64, NB_COLORS = 2, NB_PIECE_TYPES = 6 };

typedef enum { WHITE = 0, BLACK = 1 } Color;

/* Types de pieces, index dans Position.pieces[color][type]. */
typedef enum {
    PAWN          = 0,
    KNIGHT        = 1,
    BISHOP        = 2,
    ROOK          = 3,
    QUEEN         = 4,
    KING          = 5,
    NO_PIECE_TYPE = 6
} PieceType;

/* Droits de roque, masque de 4 bits dans Position.castling. */
enum {
    CASTLE_WK  = 1, /* blanc, petit roque  (O-O)   */
    CASTLE_WQ  = 2, /* blanc, grand roque  (O-O-O) */
    CASTLE_BK  = 4,
    CASTLE_BQ  = 8,
    CASTLE_ALL = 15
};

/* ---- Encodage des coups -------------------------------------------------
 * bits  0..5  : case de depart
 * bits  6..11 : case d'arrivee
 * bits 12..15 : flags (voir MoveFlag)
 */
typedef enum {
    MF_QUIET        = 0,
    MF_DOUBLE_PUSH  = 1,
    MF_CASTLE_KING  = 2,
    MF_CASTLE_QUEEN = 3,
    MF_CAPTURE      = 4,
    MF_EP_CAPTURE   = 5,
    MF_PROMO_N      = 8,
    MF_PROMO_B      = 9,
    MF_PROMO_R      = 10,
    MF_PROMO_Q      = 11,
    MF_PROMO_CAP_N  = 12,
    MF_PROMO_CAP_B  = 13,
    MF_PROMO_CAP_R  = 14,
    MF_PROMO_CAP_Q  = 15
} MoveFlag;

static inline Move move_make(Square from, Square to, MoveFlag flag) {
    return (Move)((uint16_t)from | ((uint16_t)to << 6) | ((uint16_t)flag << 12));
}
static inline Square move_from(Move m) {
    return (Square)(m & 0x3F);
}
static inline Square move_to(Move m) {
    return (Square)((m >> 6) & 0x3F);
}
static inline MoveFlag move_flag(Move m) {
    return (MoveFlag)((m >> 12) & 0xF);
}

static inline bool move_is_promotion(Move m) {
    return move_flag(m) >= MF_PROMO_N;
}
static inline bool move_is_capture(Move m) {
    MoveFlag f = move_flag(m);
    return f == MF_CAPTURE || f == MF_EP_CAPTURE || f >= MF_PROMO_CAP_N;
}
/* Piece obtenue par la promotion, NO_PIECE_TYPE si le coup n'est pas une promo. */
static inline PieceType move_promo_type(Move m) {
    if (!move_is_promotion(m)) return NO_PIECE_TYPE;
    return (PieceType)(KNIGHT + ((move_flag(m) - MF_PROMO_N) & 3));
}

/* ---- Position ----------------------------------------------------------
 * On fait du COPY-MAKE : position_do_move() ecrit dans une nouvelle Position
 * au lieu de modifier puis annuler. C'est ~ce que couterait un make/unmake
 * mal fait, et ca supprime toute une famille de bugs.
 */
typedef struct {
    Bitboard pieces[NB_COLORS][NB_PIECE_TYPES];
    Bitboard occupancy[NB_COLORS];
    Bitboard all; /* occupancy[WHITE] | occupancy[BLACK] */
    Color side_to_move;
    uint8_t castling;        /* masque CASTLE_*                     */
    Square ep_square;        /* SQ_NONE si pas de prise en passant  */
    uint16_t halfmove_clock; /* demi-coups depuis capture/poussee   */
    uint16_t fullmove_number;
    uint64_t key; /* cle de Zobrist                      */
} Position;

/* Taille max d'une liste de coups legaux (le record connu est 218). */
#define MAX_MOVES 256

typedef struct {
    Move moves[MAX_MOVES];
    int count;
} MoveList;

#endif /* LF_TYPES_H */

/* types.h -- types de base partages par tout le moteur.
 *
 * CONVENTIONS GELEES (ne pas changer sans accord de l'equipe)
 *
 * ---- Representation du plateau : MAILBOX 10x12 ------------------------
 *
 * Le plateau est un tableau de 120 cases : 12 rangees de 10 colonnes. Les
 * 64 cases reelles sont entourees d'une bordure de cases OFFBOARD.
 *
 *   110 111 112 113 114 115 116 117 118 119   <-- bordure
 *   100 101 102 103 104 105 106 107 108 109   <-- bordure
 *    90 | 91  92  93  94  95  96  97  98 | 99     rangee 8  (a8 = 91)
 *    80 | 81  82  83  84  85  86  87  88 | 89     rangee 7
 *    ...
 *    20 | 21  22  23  24  25  26  27  28 | 29     rangee 1  (a1 = 21)
 *    10  11  12  13  14  15  16  17  18  19   <-- bordure
 *     0   1   2   3   4   5   6   7   8   9   <-- bordure
 *
 * POURQUOI 10x12 PLUTOT QUE 8x8 : un deplacement qui sort du plateau
 * atterrit TOUJOURS sur une case OFFBOARD, jamais de l'autre cote du
 * plateau. Le test de bord est donc une simple lecture de tableau,
 * identique pour toutes les pieces et toutes les directions :
 *
 *     if (pos->board[sq + offset] == OFFBOARD) continue;
 *
 * En 8x8, un cavalier en h1 (case 7) avec l'offset "+1 rangee, +2
 * colonnes" (+10) tombe sur la case 17 = b3 : un index parfaitement
 * valide, dans les bornes, qu'aucun test ne detecte. Il faudrait ecrire
 * un controle de debordement de colonne pour chaque direction de chaque
 * piece -- et en oublier un seul suffit a fausser perft.
 *
 * Dimensions de la bordure : 2 rangees en haut et en bas, car le cavalier
 * saute 2 rangees. Une seule colonne de chaque cote suffit, car un
 * debordement de 2 colonnes atterrit sur la colonne de bordure de la
 * rangee voisine (index -1 d'une rangee == index 9 de la precedente).
 */
#ifndef LF_TYPES_H
#define LF_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- Cases ------------------------------------------------------------ */

typedef uint8_t Square;

#define BOARD_SIZE 120 /* 12 rangees x 10 colonnes */
#define NB_REAL_SQUARES 64

/* La case 0 est une case de bordure : board[SQ_NONE] vaut donc OFFBOARD,
 * ce qui rend l'absence de case inoffensive si on l'utilise par erreur. */
#define SQ_NONE 0

/* file et rank vont de 0 a 7 (file 0 = colonne a, rank 0 = 1ere rangee). */
static inline Square square_make(int file, int rank) {
    return (Square)((rank + 2) * 10 + file + 1);
}
static inline int square_file(Square sq) {
    return sq % 10 - 1;
}
static inline int square_rank(Square sq) {
    return sq / 10 - 2;
}

/* Decale une case d'un offset signe. Depuis une case reelle, le resultat
 * reste toujours dans [0, 119] grace a la bordure. */
static inline Square square_offset(Square sq, int offset) {
    return (Square)((int)sq + offset);
}

/* Cases utiles (roques, tests). */
enum {
    SQ_A1 = 21,
    SQ_B1 = 22,
    SQ_C1 = 23,
    SQ_D1 = 24,
    SQ_E1 = 25,
    SQ_F1 = 26,
    SQ_G1 = 27,
    SQ_H1 = 28,
    SQ_A8 = 91,
    SQ_B8 = 92,
    SQ_C8 = 93,
    SQ_D8 = 94,
    SQ_E8 = 95,
    SQ_F8 = 96,
    SQ_G8 = 97,
    SQ_H8 = 98,
    SQ_D4 = 54,
    SQ_E4 = 55
};

/* ---- Couleurs et pieces ---------------------------------------------- */

enum { NB_COLORS = 2, NB_PIECE_TYPES = 6 };

typedef enum { WHITE = 0, BLACK = 1 } Color;

static inline Color color_opposite(Color c) {
    return (Color)(1 - c);
}

/* Type de piece, sans la couleur. */
typedef enum {
    PAWN          = 0,
    KNIGHT        = 1,
    BISHOP        = 2,
    ROOK          = 3,
    QUEEN         = 4,
    KING          = 5,
    NO_PIECE_TYPE = 6
} PieceType;

/* Contenu d'une case du tableau board[]. */
typedef enum {
    EMPTY = 0,
    W_PAWN,
    W_KNIGHT,
    W_BISHOP,
    W_ROOK,
    W_QUEEN,
    W_KING,
    B_PAWN,
    B_KNIGHT,
    B_BISHOP,
    B_ROOK,
    B_QUEEN,
    B_KING,
    OFFBOARD
} Piece;

static inline Piece piece_make(Color c, PieceType pt) {
    return (Piece)(1 + c * NB_PIECE_TYPES + pt);
}
/* Valide uniquement sur une vraie piece (ni EMPTY ni OFFBOARD). */
static inline Color piece_color(Piece p) {
    return p >= B_PAWN ? BLACK : WHITE;
}
static inline PieceType piece_type(Piece p) {
    return (PieceType)(((int)p - 1) % NB_PIECE_TYPES);
}
static inline bool piece_is_real(Piece p) {
    return p != EMPTY && p != OFFBOARD;
}
static inline bool piece_is_color(Piece p, Color c) {
    return piece_is_real(p) && piece_color(p) == c;
}

/* ---- Droits de roque (masque de 4 bits) ------------------------------ */

enum {
    CASTLE_WK  = 1, /* blanc, petit roque  (O-O)   */
    CASTLE_WQ  = 2, /* blanc, grand roque  (O-O-O) */
    CASTLE_BK  = 4,
    CASTLE_BQ  = 8,
    CASTLE_ALL = 15
};

/* ---- Encodage des coups ----------------------------------------------
 * En mailbox 10x12 une case va de 0 a 119, donc 7 bits ne suffisent pas a
 * loger deux cases plus des flags dans un uint16_t : Move tient sur 32
 * bits. C'est le seul vrai cout de cette representation.
 *
 *   bits  0..7  : case de depart
 *   bits  8..15 : case d'arrivee
 *   bits 16..19 : flags (MoveFlag)
 */
typedef uint32_t Move;

#define MOVE_NONE ((Move)0)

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
    return (Move)from | ((Move)to << 8) | ((Move)flag << 16);
}
static inline Square move_from(Move m) {
    return (Square)(m & 0xFF);
}
static inline Square move_to(Move m) {
    return (Square)((m >> 8) & 0xFF);
}
static inline MoveFlag move_flag(Move m) {
    return (MoveFlag)((m >> 16) & 0xF);
}

static inline bool move_is_promotion(Move m) {
    return move_flag(m) >= MF_PROMO_N;
}
static inline bool move_is_capture(Move m) {
    MoveFlag f = move_flag(m);
    return f == MF_CAPTURE || f == MF_EP_CAPTURE || f >= MF_PROMO_CAP_N;
}
/* Piece obtenue par la promotion, NO_PIECE_TYPE si ce n'est pas une promo. */
static inline PieceType move_promo_type(Move m) {
    if (!move_is_promotion(m)) return NO_PIECE_TYPE;
    return (PieceType)(KNIGHT + ((move_flag(m) - MF_PROMO_N) & 3));
}

/* ---- Position --------------------------------------------------------
 * On fait du COPY-MAKE : board_do_move() ecrit une nouvelle Position au
 * lieu de modifier puis annuler. La struct fait ~140 octets, la copier
 * coute a peu pres ce que couterait un make/unmake mal ecrit, et ca
 * supprime toute une famille de bugs.
 *
 * Volontairement : AUCUNE donnee derivee (ni liste de pieces, ni case du
 * roi en cache). Tout se deduit de board[], donc rien ne peut se
 * desynchroniser. Les listes de pieces sont une optimisation de phase 4.
 */
typedef struct {
    Piece board[BOARD_SIZE];
    Color side_to_move;
    uint8_t castling;        /* masque CASTLE_*                       */
    Square ep_square;        /* SQ_NONE si pas de prise en passant    */
    uint16_t halfmove_clock; /* demi-coups depuis capture ou poussee  */
    uint16_t fullmove_number;
    uint64_t key; /* cle de Zobrist */
} Position;

/* Le record connu de coups legaux dans une position est 218. */
#define MAX_MOVES 256

typedef struct {
    Move moves[MAX_MOVES];
    int count;
} MoveList;

#endif /* LF_TYPES_H */

/* perft_suite.c -- LE test de correction de la generation de coups.
 *
 * Binaire separe de `make test` (cible `make perft`), et volontairement absent
 * de la CI : tant que la generation de coups est en chantier, ces tests sont
 * rouges par construction, et une CI rouge en permanence bloquerait toutes les
 * PR de la phase 1. Des que le jalon de la phase 1 est atteint, on ajoute
 * `make perft` a la CI (voir TODO.md).
 *
 * Valeurs de reference : https://www.chessprogramming.org/Perft_Results
 * On ne "corrige" JAMAIS ces nombres pour faire passer le test.
 *
 * Les profondeurs lourdes sont marquees heavy : ignorees par defaut,
 * lancees avec `make perft ARGS=--heavy`.
 */
#include "tests.h"

#include <string.h>

#include "bitboard.h"
#include "board.h"
#include "perft.h"
#include "zobrist.h"

int tests_run    = 0;
int tests_failed = 0;

typedef struct {
    const char *fen;
    int depth;
    uint64_t nodes;
    bool heavy;
} PerftCase;

#define FEN_KIWIPETE "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"
#define FEN_POS3 "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1"
#define FEN_POS4 "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1"
#define FEN_POS5 "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8"
#define FEN_POS6 "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10"

static const PerftCase cases[] = {
    /* Position initiale. */
    {FEN_START, 1, 20, false},
    {FEN_START, 2, 400, false},
    {FEN_START, 3, 8902, false},
    {FEN_START, 4, 197281, false},
    {FEN_START, 5, 4865609, true},

    /* Kiwipete : roques, prise en passant, clouages. */
    {FEN_KIWIPETE, 1, 48, false},
    {FEN_KIWIPETE, 2, 2039, false},
    {FEN_KIWIPETE, 3, 97862, false},
    {FEN_KIWIPETE, 4, 4085603, true},

    /* Position 3 : finale, promotions et prise en passant. */
    {FEN_POS3, 4, 43238, false},
    {FEN_POS3, 5, 674624, true},

    /* Position 4 : beaucoup de promotions. */
    {FEN_POS4, 3, 9467, false},
    {FEN_POS4, 4, 422333, true},

    /* Position 5. */
    {FEN_POS5, 3, 62379, false},

    /* Position 6. */
    {FEN_POS6, 3, 89890, false},
};

static bool run_heavy = false;

static void run_suite(void) {
    const int n = (int)(sizeof cases / sizeof cases[0]);
    for (int i = 0; i < n; i++) {
        if (cases[i].heavy && !run_heavy) continue;

        Position pos;
        if (!board_from_fen(&pos, cases[i].fen)) {
            printf("  SKIP #%d : board_from_fen pas encore implemente\n", i);
            continue;
        }
        printf("  perft(%d) sur %.30s...\n", cases[i].depth, cases[i].fen);
        CHECK_EQ_U64(perft(&pos, cases[i].depth), cases[i].nodes);
    }
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++)
        if (strcmp(argv[i], "--heavy") == 0) run_heavy = true;

    bitboard_init();
    zobrist_init();
    run_suite();

    printf("\n%d verifications, %d echecs\n", tests_run, tests_failed);
    if (!run_heavy) printf("(profondeurs lourdes ignorees ; relancer avec ARGS=--heavy)\n");
    return tests_failed == 0 ? 0 : 1;
}

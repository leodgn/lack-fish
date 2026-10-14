#include "tests.h"

#include "bitboard.h"
#include "zobrist.h"

int tests_run    = 0;
int tests_failed = 0;

int main(void) {
    bitboard_init();
    zobrist_init();

    printf("== bitboard ==\n");
    test_bitboard();
    printf("== board ==\n");
    test_board();
    printf("== movegen ==\n");
    test_movegen();

    printf("\n%d verifications, %d echecs\n", tests_run, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}

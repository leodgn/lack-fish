#include "tests.h"

#include "zobrist.h"

int tests_run    = 0;
int tests_failed = 0;

int main(void) {
  zobrist_init();

  printf("== squares ==\n");
  test_squares();
  printf("== attacks ==\n");
  test_attacks();
  printf("== board ==\n");
  test_board();
  printf("== fen ==\n");
  test_fen();
  printf("== movegen ==\n");
  test_movegen();
  printf("== uci ==\n");
  test_uci();
  printf("== search ==\n");
  test_search();

  printf("\n%d verifications, %d echecs\n", tests_run, tests_failed);
  return tests_failed == 0 ? 0 : 1;
}

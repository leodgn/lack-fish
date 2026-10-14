/* tests.h -- mini framework de test, zero dependance.
 *
 * Pour ajouter une suite :
 *   1. creer tests/test_<module>.c avec une fonction void test_<module>(void)
 *   2. la declarer ici
 *   3. l'appeler dans tests/run_tests.c
 * Le Makefile compile automatiquement tout le dossier tests/.
 */
#ifndef LF_TESTS_H
#define LF_TESTS_H

#include <stdio.h>

extern int tests_run;
extern int tests_failed;

#define CHECK(cond)                                                                            \
    do {                                                                                       \
        tests_run++;                                                                           \
        if (!(cond)) {                                                                         \
            tests_failed++;                                                                    \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                           \
        }                                                                                      \
    } while (0)

#define CHECK_EQ_U64(got, expected)                                                            \
    do {                                                                                       \
        tests_run++;                                                                           \
        unsigned long long g_ = (unsigned long long)(got);                                     \
        unsigned long long e_ = (unsigned long long)(expected);                                \
        if (g_ != e_) {                                                                        \
            tests_failed++;                                                                    \
            printf("  FAIL %s:%d: %s = %llu, attendu %llu\n", __FILE__, __LINE__, #got, g_,    \
                   e_);                                                                        \
        }                                                                                      \
    } while (0)

void test_squares(void);
void test_attacks(void);
void test_board(void);
void test_movegen(void);

#endif /* LF_TESTS_H */

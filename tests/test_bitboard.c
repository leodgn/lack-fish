#include "tests.h"

#include "bitboard.h"

void test_bitboard(void) {
    CHECK(square_make(0, 0) == 0);  /* a1 */
    CHECK(square_make(7, 0) == 7);  /* h1 */
    CHECK(square_make(0, 7) == 56); /* a8 */
    CHECK(square_make(7, 7) == 63); /* h8 */

    CHECK(bb_popcount(0ULL) == 0);
    CHECK(bb_popcount(0xFFULL) == 8);
    CHECK(bb_lsb(bb_square(40)) == 40);

    Bitboard b = bb_square(3) | bb_square(17);
    CHECK(bb_pop_lsb(&b) == 3);
    CHECK(bb_pop_lsb(&b) == 17);
    CHECK(b == 0ULL);
}

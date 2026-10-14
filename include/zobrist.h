/* zobrist.h -- hachage incremental des positions. */
#ifndef LF_ZOBRIST_H
#define LF_ZOBRIST_H

#include "types.h"

void zobrist_init(void);
/* Recalcule la cle a partir de zero (verification / initialisation). */
uint64_t zobrist_key(const Position *pos);

#endif /* LF_ZOBRIST_H */

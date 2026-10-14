/* eval.h -- evaluation statique. */
#ifndef LF_EVAL_H
#define LF_EVAL_H

#include "types.h"

#define EVAL_MATE 30000
#define EVAL_INFINITE 31000

/* Score en centipions, du point de vue de pos->side_to_move. */
int eval_position(const Position *pos);

#endif /* LF_EVAL_H */

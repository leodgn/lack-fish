/* uci.c -- protocole UCI.
 *
 * ATTENTION : stdout doit etre non bufferise (voir main.c), sinon
 * l'interface graphique attend une reponse qui dort dans le buffer.
 */
#include "uci.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bitboard.h"
#include "board.h"
#include "movegen.h"
#include "perft.h"
#include "search.h"
#include "zobrist.h"

#define UCI_LINE_MAX 8192

static Position g_pos;

/* Retrouve le coup legal correspondant a une chaine UCI. MOVE_NONE si aucun. */
static Move move_from_uci(const Position *pos, const char *str) {
    MoveList list;
    movegen_legal(pos, &list);
    for (int i = 0; i < list.count; i++) {
        char buf[6];
        move_to_uci(list.moves[i], buf);
        if (strcmp(buf, str) == 0) return list.moves[i];
    }
    return MOVE_NONE;
}

static void cmd_position(char *args) {
    /* position [startpos | fen <6 champs>] [moves <m1> <m2> ...] */
    char *moves = strstr(args, "moves");
    if (moves) {
        *moves = '\0';
        moves += strlen("moves");
    }

    if (strncmp(args, "startpos", 8) == 0) {
        board_from_fen(&g_pos, FEN_START);
    } else if (strncmp(args, "fen", 3) == 0) {
        board_from_fen(&g_pos, args + 4);
    }

    if (moves) {
        for (char *tok = strtok(moves, " \t\r\n"); tok; tok = strtok(NULL, " \t\r\n")) {
            Move m = move_from_uci(&g_pos, tok);
            if (m == MOVE_NONE) {
                printf("info string coup inconnu %s\n", tok);
                break;
            }
            Position next;
            if (!board_do_move(&g_pos, m, &next)) break;
            g_pos = next;
        }
    }
}

static void cmd_go(char *args) {
    SearchLimits limits = {0, 0, 0};

    /* TODO(@toi) phase 2 : parser wtime/btime/winc/binc/movestogo
     * et en deduire movetime_ms. */
    char *p;
    if ((p = strstr(args, "depth"))) limits.depth = atoi(p + 5);
    if ((p = strstr(args, "movetime"))) limits.movetime_ms = (uint64_t)atoll(p + 8);
    if ((p = strstr(args, "perft"))) {
        perft_divide(&g_pos, atoi(p + 5));
        return;
    }
    if (limits.depth == 0 && limits.movetime_ms == 0) limits.depth = 4;

    SearchResult r = search_run(&g_pos, &limits);
    char buf[6]    = "0000";
    if (r.best_move != MOVE_NONE) move_to_uci(r.best_move, buf);
    printf("info depth %d score cp %d nodes %llu\n", r.depth, r.score,
           (unsigned long long)r.nodes);
    printf("bestmove %s\n", buf);
}

void uci_loop(void) {
    char line[UCI_LINE_MAX];

    bitboard_init();
    zobrist_init();
    search_init();
    board_from_fen(&g_pos, FEN_START);

    while (fgets(line, sizeof line, stdin)) {
        line[strcspn(line, "\r\n")] = '\0';

        if (strcmp(line, "uci") == 0) {
            printf("id name %s\n", ENGINE_NAME);
            printf("id author %s\n", ENGINE_AUTHOR);
            printf("uciok\n");
        } else if (strcmp(line, "isready") == 0) {
            printf("readyok\n");
        } else if (strcmp(line, "ucinewgame") == 0) {
            board_from_fen(&g_pos, FEN_START);
        } else if (strncmp(line, "position", 8) == 0) {
            cmd_position(line + 9);
        } else if (strncmp(line, "go", 2) == 0) {
            cmd_go(line + 2);
        } else if (strcmp(line, "stop") == 0) {
            search_stop();
        } else if (strcmp(line, "d") == 0) { /* extension de debug */
            board_print(&g_pos);
        } else if (strcmp(line, "quit") == 0) {
            break;
        }
    }
}

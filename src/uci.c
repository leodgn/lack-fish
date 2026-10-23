/* uci.c -- protocole UCI.
 *
 * ATTENTION : stdout doit etre non bufferise (voir main.c), sinon
 * l'interface graphique attend une reponse qui dort dans le buffer.
 */
#include "uci.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdnoreturn.h>
#include <string.h>

#include "attacks.h"
#include "board.h"
#include "movegen.h"
#include "perft.h"
#include "search.h"
#include "tt.h"
#include "zobrist.h"

#define UCI_LINE_MAX 8192
#define UCI_HASH_DEFAULT 64
#define UCI_HASH_MIN 1
#define UCI_HASH_MAX 1024
#define UCI_FALLBACK_DEPTH 4

static Position g_pos;
static uint64_t g_keys[MAX_GAME_PLY];
static int g_keys_len;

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

static bool split_options(char *args, char **name, char **value) {
  if (strncmp(args, "name ", 5) != 0) return false;
  *name  = args + 5;
  *value = strstr(args + 5, " value ");
  if (*value != NULL) {
    **value = '\0';
    *value += strlen(" value ");
  }
  return true;
}

static void print_options(void) {
  printf("option name Hash type spin default %d min %d max %d\n", UCI_HASH_DEFAULT,
         UCI_HASH_MIN, UCI_HASH_MAX);
  printf("option name Clear Hash type button\n");
}

/* Rend les arguments de `cmd` si la ligne EST cette commande, NULL sinon.
 *
 * Un prefixe ne suffit pas : "goodbye" n'est pas "go", et le protocole veut
 * qu'une commande inconnue soit ignoree. Et quand la commande est seule sur
 * la ligne, on rend le terminateur lui-meme -- soit une chaine vide valide,
 * la ou `line + 9` pointait UN OCTET AU-DELA et faisait lire les restes de
 * la ligne precedente, fgets n'ecrivant que jusqu'au '\0'. */
static char *cmd_args(char *line, const char *cmd) {
  const size_t n = strlen(cmd);
  if (strncmp(line, cmd, n) != 0) return NULL;
  if (line[n] == '\0') return line + n;
  if (line[n] != ' ') return NULL;
  return line + n + 1;
}

/* Profondeur cherchee quand l'interface ne donne aucune limite : il faut
 * bien s'arreter quelque part, et une recherche infinie non demandee fige
 * l'interface. */

uint64_t uci_time_budget(uint64_t remaining_ms, uint64_t inc_ms, int movestogo) {
  /* movestogo absent (mort subite) : on suppose ~30 coups restants. */
  const uint64_t n = (movestogo > 0) ? (uint64_t)movestogo : 30;

  uint64_t budget = remaining_ms / n + inc_ms * 3 / 4;

  /* Plafond : ne jamais engager plus que la pendule moins une marge pour la
   * latence. Le plafond se calcule par SATURATION et s'applique toujours :
   * remaining_ms est non signe, donc 20 - 50 vaudrait 18446744073709551586,
   * et se contenter de sauter le plafond dans ce cas laisserait passer le
   * terme d'increment -- "wtime 20 winc 2000" engagerait 1500 ms avec 20 ms
   * au compteur. */
  const uint64_t margin = 50;
  const uint64_t cap    = (remaining_ms > margin) ? remaining_ms - margin : 0;
  if (budget > cap) budget = cap;

  /* Plancher : on rend toujours un coup, meme pendule vide -- mieux vaut
   * depasser d'un cheveu que ne rien jouer du tout. */
  if (budget < 10) budget = 10;
  return budget;
}

void uci_parse_go(char *args, Color us, SearchLimits *out) {
  uint64_t wtime = 0, btime = 0, winc = 0, binc = 0;
  uint64_t movestogo = 0, depth = 0, nodes = 0, movetime = 0;
  bool infinite = false;

  /* Les parametres de "go" arrivent dans un ordre quelconque et chacun est
   * suivi de sa valeur : on associe donc chaque mot-cle a l'ADRESSE de la
   * variable ou ranger le nombre. La table pointe vers des locales, elle ne
   * peut donc pas etre `static`. */
  const struct {
    const char *name;
    uint64_t *dest;
  } params[] = {
      {"wtime", &wtime},         {"btime", &btime}, {"winc", &winc},   {"binc", &binc},
      {"movestogo", &movestogo}, {"depth", &depth}, {"nodes", &nodes}, {"movetime", &movetime},
  };
  const size_t nparams = sizeof params / sizeof *params;

  for (char *tok = strtok(args, " \t"); tok != NULL; tok = strtok(NULL, " \t")) {
    /* "infinite" est le seul mot-cle sans valeur : il ne peut pas aller
     * dans la table, qui avalerait le mot suivant comme etant la sienne. */
    if (strcmp(tok, "infinite") == 0) {
      infinite = true;
      continue;
    }
    for (size_t i = 0; i < nparams; i++) {
      if (strcmp(tok, params[i].name) != 0) continue;
      const char *val = strtok(NULL, " \t"); /* la valeur est le mot suivant */
      if (val != NULL) *params[i].dest = strtoull(val, NULL, 10);
      break;
    }
    /* Un mot inconnu ("ponder", "mate", un coup de "searchmoves") est
     * ignore : c'est ce qu'exige le protocole. */
  }

  out->depth        = (int)depth;
  out->nodes_limit  = nodes;
  out->movetime_ms  = movetime;
  out->on_iteration = NULL;

  /* Pendule -> budget, sauf si un movetime explicite a ete donne : celui-la
   * est un ordre, il prime. */
  if (out->movetime_ms == 0 && (wtime || btime)) {
    const bool white = (us == WHITE);
    out->movetime_ms =
        uci_time_budget(white ? wtime : btime, white ? winc : binc, (int)movestogo);
  }

  /* Aucune limite du tout : on en pose une, sinon la recherche ne rendrait
   * jamais la main. "infinite" demande precisement l'inverse. */
  if (!infinite && out->depth == 0 && out->movetime_ms == 0 && out->nodes_limit == 0)
    out->depth = UCI_FALLBACK_DEPTH;
}

static void uci_info(const SearchInfo *info) {
  bool mate = info->mate_in != 0;
  printf("info depth %d score %s %d nodes %llu nps %llu time %llu", info->depth,
         mate ? "mate" : "cp", mate ? info->mate_in : info->score,
         (unsigned long long)info->nodes,
         (unsigned long long)(info->time_ms == 0 ? info->nodes * 1000
                                                 : (info->nodes * 1000) / info->time_ms),
         (unsigned long long)info->time_ms);

  if (info->pv_len > 0) {
    printf(" pv");
    for (int i = 0; i < info->pv_len; i++) {
      char buf[6];
      move_to_uci(info->pv[i], buf);
      printf(" %s", buf);
    }
  }
  printf("\n");
}

static void cmd_position(char *args) {
  /* position [startpos | fen <6 champs>] [moves <m1> <m2> ...] */
  g_keys_len  = 0;
  char *moves = strstr(args, "moves");
  if (moves) {
    *moves = '\0';
    moves += strlen("moves");
  }

  if (strncmp(args, "startpos", 8) == 0) {
    board_from_fen(&g_pos, FEN_START);
    g_keys[g_keys_len++] = g_pos.key;
  } else if (strncmp(args, "fen", 3) == 0) {
    board_from_fen(&g_pos, args + 4);
  }

  if (moves) {
    for (char *tok = strtok(moves, " \t\r\n"); tok; tok = strtok(NULL, " \t\r\n")) {
      Move m = move_from_uci(&g_pos, tok);
      if (m == MOVE_NONE) {
        printf("info string unknown move %s\n", tok);
        break;
      }
      Position next;
      if (!board_do_move(&g_pos, m, &next)) break;
      g_pos = next;
      if (g_keys_len < MAX_GAME_PLY) g_keys[g_keys_len++] = g_pos.key;
    }
  }
}

static void cmd_go(char *args) {
  /* perft est une extension hors protocole, et une action plutot qu'une
   * limite : elle court-circuite la recherche. A traiter AVANT
   * uci_parse_go, qui detruit `args` avec strtok. */
  char *p;
  if ((p = strstr(args, "perft")) != NULL) {
    perft_divide(&g_pos, atoi(p + 5));
    return;
  }

  SearchLimits limits;
  uci_parse_go(args, g_pos.side_to_move, &limits);
  limits.history      = g_keys;
  limits.history_len  = g_keys_len;
  limits.on_iteration = uci_info;

  const SearchResult r = search_run(&g_pos, &limits);
  char buf[6]          = "0000";
  if (r.best_move != MOVE_NONE) move_to_uci(r.best_move, buf);
  printf("bestmove %s\n", buf);
}

static void cmd_setoption(char *args) {
  char *name  = NULL;
  char *value = NULL;
  long v;
  if (!split_options(args, &name, &value)) return;

  if (strcmp(name, "Hash") == 0 && value != NULL) {
    v = strtol(value, NULL, 10);
    if (v < UCI_HASH_MIN)
      v = UCI_HASH_MIN;
    else if (v > UCI_HASH_MAX)
      v = UCI_HASH_MAX;
    tt_init(v);
  } else if (strcmp(name, "Clear Hash") == 0) {
    tt_clear();
  }
}

void uci_loop(void) {
  char line[UCI_LINE_MAX];

  zobrist_init();
  search_init();
  tt_init(UCI_HASH_DEFAULT);
  board_from_fen(&g_pos, FEN_START);

  while (fgets(line, sizeof line, stdin)) {
    line[strcspn(line, "\r\n")] = '\0';
    char *args;

    if (strcmp(line, "uci") == 0) {
      /* La version vient du Makefile (-DLF_VERSION, voir VERSION la-bas) et
       * non de uci.h, qui est gele : ENGINE_NAME reste le nom du moteur.
       * Le #else couvre une compilation sans le Makefile. */
#ifdef LF_VERSION
      printf("id name %s %s\n", ENGINE_NAME, LF_VERSION);
#else
      printf("id name %s\n", ENGINE_NAME);
#endif
      printf("id author %s\n", ENGINE_AUTHOR);
      print_options();
      printf("uciok\n");
    } else if (strcmp(line, "isready") == 0) {
      printf("readyok\n");
    } else if (strcmp(line, "ucinewgame") == 0) {
      board_from_fen(&g_pos, FEN_START);
      tt_clear();
    } else if ((args = cmd_args(line, "position")) != NULL) {
      cmd_position(args);
    } else if ((args = cmd_args(line, "go")) != NULL) {
      cmd_go(args);
    } else if ((args = cmd_args(line, "setoption")) != NULL) {
      cmd_setoption(args);
    } else if (strcmp(line, "stop") == 0) {
      search_stop();
    } else if (strcmp(line, "d") == 0) { /* extension de debug */
      board_print(&g_pos);
    } else if (strcmp(line, "quit") == 0) {
      break;
    }
  }
  tt_free();
}

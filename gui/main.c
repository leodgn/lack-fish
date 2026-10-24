#include "raylib.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "bridge.h"
#include <stdio.h>

#define BAR_W 28      /* barre d'eval, a gauche */
#define CAPT_H 40     /* bandes des pieces prises, haut et bas */
#define BOARD_PX 720  /* le plateau */
#define BOARD_X BAR_W /* coin haut-gauche du plateau */
#define BOARD_Y CAPT_H
#define SCREEN_WIDTH (BAR_W + BOARD_PX)
#define SCREEN_HEIGHT (CAPT_H + BOARD_PX + CAPT_H)
#define BLOCKS 8
#define BLOCK_SIZE (BOARD_PX / BLOCKS)
#define COORD_SIZE 16
#define COORD_MARGIN 4
#define DOT_RADIUS (BLOCK_SIZE / 6.0f)
#define RING_OUTER (BLOCK_SIZE * 0.50f)
#define RING_INNER (BLOCK_SIZE * 0.42f)
#define THINK_MS 1000 /* temps de reflexion du moteur par coup */
#define CAPT_PIECE 28 /* taille des pieces prises dans les bandes */
#define NAME_SIZE 18

static const Color LIGHT            = {240, 217, 181, 255};
static const Color DARK             = {181, 136, 99, 255};
static const Color TARGET_COLOR     = {0, 0, 0, 60};
static const Color SELECT_COLOR     = {255, 255, 0, 100};
static const Color LAST_COLOR       = {240, 150, 60, 110};
static const Color CHECK_COLOR      = {255, 0, 0, 200};
static const Color CHECK_COLOR_EDGE = {255, 0, 0, 0};
static const Color BAR_BLACK        = {64, 61, 57, 255};
static const Color BAR_WHITE        = {240, 240, 240, 255};
static const Color BG_COLOR         = {49, 46, 43, 255}; /* fond sombre, comme chess.com */
static const Color TEXT_COLOR       = {220, 220, 220, 255};

/* true : plateau retourne, noirs en bas (le joueur a les noirs). Fixe pour
 * la partie ; le dessin ET les clics doivent l'utiliser. */
static bool g_flipped = false;

/* Coin haut-gauche d'une case a l'ecran. Le plateau commence en
 * (BOARD_X, BOARD_Y) : tout le dessin passe par ici, donc suit le decalage. */
static Vector2 square_to_screen(int file, int rank, bool flipped) {
  int col = flipped ? 7 - file : file;
  int row = flipped ? rank : 7 - rank;
  return (Vector2){(float)(BOARD_X + col * BLOCK_SIZE), (float)(BOARD_Y + row * BLOCK_SIZE)};
}

static void draw_board(void) {
  /* Coordonnees sur la rangee du bas et la colonne de gauche A L'ECRAN :
   * retourne, ce sont la 8e rangee et la colonne h. */
  int bottom_rank = g_flipped ? 7 : 0;
  int left_file   = g_flipped ? 7 : 0;
  for (int rank = 0; rank < BLOCKS; rank++) {
    for (int file = 0; file < BLOCKS; file++) {
      Vector2 p        = square_to_screen(file, rank, g_flipped);
      bool dark        = ((rank + file) % 2 == 0);
      Color color      = dark ? DARK : LIGHT;
      Color text_color = dark ? LIGHT : DARK;
      DrawRectangle((int)p.x, (int)p.y, BLOCK_SIZE, BLOCK_SIZE, color);
      if (rank == bottom_rank) {
        char label[2] = {(char)('a' + file), '\0'};
        int w         = MeasureText(label, COORD_SIZE);
        DrawText(label, (int)p.x + BLOCK_SIZE - w - COORD_MARGIN,
                 (int)p.y + BLOCK_SIZE - COORD_SIZE - COORD_MARGIN, 16, text_color);
      }
      if (file == left_file) {
        char label[2] = {(char)('1' + rank), '\0'};
        DrawText(label, (int)p.x + COORD_MARGIN, (int)p.y + COORD_MARGIN, 16, text_color);
      }
    }
  }
}

static const char PIECE_CHARS[]  = "PNBRQKpnbrqk";
static const char *PIECE_FILES[] = {"wp", "wn", "wb", "wr", "wq", "wk",
                                    "bp", "bn", "bb", "br", "bq", "bk"};
static void load_pieces(Texture2D textures[12]) {
  for (int i = 0; i < 12; i++) {
    char path[64];
    snprintf(path, sizeof path, "gui/img/%s.png", PIECE_FILES[i]);
    textures[i] = LoadTexture(path);
  }
}

static void unload_pieces(Texture2D textures[12]) {
  for (int i = 0; i < 12; i++)
    UnloadTexture(textures[i]);
}

static void draw_pieces(const Texture2D textures[12]) {
  for (int rank = 0; rank < BLOCKS; rank++) {
    for (int file = 0; file < BLOCKS; file++) {
      char c = bridge_piece_at(file, rank);
      if (c == '\0') continue;
      int i         = (int)(strchr(PIECE_CHARS, c) - PIECE_CHARS);
      Vector2 p     = square_to_screen(file, rank, g_flipped);
      Rectangle src = {0, 0, (float)textures[i].width, (float)textures[i].height};
      Rectangle dst = {p.x, p.y, BLOCK_SIZE, BLOCK_SIZE};
      DrawTexturePro(textures[i], src, dst, (Vector2){0, 0}, 0.0f, WHITE);
    }
  }
}

static bool screen_to_square(Vector2 m, bool flipped, int *file, int *rank) {
  /* A tester avant de diviser : (int) tronque vers zero, donc -0.2 donnerait
   * 0 et un clic juste a gauche du plateau tomberait sur la colonne a. */
  if (m.x < BOARD_X || m.y < BOARD_Y) return false;
  int col = (int)((m.x - BOARD_X) / BLOCK_SIZE);
  int row = (int)((m.y - BOARD_Y) / BLOCK_SIZE);
  if (col < 0 || col > 7 || row < 0 || row > 7) return false;
  *file = flipped ? 7 - col : col;
  *rank = flipped ? row : 7 - row;
  return true;
}

static bool is_mine(int file, int rank) {
  char c = bridge_piece_at(file, rank);
  if (c == '\0') return false;
  bool white_piece = (c >= 'A' && c <= 'Z');
  return white_piece == bridge_white_to_move();
}

static void draw_highlights(int sel_file, int sel_rank) {
  if (sel_file < 0) return;
  Vector2 s = square_to_screen(sel_file, sel_rank, g_flipped);
  DrawRectangle((int)s.x, (int)s.y, BLOCK_SIZE, BLOCK_SIZE, SELECT_COLOR);
}
static void draw_targets(int sel_file, const bool targets[8][8]) {
  if (sel_file < 0) return;
  for (int f = 0; f < 8; f++) {
    for (int r = 0; r < 8; r++) {
      if (!targets[f][r]) continue;
      Vector2 p  = square_to_screen(f, r, g_flipped);
      Vector2 cx = {p.x + BLOCK_SIZE / 2.0f, p.y + BLOCK_SIZE / 2.0f};

      if (bridge_piece_at(f, r) == '\0')
        DrawCircleV(cx, DOT_RADIUS, TARGET_COLOR);
      else
        DrawRing(cx, RING_INNER, RING_OUTER, 0, 360, 32, TARGET_COLOR);
    }
  }
}

static void draw_last_move(void) {
  int ff, fr, tf, tr;
  if (!bridge_last_move(&ff, &fr, &tf, &tr)) return;
  Vector2 a = square_to_screen(ff, fr, g_flipped);
  Vector2 b = square_to_screen(tf, tr, g_flipped);
  DrawRectangle((int)a.x, (int)a.y, BLOCK_SIZE, BLOCK_SIZE, LAST_COLOR);
  DrawRectangle((int)b.x, (int)b.y, BLOCK_SIZE, BLOCK_SIZE, LAST_COLOR);
}

static void draw_check(void) {
  int f, r;
  if (!bridge_king_in_check(&f, &r)) return;
  Vector2 p      = square_to_screen(f, r, g_flipped);
  Vector2 center = {p.x + BLOCK_SIZE / 2.0f, p.y + BLOCK_SIZE / 2.0f};
  DrawCircleGradient(center, BLOCK_SIZE * 0.6f, CHECK_COLOR, CHECK_COLOR_EDGE);
}
static void draw_promotion(bool pending, int file, int rank, const Texture2D textures[12]) {
  if (!pending) return;
  bool white         = (rank == 7);
  const char *pieces = white ? "QRBN" : "qrbn";

  for (int i = 0; i < 4; i++) {
    int r     = white ? rank - i : rank + i;
    Vector2 p = square_to_screen(file, r, g_flipped);
    DrawRectangle((int)p.x, (int)p.y, BLOCK_SIZE, BLOCK_SIZE, (Color){250, 250, 250, 255});

    int t         = (int)(strchr(PIECE_CHARS, pieces[i]) - PIECE_CHARS);
    Rectangle src = {0, 0, (float)textures[t].width, (float)textures[t].height};
    Rectangle dst = {p.x, p.y, BLOCK_SIZE, BLOCK_SIZE};
    DrawTexturePro(textures[t], src, dst, (Vector2){0, 0}, 0.0f, WHITE);
  }
}

/* Part de la barre pour les blancs (0..1) : courbe en S comme lichess, qui
 * bouge beaucoup autour de 0 et peu quand c'est deja gagne.
 * +1 -> 59 %, +3 -> 75 %, +6 -> 90 %. N'atteint jamais 0 ni 1 : seul un mat
 * remplit la barre. */
static float white_share(int cp) {
  return 1.0f / (1.0f + expf(-0.00368f * (float)cp));
}

/* Barre d'evaluation a gauche du plateau, la couleur du joueur en bas
 * (comme le plateau).
 *   share        : part des blancs, 0..1
 *   label        : texte a afficher ("0.3", "M4", "#"...)
 *   white_better : le texte va du cote des blancs, sinon des noirs */
static void draw_eval_bar(float share, const char *label, bool white_better) {
  /* static : garde sa valeur d'une image a l'autre. On ne saute pas a la
   * nouvelle valeur, on en fait 15 % du chemin a chaque image : la barre glisse. */
  static float shown = 0.5f;
  shown += (share - shown) * 0.15f;

  int white_h = (int)(shown * (float)BOARD_PX + 0.5f);
  int black_h = BOARD_PX - white_h;
  int top_h   = g_flipped ? white_h : black_h; /* partie du haut de la barre */
  DrawRectangle(0, BOARD_Y, BAR_W, top_h, g_flipped ? BAR_WHITE : BAR_BLACK);
  DrawRectangle(0, BOARD_Y + top_h, BAR_W, BOARD_PX - top_h, g_flipped ? BAR_BLACK : BAR_WHITE);

  /* Le texte, comme chess.com : du cote de celui qui est mieux, ecrit dans
   * la couleur opposee pour qu'il se voie. */
  int w          = MeasureText(label, 10);
  int x          = (BAR_W - w) / 2;
  bool at_bottom = (white_better != g_flipped); /* le cote blanc est en bas sauf si retourne */
  int y          = at_bottom ? BOARD_Y + BOARD_PX - 14 : BOARD_Y + 4;
  DrawText(label, x, y, 10, white_better ? BAR_BLACK : BAR_WHITE);
}

/* Choisit ce que montre la barre, puis la dessine. On prend le score de la
 * derniere recherche du moteur, qui voit les mats ; l'eval statique (qui ne
 * les voit jamais) seulement tant que le moteur n'a pas encore joue. */
static void draw_eval(GameState state) {
  float share;
  char label[16];
  bool white_better;

  if (state == GAME_CHECKMATE) {
    white_better = !bridge_white_to_move(); /* le camp mate est celui au trait */
    share        = white_better ? 1.0f : 0.0f;
    snprintf(label, sizeof label, "#");
  } else if (state != GAME_ON) { /* pat, repetition, 50 coups */
    white_better = true;
    share        = 0.5f;
    snprintf(label, sizeof label, "1/2");
  } else {
    int cp, mate;
    if (!bridge_search_eval(&cp, &mate)) {
      cp   = bridge_static_eval();
      mate = 0;
    }
    if (mate != 0) {
      white_better = (mate > 0);
      share        = white_better ? 1.0f : 0.0f; /* un mat remplit toute la barre */
      snprintf(label, sizeof label, "M%d", abs(mate));
    } else {
      white_better = (cp >= 0);
      share        = white_share(cp);
      snprintf(label, sizeof label, "%.1f", fabs(cp / 100.0));
    }
  }
  draw_eval_bar(share, label, white_better);
}

/* Valeur des pieces pour le "+N" (P N B R Q K), et combien chaque camp en a
 * au depart : ce qui manque a ete pris. */
static const int PIECE_POINTS[6] = {1, 3, 3, 5, 9, 0};
static const int START_COUNT[6]  = {8, 2, 2, 2, 1, 1};

/* Bande d'un joueur, au-dessus ou au-dessous du plateau : son nom, les
 * pieces adverses qu'il a prises (en petit, qui se chevauchent), puis son
 * avance materielle "+N" s'il en a une.
 *   victims_white : les pieces prises sont blanches (le joueur a les noirs)
 *   advantage     : materiel du joueur - materiel adverse, en pions */
static void draw_player_strip(int y, const char *name, bool victims_white, int advantage,
                              const int counts[12], const Texture2D textures[12]) {
  int x      = BOARD_X + 8;
  int text_y = y + (CAPT_H - NAME_SIZE) / 2;
  DrawText(name, x, text_y, NAME_SIZE, TEXT_COLOR);
  x += MeasureText(name, NAME_SIZE) + 16;

  int base = victims_white ? 0 : 6; /* index dans "PNBRQKpnbrqk" */
  for (int pt = 0; pt < 5; pt++) {  /* pas le roi */
    int lost = START_COUNT[pt] - counts[base + pt];
    /* Une promotion peut donner plus de pieces qu'au depart : rien de pris. */
    for (int k = 0; k < lost; k++) {
      const Texture2D *t = &textures[base + pt];
      Rectangle src      = {0, 0, (float)t->width, (float)t->height};
      Rectangle dst      = {(float)x, (float)(y + (CAPT_H - CAPT_PIECE) / 2), CAPT_PIECE,
                            CAPT_PIECE};
      DrawTexturePro(*t, src, dst, (Vector2){0, 0}, 0.0f, WHITE);
      x += CAPT_PIECE / 2; /* la suivante chevauche la moitie de celle-ci */
    }
    if (lost > 0)
      x += CAPT_PIECE / 2 + 6; /* fin du groupe : la derniere en entier, puis un espace */
  }

  if (advantage > 0) {
    char buf[16];
    snprintf(buf, sizeof buf, "+%d", advantage);
    DrawText(buf, x + 4, text_y, NAME_SIZE, TEXT_COLOR);
  }
}

/* Les deux bandes : le joueur en bas (comme sur chess.com), le moteur en haut. */
static void draw_strips(bool human_white, const Texture2D textures[12]) {
  int counts[12];
  bridge_piece_counts(counts);

  int white_mat = 0, black_mat = 0;
  for (int pt = 0; pt < 6; pt++) {
    white_mat += counts[pt] * PIECE_POINTS[pt];
    black_mat += counts[6 + pt] * PIECE_POINTS[pt];
  }
  int human_adv = human_white ? white_mat - black_mat : black_mat - white_mat;

  /* Chaque joueur montre les pieces de l'AUTRE couleur qu'il a prises. */
  draw_player_strip(0, "lack-fish", human_white, -human_adv, counts, textures);
  draw_player_strip(BOARD_Y + BOARD_PX, "Toi", !human_white, human_adv, counts, textures);
}

int main(int argc, char **argv) {
  /* ./build/lack-fish-gui black : on joue les noirs. Sans argument : les blancs. */
  bool human_white = !(argc > 1 && strcmp(argv[1], "black") == 0);
  g_flipped        = !human_white;

  InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "lack-fish");
  Texture2D textures[12];
  load_pieces(textures);
  bridge_init();
  SetTargetFPS(60);

  int sel_file = -1, sel_rank = -1;
  bool targets[8][8]  = {{false}};
  bool engine_pending = !human_white; /* si on a les noirs, le moteur commence */
  GameState state     = GAME_ON;
  bool promo_pending  = false;
  int promo_ff, promo_fr, promo_tf, promo_tr;
  bool show_eval = true; /* touche E : afficher / cacher la barre */

  while (!WindowShouldClose()) {
    if (IsKeyPressed(KEY_E)) show_eval = !show_eval;

    if (engine_pending) {
      bridge_engine_move(THINK_MS);
      engine_pending = false;
    }
    state = bridge_game_state();

    if (state == GAME_ON && !engine_pending && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      int f, r;
      if (screen_to_square(GetMousePosition(), g_flipped, &f, &r)) {
        if (promo_pending) {
          /* On attend le choix d'une pièce : quelle case de la colonne a été cliquée ? */
          bool white = (promo_tr == 7);
          int i      = white ? promo_tr - r : r - promo_tr; /* 0 = dame ... 3 = cavalier */

          if (f == promo_tf && i >= 0 && i < 4) {
            bridge_play(promo_ff, promo_fr, promo_tf, promo_tr, "qrbn"[i]);
            engine_pending = true;
          }
          promo_pending = false;
        } else if (sel_file >= 0 && targets[f][r]) { // piece est selectionnee et on clique sur
                                                     // une de ses target -> on joue
          if (bridge_is_promotion(sel_file, sel_rank, f, r)) {
            promo_pending = true;
            promo_ff      = sel_file;
            promo_fr      = sel_rank;
            promo_tf      = f;
            promo_tr      = r;
          } else {
            bridge_play(sel_file, sel_rank, f, r, 'q');
            engine_pending = true;
          }
          sel_file = -1;
        } else if (is_mine(f, r) &&
                   bridge_targets(f, r, targets) >
                       0) { // clique sur une de nos pieces qui peut bouger -> on selectionne
          sel_file = f;
          sel_rank = r;
        } else {
          sel_file = -1;
        }
      }
    }
    BeginDrawing();
    ClearBackground(BG_COLOR);
    draw_board();
    draw_last_move();
    draw_check();
    draw_highlights(sel_file, sel_rank);
    draw_pieces(textures);
    draw_targets(sel_file, targets);
    draw_promotion(promo_pending, promo_tf, promo_tr, textures);
    if (show_eval) draw_eval(state);
    draw_strips(human_white, textures);

    if (state != GAME_ON) {
      const char *msg = "Nulle";
      if (state == GAME_CHECKMATE) msg = "Checkmate";
      if (state == GAME_STALEMATE) msg = "Pat";
      if (state == GAME_REPETITION) msg = "Nulle par repetition";
      if (state == GAME_FIFTY) msg = "Nulle (50 coups)";
      DrawRectangle(BOARD_X, BOARD_Y + BOARD_PX / 2 - 40, BOARD_PX, 80,
                    (Color){0, 0, 0, 160}); /* bandeau sombre */
      int w = MeasureText(msg, 40);
      DrawText(msg, BOARD_X + (BOARD_PX - w) / 2, BOARD_Y + BOARD_PX / 2 - 20, 40, WHITE);
    }

    EndDrawing();
  }
  unload_pieces(textures);
  bridge_shutdown();
  CloseWindow();
  return 0;
}

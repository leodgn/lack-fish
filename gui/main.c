#include "raylib.h"
#include <string.h>
#include "bridge.h"
#include <stdio.h>

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 800
#define BLOCKS 8
#define BLOCK_SIZE (SCREEN_WIDTH / BLOCKS)
#define COORD_SIZE 16
#define COORD_MARGIN 4
#define DOT_RADIUS (BLOCK_SIZE / 6.0f)
#define RING_OUTER (BLOCK_SIZE * 0.50f)
#define RING_INNER (BLOCK_SIZE * 0.42f)
#define THINK_MS 1000 /* temps de reflexion du moteur par coup */

static const Color LIGHT            = {240, 217, 181, 255};
static const Color DARK             = {181, 136, 99, 255};
static const Color TARGET_COLOR     = {0, 0, 0, 60};
static const Color SELECT_COLOR     = {255, 255, 0, 100};
static const Color LAST_COLOR       = {240, 150, 60, 110};
static const Color CHECK_COLOR      = {255, 0, 0, 200};
static const Color CHECK_COLOR_EDGE = {255, 0, 0, 0};

static Vector2 square_to_screen(int file, int rank, bool flipped) {
  int col = flipped ? 7 - file : file;
  int row = flipped ? rank : 7 - rank;
  return (Vector2){(float)(col * BLOCK_SIZE), (float)(row * BLOCK_SIZE)};
}

static void draw_board(void) {
  for (int rank = 0; rank < BLOCKS; rank++) {
    for (int file = 0; file < BLOCKS; file++) {
      Vector2 p        = square_to_screen(file, rank, false);
      bool dark        = ((rank + file) % 2 == 0);
      Color color      = dark ? DARK : LIGHT;
      Color text_color = dark ? LIGHT : DARK;
      DrawRectangle((int)p.x, (int)p.y, BLOCK_SIZE, BLOCK_SIZE, color);
      if (rank == 0) {
        char label[2] = {(char)('a' + file), '\0'};
        int w         = MeasureText(label, COORD_SIZE);
        DrawText(label, (int)p.x + BLOCK_SIZE - w - COORD_MARGIN,
                 (int)p.y + BLOCK_SIZE - COORD_SIZE - COORD_MARGIN, 16, text_color);
      }
      if (file == 0) {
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
      Vector2 p     = square_to_screen(file, rank, false);
      Rectangle src = {0, 0, (float)textures[i].width, (float)textures[i].height};
      Rectangle dst = {p.x, p.y, BLOCK_SIZE, BLOCK_SIZE};
      DrawTexturePro(textures[i], src, dst, (Vector2){0, 0}, 0.0f, WHITE);
    }
  }
}

static bool screen_to_square(Vector2 m, bool flipped, int *file, int *rank) {
  int col = (int)(m.x / BLOCK_SIZE);
  int row = (int)(m.y / BLOCK_SIZE);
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
  Vector2 s = square_to_screen(sel_file, sel_rank, false);
  DrawRectangle((int)s.x, (int)s.y, BLOCK_SIZE, BLOCK_SIZE, SELECT_COLOR);
}
static void draw_targets(int sel_file, const bool targets[8][8]) {
  if (sel_file < 0) return;
  for (int f = 0; f < 8; f++) {
    for (int r = 0; r < 8; r++) {
      if (!targets[f][r]) continue;
      Vector2 p  = square_to_screen(f, r, false);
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
  Vector2 a = square_to_screen(ff, fr, false);
  Vector2 b = square_to_screen(tf, tr, false);
  DrawRectangle((int)a.x, (int)a.y, BLOCK_SIZE, BLOCK_SIZE, LAST_COLOR);
  DrawRectangle((int)b.x, (int)b.y, BLOCK_SIZE, BLOCK_SIZE, LAST_COLOR);
}

static void draw_check(void) {
  int f, r;
  if (!bridge_king_in_check(&f, &r)) return;
  Vector2 p      = square_to_screen(f, r, false);
  Vector2 center = {p.x + BLOCK_SIZE / 2.0f, p.y + BLOCK_SIZE / 2.0f};
  DrawCircleGradient(center, BLOCK_SIZE * 0.6f, CHECK_COLOR, CHECK_COLOR_EDGE);
}
static void draw_promotion(bool pending, int file, int rank, const Texture2D textures[12]) {
  if (!pending) return;
  bool white         = (rank == 7);
  const char *pieces = white ? "QRBN" : "qrbn";

  for (int i = 0; i < 4; i++) {
    int r     = white ? rank - i : rank + i;
    Vector2 p = square_to_screen(file, r, false);
    DrawRectangle((int)p.x, (int)p.y, BLOCK_SIZE, BLOCK_SIZE, (Color){250, 250, 250, 255});

    int t         = (int)(strchr(PIECE_CHARS, pieces[i]) - PIECE_CHARS);
    Rectangle src = {0, 0, (float)textures[t].width, (float)textures[t].height};
    Rectangle dst = {p.x, p.y, BLOCK_SIZE, BLOCK_SIZE};
    DrawTexturePro(textures[t], src, dst, (Vector2){0, 0}, 0.0f, WHITE);
  }
}

int main(void) {
  InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "lack-fish");
  Texture2D textures[12];
  load_pieces(textures);
  bridge_init();
  SetTargetFPS(60);

  int sel_file = -1, sel_rank = -1;
  bool targets[8][8]  = {{false}};
  bool engine_pending = false;
  GameState state     = GAME_ON;
  bool promo_pending  = false;
  int promo_ff, promo_fr, promo_tf, promo_tr;

  while (!WindowShouldClose()) {

    if (engine_pending) {
      bridge_engine_move(THINK_MS);
      engine_pending = false;
    }
    state = bridge_game_state();

    if (state == GAME_ON && !engine_pending && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      int f, r;
      if (screen_to_square(GetMousePosition(), false, &f, &r)) {
        if (promo_pending) {
          /* On attend le choix d'une pièce : quelle case de la colonne a été cliquée ? */
          bool white = (promo_tr == 7);
          int i      = white ? promo_tr - r : r - promo_tr; /* 0 = dame ... 3 = cavalier */

          if (f == promo_tf && i >= 0 && i < 4) {
            bridge_play(promo_ff, promo_fr, promo_tf, promo_tr, "qrbn"[i]);
            engine_pending = true;
          }
          promo_pending = false;
        } else if (sel_file >= 0 &&
                   targets[f][r]) { // piece est selectionnee et on clique sur une
                                    // de ses target -> on joue
          if (bridge_is_promotion(sel_file, sel_rank, f, r)) {
            promo_pending = true;
            promo_ff      = sel_file;
            promo_fr      = sel_rank;
            promo_tf      = f;
            promo_tr      = r;
          } else {
            bridge_play(sel_file, sel_rank, f, r,'q');
            engine_pending = true;
          }
          sel_file       = -1;
          engine_pending = true;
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
    ClearBackground(RAYWHITE);
    draw_board();
    draw_last_move();
    draw_check();
    draw_highlights(sel_file, sel_rank);
    draw_pieces(textures);
    draw_targets(sel_file, targets);
    draw_promotion(promo_pending, promo_tf, promo_tr, textures);

    if (state != GAME_ON) {
      const char *msg = "Nulle";
      if (state == GAME_CHECKMATE) msg = "Checkmate";
      if (state == GAME_STALEMATE) msg = "Pat";
      if (state == GAME_REPETITION) msg = "Nulle par repetition";
      if (state == GAME_FIFTY) msg = "Nulle (50 coups)";
      DrawRectangle(0, SCREEN_WIDTH / 2 - 40, SCREEN_WIDTH, 80,
                    (Color){0, 0, 0, 160}); /* bandeau sombre */
      int w = MeasureText(msg, 40);
      DrawText(msg, (SCREEN_WIDTH - w) / 2, SCREEN_WIDTH / 2 - 20, 40, WHITE);
    }

    EndDrawing();
  }
  unload_pieces(textures);
  bridge_shutdown();
  CloseWindow();
  return 0;
}

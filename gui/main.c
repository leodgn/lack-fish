#include "raylib.h"
#include <string.h>
#include "bridge.h"
#include <stdio.h>

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 800
#define BLOCKS 8
#define BLOCK_SIZE (SCREEN_WIDTH / BLOCKS)
#define COORD_SIZE   16   
#define COORD_MARGIN 4    

static const Color LIGHT = {240, 217, 181, 255};   
static const Color DARK  = {181, 136, 99, 255};

static Vector2 square_to_screen(int file, int rank, bool flipped) {
  int col = flipped ? 7 - file : file;
  int row = flipped ? rank : 7 - rank;     
  return (Vector2){(float)(col * BLOCK_SIZE), (float)(row * BLOCK_SIZE)};
}

static void draw_board(void) {
  for (int rank = 0; rank < BLOCKS; rank++) {
    for (int file = 0; file < BLOCKS; file++) {
      Vector2 p   = square_to_screen(file, rank, false);
      bool dark   = ((rank + file) % 2 == 0);
      Color color = dark ? DARK : LIGHT;        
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

static const char PIECE_CHARS[] = "PNBRQKpnbrqk";   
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
  for (int i = 0; i < 12; i++) UnloadTexture(textures[i]);
}

static void draw_pieces(const Texture2D textures[12]) {
  for (int rank = 0; rank < BLOCKS; rank++) {
    for (int file = 0; file < BLOCKS; file++) {
      char c = bridge_piece_at(file,rank);
      if (c == '\0') continue;
      int i = (int)(strchr(PIECE_CHARS, c) - PIECE_CHARS);
      Vector2 p = square_to_screen(file,rank,false);
      Rectangle src = {0, 0, (float)textures[i].width, (float)textures[i].height};
      Rectangle dst = {p.x, p.y, BLOCK_SIZE, BLOCK_SIZE};
      DrawTexturePro(textures[i], src, dst, (Vector2){0, 0}, 0.0f, WHITE);
    }
  }
}
int main(void) {
  InitWindow(SCREEN_WIDTH,SCREEN_HEIGHT, "lack-fish");
  Texture2D textures[12];
  load_pieces(textures);
  bridge_init();
  SetTargetFPS(60);

  while (!WindowShouldClose()) {   
    BeginDrawing();
    ClearBackground(RAYWHITE);
    draw_board();
    draw_pieces(textures);
    EndDrawing();
  }
  unload_pieces(textures);
  CloseWindow();
  return 0;
}
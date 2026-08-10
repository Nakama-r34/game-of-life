#include "raylib/src/raylib.h"
#include "raylib/src/raymath.h"
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>


#define WIDTH 1600
#define HEIGHT 900

#define TILE_SIZE 25

// Well this idea might work with arenas
size_t game_memory = 0;

void *debug_alloc(size_t size) {
  game_memory += size;
  return malloc(size);
}

Vector2 Vector2RoundDown(Vector2 vec) {
  return (Vector2){ (float)((size_t)vec.x), (float)((size_t)vec.y) };
}

bool *TileAtPos(bool *grid, size_t x, size_t y) {
  return grid + x + WIDTH / TILE_SIZE * y;
}

bool *TileAtVec(bool *grid, Vector2 vec) {
  return grid + (size_t)vec.x + WIDTH / TILE_SIZE * (size_t)vec.y;
}

size_t *TileAtPosAdj(size_t *adj, size_t x, size_t y) {
  return adj + x + WIDTH / TILE_SIZE * y;
}

size_t *TileAtVecAdj(size_t *adj, Vector2 vec) {
  return adj + (size_t)vec.x + WIDTH / TILE_SIZE * (size_t)vec.y;
}

int32_t main() {
  InitWindow(WIDTH, HEIGHT, "Game of Life");

  bool edit_mode = false;
  bool debug_mode = false;
  size_t ups = 20;

  size_t tile_grid_size = WIDTH / TILE_SIZE * HEIGHT / TILE_SIZE;
  bool *tile_grid = debug_alloc(tile_grid_size * sizeof(bool));
  memset(tile_grid, 0, tile_grid_size);

  size_t *tile_grid_adj = debug_alloc(tile_grid_size * sizeof(size_t));
  memset(tile_grid_adj, 0, tile_grid_size);

  double last_time = 0;

  double debug_last_update = 0;
  double debug_last_draw = 0;

  while(!WindowShouldClose()) {
    double debug_update_time_ms = GetTime() * 1000 - debug_last_update * 1000;

    if(IsKeyPressed(KEY_E)) {
      edit_mode = !edit_mode;
    }
    if(IsKeyPressed(KEY_D)) {
      debug_mode = !debug_mode;
    }

    if(!edit_mode) {
      // Implement Game Of Life rules
      size_t time_passed_mis = (size_t)(GetTime() * 1000 * 1000) - (size_t)(last_time * 1000 * 1000);
      size_t update_time_mis = (size_t)((double)1/ups * 1000 * 1000);
      if(time_passed_mis > update_time_mis) {
        for(size_t x = 1; x < WIDTH / TILE_SIZE - 1; x++) {
          for(size_t y = 1; y < HEIGHT / TILE_SIZE - 1; y++) {
            size_t adjacent_tiles = 0;
            for(size_t i = 0; i < 3; i++) {
              for(size_t j = 0; j < 3; j++) {
                if(i == 1 && j == 1) continue;
                adjacent_tiles += *TileAtPos(tile_grid, x + i - 1, y + j - 1);
              }
            }
            *TileAtPosAdj(tile_grid_adj, x, y) = adjacent_tiles;
          }
        }

        for(size_t x = 1; x < WIDTH / TILE_SIZE - 1; x++) {
          for(size_t y = 1; y < HEIGHT / TILE_SIZE - 1; y++) {
            if(*TileAtPosAdj(tile_grid_adj, x, y) < 2)
              *TileAtPos(tile_grid, x, y) = false;

            if(*TileAtPosAdj(tile_grid_adj, x, y) >= 2 && *TileAtPosAdj(tile_grid_adj, x, y) <= 3)
              *TileAtPos(tile_grid, x, y) = *TileAtPos(tile_grid, x, y);

            if(*TileAtPosAdj(tile_grid_adj, x, y) > 3)
              *TileAtPos(tile_grid, x, y) = false;

            if(*TileAtPosAdj(tile_grid_adj, x, y) == 3)
              *TileAtPos(tile_grid, x, y) = true;
          }
        }
        last_time = GetTime();
      }
    }

    if(edit_mode) {
      if(IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        Vector2 mouse_pos = GetMousePosition();
        Vector2 tile_pos = Vector2Scale(mouse_pos, (float)1/TILE_SIZE);
        tile_pos = Vector2RoundDown(tile_pos);

        *TileAtVec(tile_grid, tile_pos) = !(*TileAtVec(tile_grid, tile_pos)); 
      }
      if(IsKeyPressed(KEY_UP)) {
        ups += 2;
      }
      if(IsKeyPressed(KEY_DOWN)) {
        ups -= 2;
      }
    }

    debug_last_update = GetTime();

    double debug_draw_time_ms = GetTime() * 1000 - debug_last_draw * 1000;

    BeginDrawing();
    {
      ClearBackground(BLACK);
      for(size_t tile = 0; tile < WIDTH / TILE_SIZE; tile++) {
        DrawLine(TILE_SIZE * tile, 0, TILE_SIZE * tile, HEIGHT, DARKGRAY);
      }
      for(size_t tile = 0; tile < HEIGHT / TILE_SIZE; tile++) {
        DrawLine(0, TILE_SIZE * tile, WIDTH, TILE_SIZE * tile, DARKGRAY);
      }
      for(size_t x = 0; x < WIDTH / TILE_SIZE; x++) {
        for(size_t y = 0; y < HEIGHT / TILE_SIZE; y++) {
          if(*TileAtPos(tile_grid, x, y)) {
            DrawRectangle(x * TILE_SIZE, y * TILE_SIZE, TILE_SIZE, TILE_SIZE, LIGHTGRAY);
          }
        }
      }
      if(edit_mode) {
        DrawText("Editor Mode!", 10, 10, 24, RAYWHITE);
        DrawText(TextFormat("Updates per Second: %d", ups), 10, 20 + 24, 24, RAYWHITE);
      }
      if(debug_mode) {
        DrawText("Debugger!", 10, HEIGHT - 5 * 34, 24, RAYWHITE);
        DrawText(TextFormat("FPS: %d", GetFPS()), 10, HEIGHT - 4 * 34, 24, RAYWHITE);
        DrawText(TextFormat("Update Time: %.3f ms", debug_update_time_ms), 10, HEIGHT - 3 * 34, 24, RAYWHITE);
        DrawText(TextFormat("Draw Time: %.3f ms", debug_draw_time_ms), 10, HEIGHT - 2 * 34, 24, RAYWHITE);
        DrawText(TextFormat("Game Memory: %ld KB", game_memory / 1024), 10, HEIGHT - 34, 24, RAYWHITE);
      }
    }
    EndDrawing();

    debug_last_draw = GetTime();
  }
  return 0;
}

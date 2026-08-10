#include "wm.c"

#define WIDTH 1600
#define HEIGHT 900

#define TILE_SIZE 25

// Well this idea might work with arenas
size_t game_memory = 0;

void *debug_alloc(size_t size) {
  game_memory += size;
  return malloc(size);
}

bool *TileAtPos(bool *grid, size_t x, size_t y) {
  return grid + x + WIDTH / TILE_SIZE * y;
}

size_t *TileAtPosAdj(size_t *adj, size_t x, size_t y) {
  return adj + x + WIDTH / TILE_SIZE * y;
}

s32 main() {
  WM_Window window = wm_window_open((Vec2) { WIDTH, HEIGHT }, "Game of Life");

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

  while(true) {
    // double debug_update_time_ms = GetTime() * 1000 - debug_last_update * 1000;
    WM_Event event = {0};
    wayland_poll(window);
    while(wm_get_event(window, &event)) {
      wm_handle_event(window, event);
    }

    if(wm_key_down(KEY_E)) {
      edit_mode = !edit_mode;
    }
    if(wm_key_down(KEY_D)) {
      edit_mode = !edit_mode;
    }

    if(!edit_mode) {
      // Implement Game Of Life rules
      // size_t time_passed_mis = (size_t)(GetTime() * 1000 * 1000) - (size_t)(last_time * 1000 * 1000);
      // size_t update_time_mis = (size_t)((double)1/ups * 1000 * 1000);
      // if(time_passed_mis > update_time_mis) {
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
        // last_time = GetTime();
      // }
    }

    if(edit_mode) {
      if(wm_mouse_get_btn(BTN_RIGHT)) {
        Vec2 mouse_pos = {
          .x = (u32)wm_mouse_get_pos().x,
          .y = (u32)wm_mouse_get_pos().y,
        };
        Vec2 tile_pos = { mouse_pos.x / TILE_SIZE, mouse_pos.y / TILE_SIZE };

        *TileAtPos(tile_grid, tile_pos.x, tile_pos.y) = !(*TileAtPos(tile_grid, tile_pos.x, tile_pos.y)); 
      }
      if(wm_key_down(KEY_UP)) {
        ups += 2;
      }
      if(wm_key_down(KEY_DOWN)) {
        ups -= 2;
      }
    }

    // debug_last_update = GetTime();

    // double debug_draw_time_ms = GetTime() * 1000 - debug_last_draw * 1000;

    RL_Canvas canvas = {
      .buffer = wm_get_buffer(window),
      .dim = (Vec2){ WIDTH, HEIGHT },
    };

    RL_Pixel darkgray = { 45, 45, 45, 0 };
    RL_Pixel lightgray = { 125, 125, 125, 0 };
    for(size_t tile = 0; tile < WIDTH / TILE_SIZE; tile++) {
      rl_draw_line(canvas, (Vec2){ TILE_SIZE * tile, 0 }, (Vec2){ TILE_SIZE * tile, HEIGHT }, darkgray);
    }
    for(size_t tile = 0; tile < HEIGHT / TILE_SIZE; tile++) {
      rl_draw_line(canvas, (Vec2){ 0, TILE_SIZE * tile }, (Vec2){ WIDTH, TILE_SIZE * tile }, darkgray);
    }
    for(size_t x = 0; x < WIDTH / TILE_SIZE; x++) {
      for(size_t y = 0; y < HEIGHT / TILE_SIZE; y++) {
        if(*TileAtPos(tile_grid, x, y)) {
          rl_draw_rect(canvas, (Vec2){ x * TILE_SIZE, y * TILE_SIZE }, (Vec2){ TILE_SIZE, TILE_SIZE }, lightgray);
        }
      }
    }
    if(edit_mode) {
      rl_draw_rect(canvas, (Vec2){ 0, 0 }, (Vec2){ 25, 25 }, (RL_Pixel){ .r = 255 });
    }
    if(debug_mode) {
    }

    wm_window_swap_buffer(window);

    // debug_last_draw = GetTime();
  }
  return 0;
}

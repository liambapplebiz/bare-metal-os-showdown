#include "../apps.h"
#include "../wm.h"
#include "../gfx.h"
#include "../audio.h"
#include "../string.h"

#define BRICK_ROWS 5
#define BRICK_COLS 8
#define MAX_SPARKS 24

typedef struct {
    int32_t x, y, vx, vy, life;
    uint32_t color;
} Spark;

typedef struct {
    uint8_t  bricks[BRICK_ROWS][BRICK_COLS];
    int32_t  paddle_x;
    int32_t  paddle_w;
    int32_t  ball_x, ball_y;   /* Fixed-point << 4 */
    int32_t  ball_vx, ball_vy;
    int32_t  score;
    int32_t  lives;
    bool     won;
    bool     game_over;
    bool     paused;
    Spark    sparks[MAX_SPARKS];
} BreakerState;

static BreakerState g_game;

static const uint32_t g_row_colors[BRICK_ROWS] = {
    0xFFFF3898U, /* Neon Magenta */
    0xFF9D50FFU, /* Electric Violet */
    0xFF00E5FFU, /* Neon Cyan */
    0xFF28FFA0U, /* Neon Emerald */
    0xFFFFD038U  /* Solar Amber */
};

static void spawn_sparks(int32_t x, int32_t y, uint32_t col) {
    for (int i = 0; i < MAX_SPARKS; i++) {
        if (g_game.sparks[i].life <= 0) {
            g_game.sparks[i].x = x << 4;
            g_game.sparks[i].y = y << 4;
            g_game.sparks[i].vx = ((int32_t)(krand() % 64) - 32);
            g_game.sparks[i].vy = ((int32_t)(krand() % 64) - 32);
            g_game.sparks[i].life = 14 + (int32_t)(krand() % 12);
            g_game.sparks[i].color = col;
            if ((i & 3) == 3) break;
        }
    }
}

static void game_reset(void) {
    for (int r = 0; r < BRICK_ROWS; r++) {
        for (int c = 0; c < BRICK_COLS; c++) {
            g_game.bricks[r][c] = 1;
        }
    }
    g_game.paddle_w = 78;
    g_game.paddle_x = 180;
    g_game.ball_x = 220 << 4;
    g_game.ball_y = 220 << 4;
    g_game.ball_vx = 36;
    g_game.ball_vy = -42;
    g_game.score = 0;
    g_game.lives = 3;
    g_game.won = false;
    g_game.game_over = false;
    g_game.paused = false;
    memset(g_game.sparks, 0, sizeof(g_game.sparks));
}

static void game_tick(Window* win, uint32_t dt_ms) {
    (void)dt_ms;
    int32_t cw = win->w - 4;
    int32_t ch = win->h - WM_TITLEBAR_H - 3;

    /* Keyboard paddle movement (Left/Right or A/D) */
    if (ps2_key_down(0x4B) || ps2_key_down(0x1E)) g_game.paddle_x -= 6;
    if (ps2_key_down(0x4D) || ps2_key_down(0x20)) g_game.paddle_x += 6;
    g_game.paddle_x = clamp_i32(g_game.paddle_x, 8, cw - g_game.paddle_w - 8);

    /* Update particle sparks */
    for (int i = 0; i < MAX_SPARKS; i++) {
        if (g_game.sparks[i].life > 0) {
            g_game.sparks[i].x += g_game.sparks[i].vx;
            g_game.sparks[i].y += g_game.sparks[i].vy;
            g_game.sparks[i].life--;
        }
    }

    if (g_game.paused || g_game.game_over || g_game.won) return;

    g_game.ball_x += g_game.ball_vx;
    g_game.ball_y += g_game.ball_vy;

    int32_t bx = g_game.ball_x >> 4;
    int32_t by = g_game.ball_y >> 4;
    int32_t play_top = 34;
    int32_t paddle_y = ch - 26;

    /* Wall bounces */
    if (bx < 7) {
        g_game.ball_x = 7 << 4;
        g_game.ball_vx = abs_i32(g_game.ball_vx);
        audio_play_hit();
    } else if (bx > cw - 7) {
        g_game.ball_x = (cw - 7) << 4;
        g_game.ball_vx = -abs_i32(g_game.ball_vx);
        audio_play_hit();
    }
    if (by < play_top + 7) {
        g_game.ball_y = (play_top + 7) << 4;
        g_game.ball_vy = abs_i32(g_game.ball_vy);
        audio_play_hit();
    }

    /* Paddle bounce */
    if (g_game.ball_vy > 0 && by >= paddle_y - 6 && by <= paddle_y + 10 &&
        bx >= g_game.paddle_x - 5 && bx <= g_game.paddle_x + g_game.paddle_w + 5) {
        g_game.ball_vy = -abs_i32(g_game.ball_vy);
        int32_t hit_off = bx - (g_game.paddle_x + g_game.paddle_w / 2);
        g_game.ball_vx = clamp_i32(hit_off * 2, -62, 62);
        if (abs_i32(g_game.ball_vx) < 16) g_game.ball_vx = (hit_off < 0) ? -20 : 20;
        audio_play_hit();
    }

    /* Brick collisions */
    int32_t bw = (cw - 24 - (BRICK_COLS - 1) * 4) / BRICK_COLS;
    int32_t bh = 16;
    int32_t remaining = 0;

    for (int r = 0; r < BRICK_ROWS; r++) {
        for (int c = 0; c < BRICK_COLS; c++) {
            if (!g_game.bricks[r][c]) continue;
            remaining++;
            int32_t rx = 12 + c * (bw + 4);
            int32_t ry = play_top + 14 + r * (bh + 5);
            if (bx + 5 >= rx && bx - 5 <= rx + bw && by + 5 >= ry && by - 5 <= ry + bh) {
                g_game.bricks[r][c] = 0;
                g_game.ball_vy = -g_game.ball_vy;
                g_game.score += (BRICK_ROWS - r) * 25;
                spawn_sparks(rx + bw / 2, ry + bh / 2, g_row_colors[r]);
                audio_play_brick();
                remaining--;
                goto done_bricks;
            }
        }
    }
done_bricks:
    if (remaining == 0) {
        g_game.won = true;
        audio_play_win();
    }

    /* Ball missed paddle */
    if (by > ch + 4) {
        g_game.lives--;
        if (g_game.lives <= 0) {
            g_game.game_over = true;
            audio_play_tone(180, 15);
        } else {
            g_game.ball_x = (g_game.paddle_x + g_game.paddle_w / 2) << 4;
            g_game.ball_y = (paddle_y - 16) << 4;
            g_game.ball_vx = 34;
            g_game.ball_vy = -42;
            audio_play_tone(260, 8);
        }
    }
}

static void game_render(Window* win, int32_t cx, int32_t cy, int32_t cw, int32_t ch) {
    (void)win;
    /* Top HUD strip */
    gfx_fill_rect(cx, cy, cw, 34, rgb(14, 20, 44));
    gfx_fill_rect(cx, cy + 33, cw, 1, rgb(45, 75, 130));

    char hud[48];
    ksnprintf(hud, sizeof(hud), "SCORE: %04d   LIVES: %d", g_game.score, g_game.lives);
    gfx_draw_text(cx + 12, cy + 9, hud, rgb(0, 245, 255));

    /* Reset button */
    int32_t rbx = cx + cw - 72;
    gfx_fill_rounded_rect(rbx, cy + 6, 62, 22, 5, rgb(32, 48, 86));
    gfx_draw_rounded_rect(rbx, cy + 6, 62, 22, 5, rgb(255, 100, 195));
    gfx_draw_text(rbx + 10, cy + 9, "Reset", rgb(245, 245, 255));

    /* Arena background */
    int32_t ay = cy + 34;
    int32_t ah = ch - 34;
    gfx_fill_gradient_v(cx, ay, cw, ah, rgb(6, 9, 22), rgb(14, 10, 34));

    /* Draw neon bricks */
    int32_t bw = (cw - 24 - (BRICK_COLS - 1) * 4) / BRICK_COLS;
    int32_t bh = 16;
    for (int r = 0; r < BRICK_ROWS; r++) {
        for (int c = 0; c < BRICK_COLS; c++) {
            if (!g_game.bricks[r][c]) continue;
            int32_t rx = cx + 12 + c * (bw + 4);
            int32_t ry = ay + 14 + r * (bh + 5);
            gfx_fill_rounded_rect(rx, ry, bw, bh, 4, g_row_colors[r]);
            gfx_fill_rect_alpha(rx + 2, ry + 2, bw - 4, 4, rgb(255, 255, 255), 85);
        }
    }

    /* Draw sparks */
    for (int i = 0; i < MAX_SPARKS; i++) {
        if (g_game.sparks[i].life > 0) {
            gfx_fill_circle(cx + (g_game.sparks[i].x >> 4),
                            cy + (g_game.sparks[i].y >> 4), 2, g_game.sparks[i].color);
        }
    }

    /* Draw glowing paddle */
    int32_t py = cy + ch - 26;
    gfx_fill_rounded_rect_alpha(cx + g_game.paddle_x - 3, py - 2, g_game.paddle_w + 6, 15, 6, rgb(0, 210, 255), 65);
    gfx_fill_rounded_rect(cx + g_game.paddle_x, py, g_game.paddle_w, 11, 5, rgb(0, 245, 255));
    gfx_fill_rect(cx + g_game.paddle_x + 8, py + 2, g_game.paddle_w - 16, 3, rgb(225, 255, 255));

    /* Draw glowing ball */
    int32_t bx = cx + (g_game.ball_x >> 4);
    int32_t by = cy + (g_game.ball_y >> 4);
    gfx_fill_circle_alpha(bx, by, 9, rgb(255, 80, 190), 80);
    gfx_fill_circle(bx, by, 5, rgb(255, 255, 255));

    if (g_game.won || g_game.game_over) {
        const char* msg = g_game.won ? "YOU WIN! CLICK RESET" : "GAME OVER - CLICK RESET";
        int32_t mw = gfx_text_width(msg) + 28;
        int32_t mx = cx + (cw - mw) / 2;
        int32_t my = ay + ah / 2 - 18;
        gfx_fill_rounded_rect_alpha(mx, my, mw, 36, 8, rgb(12, 18, 42), 230);
        gfx_draw_rounded_rect(mx, my, mw, 36, 8, g_game.won ? rgb(40, 255, 165) : rgb(255, 70, 120));
        gfx_draw_text(mx + 14, my + 10, msg, rgb(255, 250, 255));
    }
}

static void game_mouse(Window* win, int32_t lx, int32_t ly, const MouseState* m) {
    int32_t cw = win->w - 4;
    if (m->left_pressed && ly < 34 && lx >= cw - 72 && lx < cw - 10) {
        game_reset();
        audio_play_open();
        return;
    }
    if (ly >= 34) {
        g_game.paddle_x = clamp_i32(lx - g_game.paddle_w / 2, 8, cw - g_game.paddle_w - 8);
    }
}

static void game_key(Window* win, const KeyEvent* ev) {
    (void)win;
    if (!ev->pressed) return;
    if (ev->key == ' ') g_game.paused = !g_game.paused;
    else if (ev->key == 'r' || ev->key == 'R') game_reset();
}

void app_game_register(void) {
    game_reset();
    wm_register_app(APP_GAME, "Neon Breaker - Arcade",
                    514, 42, 488, 314, rgb(255, 195, 55),
                    game_render, game_mouse, game_key, game_tick, &g_game);
}

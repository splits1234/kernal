#include "kernel.h"

/* ---------- tuning knobs: change these to taste ---------- */
#define ROAD_W     300
#define LANES      3
#define LANE_W     (ROAD_W / LANES)
#define CAR_W      30
#define CAR_H      50
#define OBS_W      40
#define OBS_H      40
#define MAX_OBS    8
#define CAR_SPEED  6            /* sideways pixels per tick */

/* colors are 0x00RRGGBB */
#define COL_GRASS  0x00228B22
#define COL_ROAD   0x00404040
#define COL_EDGE   0x00FFFFFF
#define COL_LINE   0x00DDDDDD
#define COL_CAR    0x00FFD700
#define COL_GLASS  0x0044AAFF
#define COL_OBS    0x00DD2222
#define COL_TEXT   0x00FFFFFF

enum game_state { ST_MENU, ST_PLAYING, ST_GAMEOVER };

struct obstacle { int x, y, w, h; bool active; };

static enum game_state state = ST_MENU;
static struct obstacle obs[MAX_OBS];
static int      car_x, car_y, speed, line_off, spawn_timer;
static uint32_t score, high_score;
static uint32_t rng_state = 2463534242u;
static bool     seeded;

/* ---------- random numbers (xorshift32) ---------- */
static uint32_t rand32(void) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

/* ---------- helpers ---------- */
static int road_x(void) { return (gfx_w() - ROAD_W) / 2; }

static bool aabb(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

static int num_digits(uint32_t v) {
    int n = 1;
    while (v >= 10) { v /= 10; n++; }
    return n;
}

static void center_text(int y, const char *s, uint32_t color, int scale) {
    int w = (int)strlen(s) * 8 * scale;
    gfx_draw_string((gfx_w() - w) / 2, y, s, color, scale);
}

static void center_score(int y, const char *label, uint32_t v, int scale) {
    int label_w = (int)strlen(label) * 8 * scale;
    int total_w = label_w + num_digits(v) * 8 * scale;
    int x = (gfx_w() - total_w) / 2;
    gfx_draw_string(x, y, label, COL_TEXT, scale);
    gfx_draw_int(x + label_w, y, (int)v, COL_TEXT, scale);
}

/* ---------- game logic ---------- */
static void reset_game(void) {
    car_x       = road_x() + (ROAD_W - CAR_W) / 2;
    car_y       = gfx_h() - CAR_H - 30;
    speed       = 4;
    line_off    = 0;
    spawn_timer = 30;
    score       = 0;
    for (int i = 0; i < MAX_OBS; i++) obs[i].active = false;
}

static void spawn_obstacle(void) {
    for (int i = 0; i < MAX_OBS; i++) {
        if (obs[i].active) continue;
        int lane = rand32() % LANES;
        obs[i].x = road_x() + lane * LANE_W + (LANE_W - OBS_W) / 2;
        obs[i].y = -OBS_H;
        obs[i].w = OBS_W;
        obs[i].h = OBS_H;
        obs[i].active = true;
        return;
    }
}

static void update_playing(void) {
    int rx = road_x();

    /* steer, then clamp inside the road */
    if (keys[K_A] || keys[K_LEFT])  car_x -= CAR_SPEED;
    if (keys[K_D] || keys[K_RIGHT]) car_x += CAR_SPEED;
    if (car_x < rx)                   car_x = rx;
    if (car_x > rx + ROAD_W - CAR_W)  car_x = rx + ROAD_W - CAR_W;

    /* scroll the lane dashes */
    line_off = (line_off + speed) % 60;

    /* spawn obstacles; the gap shrinks as speed grows */
    if (--spawn_timer <= 0) {
        spawn_obstacle();
        spawn_timer = 70 - speed * 4;
        if (spawn_timer < 22) spawn_timer = 22;
    }

    /* move obstacles and check for crashes */
    for (int i = 0; i < MAX_OBS; i++) {
        if (!obs[i].active) continue;
        obs[i].y += speed;
        if (obs[i].y > gfx_h()) { obs[i].active = false; continue; }
        if (aabb(car_x, car_y, CAR_W, CAR_H, obs[i].x, obs[i].y, obs[i].w, obs[i].h)) {
            if (score > high_score) high_score = score;
            state = ST_GAMEOVER;
            return;
        }
    }

    /* score and difficulty */
    score++;
    speed = 4 + score / 300;
    if (speed > 14) speed = 14;
}

static void update(void) {
    bool enter = key_hit(K_ENTER);
    bool esc   = key_hit(K_ESC);

    switch (state) {
    case ST_MENU:
        if (enter) {
            if (!seeded) {                        /* player timing = free randomness */
                rng_state = (timer_ticks() * 2654435761u) | 1;
                seeded = true;
            }
            reset_game();
            state = ST_PLAYING;
        }
        break;
    case ST_PLAYING:
        if (esc) { state = ST_MENU; break; }
        update_playing();
        break;
    case ST_GAMEOVER:
        if (enter)    { reset_game(); state = ST_PLAYING; }
        else if (esc) { state = ST_MENU; }
        break;
    }
}

/* ---------- drawing ---------- */
static void draw_world(void) {
    int rx = road_x();
    int h  = gfx_h();

    gfx_clear(COL_GRASS);
    gfx_fill_rect(rx, 0, ROAD_W, h, COL_ROAD);
    gfx_fill_rect(rx - 6, 0, 6, h, COL_EDGE);
    gfx_fill_rect(rx + ROAD_W, 0, 6, h, COL_EDGE);

    for (int lane = 1; lane < LANES; lane++)
        for (int y = line_off - 60; y < h; y += 60)
            gfx_fill_rect(rx + lane * LANE_W - 2, y, 4, 30, COL_LINE);

    for (int i = 0; i < MAX_OBS; i++)
        if (obs[i].active)
            gfx_fill_rect(obs[i].x, obs[i].y, obs[i].w, obs[i].h, COL_OBS);

    gfx_fill_rect(car_x, car_y, CAR_W, CAR_H, COL_CAR);
    gfx_fill_rect(car_x + 4, car_y + 10, CAR_W - 8, 12, COL_GLASS);

    gfx_draw_string(10, 10, "SCORE", COL_TEXT, 2);
    gfx_draw_int(10 + 6 * 16, 10, (int)score, COL_TEXT, 2);
    gfx_draw_string(10, 34, "BEST", COL_TEXT, 2);
    gfx_draw_int(10 + 5 * 16, 34, (int)high_score, COL_TEXT, 2);
}

static void draw(void) {
    switch (state) {
    case ST_MENU:
        gfx_clear(0x00101030);
        center_text(180, "KERNEL RACER", 0x00FFD700, 5);
        center_text(300, "PRESS ENTER TO PLAY", COL_TEXT, 2);
        center_text(340, "A/D OR ARROWS TO STEER", 0x00AAAAAA, 2);
        break;
    case ST_PLAYING:
        draw_world();
        break;
    case ST_GAMEOVER:
        draw_world();
        gfx_fill_rect(gfx_w() / 2 - 260, 170, 520, 260, 0x00000000);
        center_text(200, "GAME OVER", 0x00FF3333, 5);
        center_score(290, "SCORE: ", score, 3);
        center_score(330, "BEST: ", high_score, 3);
        center_text(390, "ENTER = RETRY   ESC = MENU", 0x00AAAAAA, 2);
        break;
    }
}

/* ---------- main loop ---------- */
void game_run(void) {
    uint32_t last = timer_ticks();
    for (;;) {
        __asm__ volatile ("hlt");
        uint32_t now = timer_ticks();
        if (now != last) {
            last = now;
            update();
            draw();
            gfx_flip();
        }
    }
}
#include "kernel.h"

/* ---------- tuning knobs: change these to taste ---------- */
#define ROAD_W      300
#define LANES       3
#define LANE_W      (ROAD_W / LANES)
#define CAR_W       30
#define CAR_H       50
#define MAX_OBS     8
#define MAX_COINS   4
#define MAX_SPARKS  28
#define CAR_MAX_VX  7           /* top sideways speed */
#define CAR_ACCEL   2           /* steering responsiveness */
#define CAR_FRICT   1           /* how fast you slide to a stop */
#define NEAR_PX     10          /* near-miss distance */
#define COIN_SCORE  50
#define NEAR_SCORE  25
#define CRASH_TICKS 45

/* colors are 0x00RRGGBB */
#define COL_GRASS   0x00228B22
#define COL_ROAD    0x00404040
#define COL_EDGE    0x00FFFFFF
#define COL_RUMBLE  0x00CC2222
#define COL_LINE    0x00DDDDDD
#define COL_CAR     0x00FFD700
#define COL_GLASS   0x0044AAFF
#define COL_TIRE    0x00111111
#define COL_TEXT    0x00FFFFFF
#define COL_COIN    0x00FFC800
#define COL_GOLD    0x00FFD700
#define COL_DIM     0x00AAAAAA

enum game_state { ST_MENU, ST_PLAYING, ST_CRASH, ST_GAMEOVER };
enum obs_kind   { OBS_CAR, OBS_TRUCK, OBS_CONE };

struct obstacle {
    int x, y, w, h;
    int kind;
    uint32_t color;
    bool active, passed;
};
struct coin  { int x, y; bool active; };
struct spark { int x, y, vx, vy, life; };

static enum game_state state = ST_MENU;
static struct obstacle obs[MAX_OBS];
static struct coin     coins[MAX_COINS];
static struct spark    sparks[MAX_SPARKS];

static int      car_x, car_y, car_vx, speed, line_off, scroll, spawn_timer;
static int      crash_timer, bonus_timer, shx, shy;
static const char *bonus_text = "";
static uint32_t score, high_score, frame;
static bool     new_best;
static uint32_t rng_state = 2463534242u;
static bool     seeded;

static const uint32_t car_palette[] = {
    0x00DD2222, 0x002266DD, 0x00AA33CC, 0x00EE7711, 0x0022BBBB
};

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

/* every world-space rect goes through here so screen shake just works */
static void rect(int x, int y, int w, int h, uint32_t c) {
    gfx_fill_rect(x + shx, y + shy, w, h, c);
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

static int obs_lane(const struct obstacle *o) {
    return (o->x - road_x()) / LANE_W;
}

static void give_bonus(int pts, const char *text) {
    score += pts;
    bonus_text = text;
    bonus_timer = 40;
}

/* ---------- spawning ---------- */
static bool lane_busy(int lane) {
    for (int i = 0; i < MAX_OBS; i++)
        if (obs[i].active && obs_lane(&obs[i]) == lane && obs[i].y < 150)
            return true;
    return false;
}

static void spawn_coin(int avoid_lane) {
    for (int i = 0; i < MAX_COINS; i++) {
        if (coins[i].active) continue;
        int lane = rand32() % LANES;
        if (lane == avoid_lane) lane = (lane + 1) % LANES;
        coins[i].x = road_x() + lane * LANE_W + (LANE_W - 16) / 2;
        coins[i].y = -30;
        coins[i].active = true;
        return;
    }
}

static void spawn_obstacle(void) {
    /* never wall off the whole road: keep at least one lane clear near the top */
    int blocked = 0;
    for (int l = 0; l < LANES; l++) if (lane_busy(l)) blocked++;
    if (blocked >= LANES - 1) { spawn_timer = 8; return; }

    int lane = rand32() % LANES;
    for (int t = 0; t < LANES && lane_busy(lane); t++) lane = (lane + 1) % LANES;

    for (int i = 0; i < MAX_OBS; i++) {
        if (obs[i].active) continue;
        uint32_t r = rand32() % 10;
        struct obstacle *o = &obs[i];
        if (r < 6)      { o->kind = OBS_CAR;   o->w = 40; o->h = 50; }
        else if (r < 8) { o->kind = OBS_TRUCK; o->w = 46; o->h = 90; }
        else            { o->kind = OBS_CONE;  o->w = 24; o->h = 24; }
        o->color  = car_palette[rand32() % 5];
        o->x      = road_x() + lane * LANE_W + (LANE_W - o->w) / 2;
        o->y      = -o->h;
        o->active = true;
        o->passed = false;
        if (rand32() % 3 == 0) spawn_coin(lane);
        return;
    }
}

/* ---------- crash sparks ---------- */
static void start_crash(void) {
    for (int i = 0; i < MAX_SPARKS; i++) {
        sparks[i].x    = car_x + CAR_W / 2;
        sparks[i].y    = car_y + CAR_H / 2;
        sparks[i].vx   = (int)(rand32() % 15) - 7;
        sparks[i].vy   = (int)(rand32() % 15) - 9;
        sparks[i].life = 20 + (int)(rand32() % 25);
    }
    new_best = score > high_score;
    if (new_best) high_score = score;
    crash_timer = CRASH_TICKS;
    state = ST_CRASH;
}

static void update_sparks(void) {
    for (int i = 0; i < MAX_SPARKS; i++) {
        if (sparks[i].life <= 0) continue;
        sparks[i].x += sparks[i].vx;
        sparks[i].y += sparks[i].vy;
        sparks[i].vy += 1;                 /* gravity */
        sparks[i].life--;
    }
}

/* ---------- game logic ---------- */
static void reset_game(void) {
    car_x       = road_x() + (ROAD_W - CAR_W) / 2;
    car_y       = gfx_h() - CAR_H - 30;
    car_vx      = 0;
    speed       = 4;
    line_off    = 0;
    spawn_timer = 30;
    score       = 0;
    bonus_timer = 0;
    new_best    = false;
    for (int i = 0; i < MAX_OBS;    i++) obs[i].active    = false;
    for (int i = 0; i < MAX_COINS;  i++) coins[i].active  = false;
    for (int i = 0; i < MAX_SPARKS; i++) sparks[i].life   = 0;
}

static void update_playing(void) {
    int rx = road_x();

    /* steering with a bit of momentum so it feels like a car, not a cursor */
    bool left  = keys[K_A] || keys[K_LEFT];
    bool right = keys[K_D] || keys[K_RIGHT];
    if (left && !right)       car_vx -= CAR_ACCEL;
    else if (right && !left)  car_vx += CAR_ACCEL;
    else if (car_vx > 0)      car_vx -= CAR_FRICT;
    else if (car_vx < 0)      car_vx += CAR_FRICT;
    if (car_vx >  CAR_MAX_VX) car_vx =  CAR_MAX_VX;
    if (car_vx < -CAR_MAX_VX) car_vx = -CAR_MAX_VX;

    car_x += car_vx;
    if (car_x < rx)                  { car_x = rx;                  car_vx = 0; }
    if (car_x > rx + ROAD_W - CAR_W) { car_x = rx + ROAD_W - CAR_W; car_vx = 0; }

    /* scroll the world */
    line_off = (line_off + speed) % 60;
    scroll  += speed;

    /* spawn obstacles; gap shrinks as speed grows */
    if (--spawn_timer <= 0) {
        spawn_obstacle();
        if (spawn_timer <= 0) {
            spawn_timer = 70 - speed * 4;
            if (spawn_timer < 22) spawn_timer = 22;
        }
    }

    /* forgiving hitbox: tiny bit smaller than the sprite */
    int hx = car_x + 3, hy = car_y + 4, hw = CAR_W - 6, hh = CAR_H - 8;

    /* obstacles: move, near-miss, crash */
    for (int i = 0; i < MAX_OBS; i++) {
        struct obstacle *o = &obs[i];
        if (!o->active) continue;
        o->y += speed;
        if (o->y > gfx_h()) { o->active = false; continue; }

        if (aabb(hx, hy, hw, hh, o->x, o->y, o->w, o->h)) {
            start_crash();
            return;
        }
        if (!o->passed && o->y > car_y + CAR_H) {
            o->passed = true;
            if (aabb(hx - NEAR_PX, car_y, hw + 2 * NEAR_PX, CAR_H,
                     o->x, car_y, o->w, CAR_H))
                give_bonus(NEAR_SCORE, "CLOSE CALL! +25");
        }
    }

    /* coins */
    for (int i = 0; i < MAX_COINS; i++) {
        if (!coins[i].active) continue;
        coins[i].y += speed;
        if (coins[i].y > gfx_h()) { coins[i].active = false; continue; }
        if (aabb(car_x, car_y, CAR_W, CAR_H, coins[i].x, coins[i].y, 16, 16)) {
            coins[i].active = false;
            give_bonus(COIN_SCORE, "COIN! +50");
        }
    }

    if (bonus_timer > 0) bonus_timer--;

    /* score and difficulty */
    score++;
    speed = 4 + score / 300;
    if (speed > 14) speed = 14;
}

static void update(void) {
    bool enter = key_hit(K_ENTER);
    bool esc   = key_hit(K_ESC);
    frame++;

    switch (state) {
    case ST_MENU:
        line_off = (line_off + 4) % 60;       /* idle road animation */
        scroll  += 4;
        if (enter) {
            if (!seeded) {                    /* player timing = free randomness */
                rng_state = (timer_ticks() * 2654435761u) | 1;
                seeded = true;
            }
            reset_game();
            state = ST_PLAYING;
        }
        break;
    case ST_PLAYING:
        if (esc) { reset_game(); state = ST_MENU; break; }
        update_playing();
        break;
    case ST_CRASH:
        update_sparks();
        if (--crash_timer <= 0) state = ST_GAMEOVER;
        break;
    case ST_GAMEOVER:
        if (enter)    { reset_game(); state = ST_PLAYING; }
        else if (esc) { reset_game(); state = ST_MENU; }
        break;
    }
}

/* ---------- drawing ---------- */
static void draw_trees(void) {
    int rx = road_x();
    int h  = gfx_h();
    int left_room  = rx - 40;
    int right_room = gfx_w() - rx - ROAD_W - 50;
    if (left_room < 10 || right_room < 10) return;

    int base = scroll % 120;
    int idx0 = scroll / 120;
    for (int k = -1; k * 120 < h; k++) {
        uint32_t hs = (uint32_t)(idx0 - k) * 2654435761u;
        int y  = k * 120 + base;
        int xl = (int)((hs >> 8)  % (uint32_t)left_room);
        int xr = rx + ROAD_W + 14 + (int)((hs >> 16) % (uint32_t)right_room);

        rect(xl + 10, y + 28, 8, 12, 0x00553311);
        rect(xl,      y,      28, 28, 0x00145214);
        rect(xl + 4,  y + 4,  14, 10, 0x001E7A1E);

        rect(xr + 10, y + 68, 8, 12, 0x00553311);
        rect(xr,      y + 40, 28, 28, 0x00145214);
        rect(xr + 4,  y + 44, 14, 10, 0x001E7A1E);
    }
}

static void draw_car(int x, int y, int vx) {
    int tilt = vx / 3;                        /* cabin leans into the turn */
    rect(x - 3,         y + 6,  4, 12, COL_TIRE);     /* tires */
    rect(x + CAR_W - 1, y + 6,  4, 12, COL_TIRE);
    rect(x - 3,         y + 32, 4, 12, COL_TIRE);
    rect(x + CAR_W - 1, y + 32, 4, 12, COL_TIRE);
    rect(x, y, CAR_W, CAR_H, COL_CAR);                /* body */
    rect(x + 4 + tilt, y + 10, CAR_W - 8, 12, COL_GLASS);
    rect(x + 6, y + 28, CAR_W - 12, 14, 0x00E6B800);  /* roof */
    rect(x + 3, y,      6, 3, 0x00FFFFCC);            /* headlights */
    rect(x + CAR_W - 9, y, 6, 3, 0x00FFFFCC);
    rect(x + 3, y + CAR_H - 3, 6, 3, 0x00FF2222);     /* brake lights */
    rect(x + CAR_W - 9, y + CAR_H - 3, 6, 3, 0x00FF2222);
}

static void draw_obstacle(const struct obstacle *o) {
    if (o->kind == OBS_CONE) {
        rect(o->x, o->y, o->w, o->h, 0x00FF7700);
        rect(o->x + 4, o->y + 9, o->w - 8, 5, COL_TEXT);
    } else if (o->kind == OBS_TRUCK) {
        rect(o->x, o->y, o->w, o->h - 24, 0x00DDDDDD);            /* cargo */
        rect(o->x + 4, o->y + 4, o->w - 8, o->h - 32, 0x00BBBBBB);
        rect(o->x, o->y + o->h - 24, o->w, 24, o->color);         /* cab */
        rect(o->x + 5, o->y + o->h - 18, o->w - 10, 8, COL_GLASS);
    } else {
        rect(o->x, o->y, o->w, o->h, o->color);                   /* car */
        rect(o->x + 5, o->y + o->h - 22, o->w - 10, 10, COL_GLASS);
        rect(o->x + 4, o->y, 8, 3, 0x00FF2222);
        rect(o->x + o->w - 12, o->y, 8, 3, 0x00FF2222);
    }
}

static void draw_world(void) {
    int rx = road_x();
    int h  = gfx_h();

    gfx_clear(COL_GRASS);
    draw_trees();

    rect(rx, 0, ROAD_W, h, COL_ROAD);
    rect(rx - 6, 0, 6, h, COL_EDGE);
    rect(rx + ROAD_W, 0, 6, h, COL_EDGE);

    /* rumble strips that scroll with the road */
    for (int y = line_off - 60; y < h; y += 60) {
        rect(rx - 6,      y, 6, 30, COL_RUMBLE);
        rect(rx + ROAD_W, y, 6, 30, COL_RUMBLE);
    }

    for (int lane = 1; lane < LANES; lane++)
        for (int y = line_off - 60; y < h; y += 60)
            rect(rx + lane * LANE_W - 2, y, 4, 30, COL_LINE);

    for (int i = 0; i < MAX_COINS; i++)
        if (coins[i].active) {
            rect(coins[i].x,     coins[i].y,     16, 16, COL_COIN);
            rect(coins[i].x + 4, coins[i].y + 4,  8,  8, 0x00FFEE88);
        }

    for (int i = 0; i < MAX_OBS; i++)
        if (obs[i].active) draw_obstacle(&obs[i]);

    if (state != ST_CRASH && state != ST_GAMEOVER)
        draw_car(car_x, car_y, car_vx);
    else
        rect(car_x, car_y, CAR_W, CAR_H, 0x00331100);             /* wreck */

    for (int i = 0; i < MAX_SPARKS; i++)
        if (sparks[i].life > 0)
            rect(sparks[i].x, sparks[i].y, 5, 5,
                 (sparks[i].life & 2) ? 0x00FFAA00 : 0x00FFEE44);

    /* HUD (not shaken) */
    gfx_draw_string(10, 10, "SCORE", COL_TEXT, 2);
    gfx_draw_int(10 + 6 * 16, 10, (int)score, COL_TEXT, 2);
    gfx_draw_string(10, 34, "BEST", COL_TEXT, 2);
    gfx_draw_int(10 + 5 * 16, 34, (int)high_score, COL_TEXT, 2);
    gfx_draw_string(10, 58, "SPEED", COL_TEXT, 2);
    gfx_draw_int(10 + 6 * 16, 58, speed * 15, COL_TEXT, 2);

    if (bonus_timer > 0 && state == ST_PLAYING)
        center_text(90, bonus_text, COL_GOLD, 2);
}

static void draw(void) {
    shx = shy = 0;
    switch (state) {
    case ST_MENU:
        draw_world();
        gfx_fill_rect(gfx_w() / 2 - 280, 150, 560, 260, 0x00101030);
        center_text(180, "KERNEL RACER", COL_GOLD, 5);
        if ((frame / 20) & 1)
            center_text(290, "PRESS ENTER TO PLAY", COL_TEXT, 2);
        center_text(330, "A/D OR ARROWS TO STEER", COL_DIM, 2);
        center_text(360, "GRAB COINS, SKIM CARS FOR BONUS", COL_DIM, 2);
        break;
    case ST_PLAYING:
        draw_world();
        break;
    case ST_CRASH: {
        int amp = crash_timer / 6 + 1;
        shx = (int)(rand32() % (uint32_t)(2 * amp + 1)) - amp;
        shy = (int)(rand32() % (uint32_t)(2 * amp + 1)) - amp;
        draw_world();
        break;
    }
    case ST_GAMEOVER:
        draw_world();
        gfx_fill_rect(gfx_w() / 2 - 260, 170, 520, 260, 0x00000000);
        center_text(200, "GAME OVER", 0x00FF3333, 5);
        center_score(290, "SCORE: ", score, 3);
        center_score(330, "BEST: ", high_score, 3);
        if (new_best) center_text(260, "NEW BEST!", COL_GOLD, 2);
        center_text(390, "ENTER = RETRY   ESC = MENU", COL_DIM, 2);
        break;
    }
}

/* ---------- main loop ---------- */
void game_run(void) {
    reset_game();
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
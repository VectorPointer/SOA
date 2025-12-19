#include <libc.h>

#define COLS 80
#define ROWS 25
#define MAX_BALLS 5
#define MAX_OBSTACLES 30
#define MAX_POWERUPS 3

#define GRAVITY 0.035f

#define STATE_PLAYING 0
#define STATE_GAMEOVER 1
int game_state;

typedef struct { unsigned char color; char character; } ScreenCell;
ScreenCell screen_buffer[COLS * ROWS];

#define TICKS_PER_SECOND 18
int fps, frame_count, fps_start_time;

struct obj {
    int x, y;
    float vel_x, vel_y;
    int active;
    int type;
};

#define BALL_X_HITBOX 1
#define BALL_Y_HITBOX 1
#define OBSTACLES_X_HITBOX 3
#define OBSTACLES_Y_HITBOX 1
#define POWERUP_X_HITBOX 1
#define POWERUP_Y_HITBOX 1
#define TARGET_X_HITBOX 8
#define TARGET_Y_HITBOX 3

#define BALL_START_ROW 23.0f

#define MAX_ANGLE 150
#define MIN_ANGLE 30
#define ANGLE_INC 5

#define MAX_POWER 3.0f
#define MIN_POWER 1.5f
#define POWER_INC 0.1f

int level;
int score;
int ammo;
int angle; 
float power; 
int cannon_x;
int balls_in_air;

struct obj balls[MAX_BALLS];
struct obj obstacles[MAX_OBSTACLES];
struct obj target;

#define C_RED    0x0C
#define C_GREEN  0x0A
#define C_YELLOW 0x0E
#define C_WHITE  0x0F
#define C_CYAN   0x0B
#define C_MAGENT 0x0D

float cos_approx(float x) {
    // Normalizar a rango [0, 2*PI]
    while (x < 0) x += 6.2832f;
    while (x > 6.2832f) x -= 6.2832f;
    
    // Serie de Taylor mejorada con más términos
    float x2 = x * x;
    float x4 = x2 * x2;
    float x6 = x4 * x2;
    return 1.0f - (x2 / 2.0f) + (x4 / 24.0f) - (x6 / 720.0f);
}

float sin_approx(float x) {
    // Normalizar a rango [0, 2*PI]
    while (x < 0) x += 6.2832f;
    while (x > 6.2832f) x -= 6.2832f;
    
    // Serie de Taylor mejorada con más términos
    float x2 = x * x;
    float x3 = x2 * x;
    float x5 = x3 * x2;
    float x7 = x5 * x2;
    return x - (x3 / 6.0f) + (x5 / 120.0f) - (x7 / 5040.0f);
}

float radians(float x) {
    return x * 3.14159f / 180.0f;
}

int max(int a, int b) { return (a > b)? a : b; }
int min(int a, int b) { return (a < b)? a : b; }
int abs(int a) { return (a > 0)? a : -a; }
float abs_f(float a) { return (a > 0)? a : -a; }
// ini <= a < fi
int in_between(int a, int ini, int fi) { return (ini <= a && a < fi); }
int x_OK(int x) { return in_between(x, 0, COLS); }
int y_OK(int y) { return in_between(y, 0, ROWS); }

void clear_buffer() {
    for (int i = 0; i < COLS * ROWS; i++) {
        screen_buffer[i].character = ' ';
        screen_buffer[i].color = 0x00;
    }
}

void flush_buffer() { write(10, (char *)screen_buffer, COLS * ROWS * 2); }

void draw_char(int x, int y, char c, unsigned char col) {
    if (x >= 0 && x < COLS && y >= 0 && y < ROWS) {
        int pos = y * COLS + x;
        screen_buffer[pos].character = c;
        screen_buffer[pos].color = col;
    }
}

void draw_text(int x, int y, const char *t, unsigned char col) {
    for (int i = 0; t[i] != '\0'; i++) draw_char(x + i, y, t[i], col);
}

void draw_number(int x, int y, int n, unsigned char col) {
    char buf[10]; int i = 0;
    if (n <= 0) { draw_char(x, y, '0', col); return; }
    int t = n; 
    while (t > 0 && i < 9) { buf[i++] = (t % 10) + '0'; t /= 10; }
    for (int j = 0; j < i; j++) draw_char(x + (i - 1 - j), y, buf[j], col);
}

void update_fps() {
    frame_count++;
    if (frame_count >= 100) {
        int current_time = gettime();
        int elapsed = current_time - fps_start_time;
        if (elapsed > 0) {
            fps = (frame_count * TICKS_PER_SECOND) / elapsed;
        }
        frame_count = 0;
        fps_start_time = current_time;
    }
}

void draw_hud() {
    draw_text(1, 0, "LVL:", C_WHITE);       draw_number(5, 0, level, C_YELLOW);
    draw_text(10, 0, "AMMO:", C_WHITE);    draw_number(15, 0, ammo, (ammo < 3) ? C_RED : C_GREEN);
    draw_text(22, 0, "PWR:", C_CYAN);      draw_number(26, 0, (int)(power*10), C_WHITE);
    draw_text(35, 0, "SCORE:", C_YELLOW);  draw_number(42, 0, score, C_WHITE);
    draw_text(55, 0, "BAKA HP:", C_RED);   draw_number(64, 0, target.active, C_WHITE);
    draw_text(70, 0, "FPS:", C_CYAN);      draw_number(74, 0, fps, C_WHITE);
}

void draw_cannon_barrel(float vx, float vy) {
    for(int i = 1; i <= 3; i++) {
        int tx = cannon_x + (int)(vx * (float)i);
        int ty = 24 + (int)(vy * (float)i);
        draw_char(tx, ty, '*', C_CYAN);
    }
}

void draw_cannon_trajectory(float vx, float vy) {
    int traj_len = max(4 + (int)(power * 5.0f), 30);
    for(int i = 4; i < traj_len; i += 2) {
        int px = cannon_x + (int)(vx * (float)i);
        int py = 24 + (int)(vy * (float)i);
        draw_char(px, py, '.', C_WHITE);
    }
}

void draw_cannon_base() {
    draw_char(cannon_x - 1, 24, '#', C_CYAN);
    draw_char(cannon_x,     24, 'A', C_WHITE);
    draw_char(cannon_x + 1, 24, '#', C_CYAN);
}

void draw_cannon() {
    float rad = radians(angle);
    float vx = cos_approx(rad);
    float vy = -sin_approx(rad);
    draw_cannon_trajectory(vx, vy);
    draw_cannon_barrel(vx, vy);
    draw_cannon_base();
}

void draw_balls() {
    for(int i = 0; i < MAX_BALLS; i++) {
        if(balls[i].active) {
            if (x_OK(balls[i].x) && y_OK(balls[i].y)) {
                draw_char(balls[i].x, balls[i].y, 'O', C_WHITE);
            }
        }
    }
}

void draw_target() {
    if (target.active == 0) return;

    int tx = target.x; int ty = target.y;
    if (x_OK(tx) && y_OK(ty)) {
        draw_text(tx, ty, "/====\\", C_MAGENT);
        draw_text(tx - 1, ty + 1, "| BAKA |", C_GREEN);
        draw_text(tx, ty + 2, "\\====/", C_MAGENT);
    }
}

void draw_obstacles() {
    for (int i = 0; i < MAX_OBSTACLES; i++) {
        if (obstacles[i].active) {
            int ox = (int)obstacles[i].x;
            int oy = (int)obstacles[i].y;
            if (obstacles[i].type == 1) {
                draw_char(ox, oy, '[', C_YELLOW);
                draw_char(ox + 1, oy, '$', C_GREEN);
                draw_char(ox + 2, oy, ']', C_YELLOW);
            } else draw_text(ox, oy, "[]", C_YELLOW);
        }
    }
}

void draw_entities() {
    draw_cannon();
    draw_target();
    draw_obstacles();
}

void draw_game_over() {
    draw_text(32, 11, " GAME OVER ", C_WHITE);
    draw_text(25, 13, "PUNTUACION FINAL:", C_YELLOW);
    draw_number(43, 13, score, C_WHITE);
    draw_text(28, 15, "Presiona 'R' para reiniciar", C_CYAN);
}

void setup_balls() {
    for(int i=0; i<MAX_BALLS; i++) balls[i].active = 0;
}

void setup_target() {
    target.x = 20.0f; target.y = 1.0f;
    target.active = 2 + (level / 2); 
    target.vel_x = 0.15f + (level * 0.04f);
    if (target.vel_x > 0.5f) target.vel_x = 0.5f;
}

void setup_obstacles() {
    for (int i = 0; i < MAX_OBSTACLES; i++) {
        obstacles[i].x = (float)(5 + (i % 8) * 9);
        obstacles[i].y = (float)(6 + (i / 8) * 3);
        obstacles[i].active = (i < 3 + level);
        obstacles[i].type = (i % 3 == 0) ? 1 : 0;
        float speed = 0.12f + (level * 0.02f);
        obstacles[i].vel_x = ((i/8)%2 == 0) ? speed : -speed;
    }
}

void setup_entities() {
    setup_balls();
    setup_target();
    setup_obstacles();
}

void initialize_game() {
    level = 1; score = 0; ammo = 10; power = 1.5f; angle = 90; cannon_x = 40; balls_in_air = 0;
    game_state = STATE_PLAYING;
    fps = frame_count = fps_start_time = 0;
    setup_entities();
}

// moves the ball based on velocity and checks collisions in between
void move_ball(struct obj* ball) {
    if (!ball->active) return;
    
    float new_x = ball->x + ball->vel_x;
    float new_y = ball->y + ball->vel_y;

    // Comprobar colisiones en el recorrido (interpolación lineal)
    int steps = (int)(ball->vel_x * ball->vel_x + ball->vel_y * ball->vel_y) + 1;
    steps = max(steps, BALL_X_HITBOX);

    int collision_found = 0;
    for (int step = 0; step <= steps && !collision_found; step++) {
        float t = (float)step / (float)steps;
        int check_x = (int)(ball->x + (new_x - ball->x) * t);
        int check_y = (int)(ball->y + (new_y - ball->y) * t);

        // Colisión con target
        if (in_between(check_x, target.x, target.x + TARGET_X_HITBOX) && in_between(check_y, target.y, target.y + TARGET_Y_HITBOX)) {
            target.active--;
            score += 50;
            ball->active = 0;
            if (target.active <= 0) {
                level++;
                ammo += 5;
                setup_entities();
            }
            collision_found = 1;
            break;
        }

        // Colisión con obstáculos
        for (int j = 0; j < MAX_OBSTACLES && !collision_found; j++) {
            if (!obstacles[j].active) break;
            int obs_x = obstacles[j].x;
            int obs_y = obstacles[j].y;
            if (in_between(check_x, obs_x, obs_x + OBSTACLES_X_HITBOX) && in_between(check_y, obs_y, obs_y + OBSTACLES_Y_HITBOX)) {
                if (obstacles[j].type == 1) {
                    ammo += 5;
                    score += 120;
                } else {
                    score += 20;
                }
                obstacles[j].active = 0;
                ball->active = 0;
                collision_found = 1;
                break;
            }
        }
    }

    if (!ball->active) return;

    // Rebotes y límites con seguridad
    if (ball->x < 0) {
        ball->x = 0;
        ball->vel_x = -ball->vel_x;
    }
    if (ball->x >= 79) {
        ball->x = 78.5f;
        ball->vel_x = -ball->vel_x;
    }
    if (ball->y >= 25 || ball->y < 0) {
        ball->active = 0;
    }

    ball->x = new_x;
    ball->y = new_y;
    ball->vel_y += GRAVITY; // gravedad
}

void move(struct obj* obs, int x_hitbox, int y_hitbox) {
    float final_x = obs->x + obs->vel_x;
    if (final_x < 1) {
        obs->x = 0;
        obs->vel_x = abs_f(obs->vel_x);
    } else if (final_x > COLS - OBSTACLES_X_HITBOX) {
        obs->x = COLS - 1;
        obs->vel_x = -abs_f(obs->vel_x);
    }
    else obs->x = final_x;
    

}

void move_obstacle(struct obj* o) { move(o, OBSTACLES_X_HITBOX, OBSTACLES_Y_HITBOX); }
void move_target() { if (target.active) move(&target, TARGET_X_HITBOX, TARGET_Y_HITBOX); }

void move_obstacles() {
    for (int i = 0; i < MAX_OBSTACLES; i++) 
        if (obstacles[i].active) move_obstacle(&obstacles[i]);
}

void move_balls() {
    for (int i = 0; i < MAX_BALLS; i++) 
        if (balls[i].active) move_ball(&balls[i]);
}

void game_play() {
    move_target();
    move_obstacles();
    move_balls();
    
    if (ammo <= 0 && balls_in_air == 0) game_state = STATE_GAMEOVER;
}

void game_thread() {
    while(1) {
        if (game_state == STATE_PLAYING) {
            game_play();
            WaitForTick();
        }
    }
}

void graphics_thread(void* arg) {
    fps_start_time = gettime();
    while(1) {
        clear_buffer();
        if (game_state == STATE_PLAYING) {
            draw_hud();
            draw_entities();
        } else draw_game_over();
        flush_buffer();
        update_fps();
    }
}

void fire_ball() {
    for(int i=0; i<MAX_BALLS; i++) {
        if(!balls[i].active) {
            float rad = radians(angle);
            balls[i].x = (float)cannon_x; balls[i].y = BALL_START_ROW;
            balls[i].vel_x = cos_approx(rad) * power;
            balls[i].vel_y = -sin_approx(rad) * power;
            balls[i].active = 1; ammo--; balls_in_air++; break;
        }
    }
}

void k_event(char key, int pressed) {
    if (!pressed) return;
    if (key >= 'A' && key <= 'Z') key += 'Z' - 'A';

    if (game_state == STATE_PLAYING) {
        if (key == 'a' && angle < MAX_ANGLE) angle += ANGLE_INC;
        if (key == 'd' && angle > MIN_ANGLE)  angle -= ANGLE_INC;
        
        if (key == 'w' && power < MAX_POWER) power += POWER_INC;
        if (key == 's' && power > MIN_POWER) power -= POWER_INC;
        
        if (key == 'x' && ammo > 0) fire_ball();
    } else if (key == 'r') initialize_game();
}

int __attribute__ ((__section__(".text.main"))) main(void) {
    initialize_game();
    KeyboardEvent(k_event);
    ThreadCreate(graphics_thread, 0);
    game_thread();

    return 0;
}
#include <libc.h>

#define COLS 80
#define ROWS 25
#define MAX_BALLS 5
#define MAX_OBSTACLES 30

#define GRAVITY 0.035f

#define STATE_PLAYING 0
#define STATE_GAMEOVER 1
#define STATE_READY 2

typedef struct { unsigned char color; char character; } ScreenCell;
volatile ScreenCell screen_buffer[COLS * ROWS];

#define TICKS_PER_SECOND 18
volatile int fps;
volatile int frame_count;
volatile int fps_start_time;

struct obj {
    float x, y;
    float vel_x, vel_y;
    int active;
    int type;
};

#define BALL_X_HITBOX 1
#define BALL_Y_HITBOX 1
#define OBSTACLES_X_HITBOX 3
#define OBSTACLES_Y_HITBOX 1
#define TARGET_X_HITBOX 8
#define TARGET_Y_HITBOX 3

#define BALL_START_ROW 23.0f

#define MAX_ANGLE 150
#define MIN_ANGLE 30
#define ANGLE_INC 5

#define MAX_POWER 25
#define MIN_POWER 15
#define POWER_INC 1

volatile int game_state;
volatile int level;
volatile int score;
volatile int ammo;
volatile int angle; 
volatile int power; 
volatile int cannon_x;

volatile struct obj balls[MAX_BALLS];
volatile struct obj obstacles[MAX_OBSTACLES];
volatile struct obj target;

#define MAX_IMPACTS MAX_BALLS
#define IMPACT_LIFETIME 10 // Cuántos frames dura la X visible

struct effect {
    int x, y;
    int timer;
    int active;
};

volatile struct effect impacts[MAX_IMPACTS];

#define C_RED    0x0C
#define C_GREEN  0x0A
#define C_YELLOW 0x0E
#define C_WHITE  0x0F
#define C_CYAN   0x0B
#define C_MAGENT 0x0D

float cos_approx(float x) {
    while (x < 0) x += 6.2832f;
    while (x > 6.2832f) x -= 6.2832f;
    float x2 = x * x;
    float x4 = x2 * x2;
    float x6 = x4 * x2;
    return 1.0f - (x2 / 2.0f) + (x4 / 24.0f) - (x6 / 720.0f);
}

float sin_approx(float x) {
    while (x < 0) x += 6.2832f;
    while (x > 6.2832f) x -= 6.2832f;
    float x2 = x * x;
    float x3 = x2 * x;
    float x5 = x3 * x2;
    float x7 = x5 * x2;
    return x - (x3 / 6.0f) + (x5 / 120.0f) - (x7 / 5040.0f);
}

float radians(float x) { return x * 3.14159f / 180.0f; }

int max(int a, int b) { return (a > b)? a : b; }
int min(int a, int b) { return (a < b)? a : b; }
int abs(int a) { return (a > 0)? a : -a; }
float abs_f(float a) { return (a > 0)? a : -a; }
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
    if (x_OK(x) && y_OK(y)) {
        int pos = y * COLS + x;
        if (pos > COLS*ROWS) write(1, "ERROR", 5);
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
    draw_text(10, 0, "AMMO:", C_WHITE);     draw_number(15, 0, ammo, (ammo < 3) ? C_RED : C_GREEN);
    draw_text(22, 0, "PWR:", C_CYAN);       draw_number(26, 0, (int)(power), C_WHITE);
    draw_text(35, 0, "SCORE:", C_YELLOW);   draw_number(42, 0, score, C_WHITE);
    draw_text(55, 0, "BAKA HP:", C_RED);    draw_number(64, 0, target.active, C_WHITE);
    draw_text(70, 0, "FPS:", C_CYAN);       draw_number(74, 0, fps, C_WHITE);
}

void draw_cannon_barrel(float vx, float vy) {
    for(int i = 1; i <= 3; i++) {
        draw_char(cannon_x + (int)(vx * i), 24 + (int)(vy * i), '*', C_CYAN);
    }
}

void draw_cannon_trajectory(float vx, float vy) {
    for(int i = 4; i < (int)(power/2); i += 2) {
        draw_char(cannon_x + (int)(vx * i), 24 + (int)(vy * i), '.', C_WHITE);
    }
}

void draw_cannon_base() {
    draw_char(cannon_x - 1, ROWS - 1, '#', C_CYAN);
    draw_char(cannon_x,     ROWS - 1, 'A', C_WHITE);
    draw_char(cannon_x + 1, ROWS - 1, '#', C_CYAN);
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
    draw_balls();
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
    // Usamos el tiempo actual como "semilla" para la aleatoriedad
    unsigned int random_val = (unsigned int)gettime();
    
    // El rango de X será entre 0 y (COLS - TARGET_X_HITBOX), es decir, 0 a 72
    target.x = (float)(random_val % (COLS - TARGET_X_HITBOX));
    
    target.y = 1.0f;
    target.active = 2 + (level / 2); 
    target.vel_x = 0.15f + (level * 0.04f);
    
    // Aleatorizar también la dirección inicial (izquierda o derecha)
    if (random_val % 2 == 0) target.vel_x *= -1;

    if (abs_f(target.vel_x) > 0.5f) {
        target.vel_x = (target.vel_x > 0) ? 0.5f : -0.5f;
    }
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

void setup_impacts() {
    for(int i=0; i<MAX_IMPACTS; i++) impacts[i].active = 0;
}

void setup_entities() {
    setup_balls();
    setup_target();
    setup_obstacles();
}

void initialize_game() {
    level = 1; score = 0; ammo = 10; power = (MAX_POWER + MIN_POWER)/2; angle = 90; cannon_x = 40;
    game_state = STATE_PLAYING;
    setup_entities();
    WaitForTick();  // Si no se pone pueden haber dataraces
}

void move_impact_timer() {
    for (int i = 0; i < MAX_IMPACTS; i++) {
        if (impacts[i].active) {
            impacts[i].timer--;
            if (impacts[i].timer <= 0) impacts[i].active = 0;
        }
    }
}

void draw_impacts() {
    for (int i = 0; i < MAX_IMPACTS; i++) {
        if (impacts[i].active) {
            draw_char(impacts[i].x, impacts[i].y, 'X', C_RED);
        }
    }
}

void add_impact(int x, int y) {
    for (int i = 0; i < MAX_IMPACTS; i++) {
        if (!impacts[i].active) {
            impacts[i].x = x;
            impacts[i].y = y;
            impacts[i].timer = IMPACT_LIFETIME;
            impacts[i].active = 1;
            break;
        }
    }
}

int check_collisions(volatile struct obj* ball, int x, int y) {
    // 1. Colisión con el Objetivo (BAKA)
    if (in_between(x, target.x, target.x + TARGET_X_HITBOX) && 
        in_between(y, target.y, target.y + TARGET_Y_HITBOX)) {
        add_impact(x, y);
        target.active--;
        score += 50;
        if (target.active <= 0) {
            level++;
            ammo += 5;
            setup_entities();
        }
        return 1; // Colisión detectada
    }

    // 2. Colisión con Obstáculos
    for (int j = 0; j < MAX_OBSTACLES; j++) {
        if (!obstacles[j].active) continue;
        
        int ox = obstacles[j].x;
        int oy = obstacles[j].y;
        if (in_between(x, ox, ox + OBSTACLES_X_HITBOX) && 
            in_between(y, oy, oy + OBSTACLES_Y_HITBOX)) {
            add_impact(x, y);
            if (obstacles[j].type == 1) { ammo += 5; score += 120; }
            else { score += 20; }
            
            obstacles[j].active = 0;
            return 1; // Colisión detectada
        }
    }
    return 0;
}

void handle_boundaries(volatile struct obj* ball) {
    // Rebote lateral
    if (ball->x < 0) { ball->x = 0; ball->vel_x *= -1; }
    if (ball->x >= COLS) { ball->x = COLS - 1; ball->vel_x *= -1; }

    // Salida por arriba o abajo
    if (ball->y > ROWS || ball->y < 0) {
        ball->active = 0;
    }
}
void move_ball(volatile struct obj* ball) {
    if (!ball->active) return;

    // Calcular cuántos pasos dar según la velocidad para no saltarse hitboxes
    int steps = (int)(max(abs_f(ball->vel_x), abs_f(ball->vel_y))) + 1;
    
    for (int s = 0; s < steps; s++) {
        ball->x += ball->vel_x / steps;
        ball->y += ball->vel_y / steps;

        if (check_collisions(ball, (int)ball->x, (int)ball->y)) {
            ball->active = 0;
            return;
        }
    }
    ball->vel_y += GRAVITY;
    handle_boundaries(ball);
}

void move(volatile struct obj* o, int width) {
    if (o->vel_x == 0) return;

    o->x += o->vel_x; // Movimiento fluido
    
    // Rebotar en bordes
    if (o->x < 0) {
        o->x = 0;
        o->vel_x = abs_f(o->vel_x);
    } else if (o->x > COLS - width) {
        o->x = (float)(COLS - width);
        o->vel_x = -abs_f(o->vel_x);
    }
}

void move_obstacle(volatile struct obj* o) { 
    move(o, OBSTACLES_X_HITBOX); 
}

void move_target() { 
    if (target.active) move(&target, TARGET_X_HITBOX); 
}

void move_obstacles() {
    for (int i = 0; i < MAX_OBSTACLES; i++) 
        if (obstacles[i].active) move_obstacle(&obstacles[i]);
}

void move_balls() {
    for (int i = 0; i < MAX_BALLS; i++) 
        if (balls[i].active) move_ball(&balls[i]);
}

int balls_in_air() {
    int count = 0;
    for (int i = 0; i < MAX_BALLS; ++i) 
        if (balls[i].active) count++;
    return count;
}

void game_play() {
    move_target();
    move_obstacles();
    move_balls();
    move_impact_timer();
    
    if (ammo <= 0 && balls_in_air() <= 0) game_state = STATE_GAMEOVER;
}

void game_thread() {
    while(1) {
        if (game_state == STATE_PLAYING) game_play();
        else if (game_state == STATE_READY) initialize_game();
        WaitForTick();
    }
}

void graphics_thread(void* arg) {
    fps_start_time = gettime();
    while(1) {
        clear_buffer();
        if (game_state == STATE_PLAYING) {
            draw_hud();
            draw_entities();
            draw_impacts();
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
            balls[i].vel_x = (cos_approx(rad) * power) /10;
            balls[i].vel_y = (-sin_approx(rad) * power) /10;
            balls[i].active = 1; ammo--; break;
        }
    }
}

void k_event(char key, int pressed) {
    if (!pressed) return;
    if (key >= 'A' && key <= 'Z') key += 'a' - 'A'; 

    if (game_state == STATE_PLAYING) {
        if (key == 'a' && angle <= MAX_ANGLE + ANGLE_INC) angle += ANGLE_INC;
        if (key == 'd' && angle >= MIN_ANGLE + ANGLE_INC)  angle -= ANGLE_INC;
        
        if (key == 'w' && power <= MAX_POWER + POWER_INC) power += POWER_INC;
        if (key == 's' && power >= MIN_POWER + POWER_INC) power -= POWER_INC;
        
        if (key == 'x' && ammo > 0) fire_ball();
    } else if (key == 'r') game_state = STATE_READY;
}

int __attribute__ ((__section__(".text.main"))) main(void) {
    initialize_game();
    KeyboardEvent(k_event);
    ThreadCreate(graphics_thread, 0);
    game_thread();

    return 0;
}
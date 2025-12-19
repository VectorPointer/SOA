#include <libc.h>

#define COLS 80
#define ROWS 25
#define MAX_BALLS 5
#define MAX_OBSTACLES 30
#define MAX_POWERUPS 3

#define STATE_PLAYING 0
#define STATE_GAMEOVER 1
int game_state = STATE_PLAYING;

typedef struct { unsigned char color; char character; } ScreenCell;
ScreenCell screen_buffer[COLS * ROWS];

struct obj {
    float x, y;
    float vel_x, vel_y;
    int active;
    int type; 
};

int level = 1;
int score = 0;
int ammo = 10;
int angle = 90; 
float power = 1.5f; 
int cannon_x = 40;

struct obj balls[MAX_BALLS];
struct obj obstacles[MAX_OBSTACLES];
struct obj powerups[MAX_POWERUPS];
struct obj target;

#define C_RED    0x0C
#define C_GREEN  0x0A
#define C_YELLOW 0x0E
#define C_WHITE  0x0F
#define C_CYAN   0x0B
#define C_MAGENT 0x0D

float cos_approx(float x) {
    float x2 = x * x;
    return 1.0f - (x2 / 2.0f) + (x2 * x2 / 24.0f);
}

float sin_approx(float x) {
    float x2 = x * x;
    return x - (x * x2 / 6.0f) + (x * x2 * x2 / 120.0f);
}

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

void draw_hud() {
    draw_text(1, 0, "LVL:", C_WHITE);       draw_number(5, 0, level, C_YELLOW);
    draw_text(10, 0, "AMMO:", C_WHITE);    draw_number(15, 0, ammo, (ammo < 3) ? C_RED : C_GREEN);
    draw_text(22, 0, "PWR:", C_CYAN);      draw_number(26, 0, (int)(power*10), C_WHITE);
    draw_text(35, 0, "SCORE:", C_YELLOW);  draw_number(42, 0, score, C_WHITE);
    draw_text(55, 0, "BAKA HP:", C_RED);   draw_number(64, 0, target.active, C_WHITE);
}

void draw_cannon() {
    float rad = (float)angle * 3.1415f / 180.0f;
    float vx = cos_approx(rad);
    float vy = -sin_approx(rad);

    // 1. DIBUJAR TUBO (Solo si está por encima de la base, y < 24)
    for(int i = 1; i <= 2; i++) {
        int tx = cannon_x + (int)(vx * i);
        int ty = 24 + (int)(vy * i);
        draw_char(tx, ty, '*', C_CYAN);
    }
    

    // 2. DIBUJAR TRAYECTORIA (Solo si y < 24 para no borrar la base)
    for(int i = 4; i < (4 + (int)(power * 5)); i += 2) {
        int px = cannon_x + (int)(vx * i);
        int py = 24 + (int)(vy * i);
        draw_char(px, py, '.', C_WHITE);
    }

    // 3. DIBUJAR BASE (Fila 24 siempre)
    draw_char(cannon_x - 1, 24, '#', C_CYAN);
    draw_char(cannon_x,     24, 'A', C_WHITE);
    draw_char(cannon_x + 1, 24, '#', C_CYAN);
}

void draw_entities() {
    for(int i = 0; i < MAX_BALLS; i++) 
        if(balls[i].active) draw_char((int)balls[i].x, (int)balls[i].y, 'O', C_WHITE);
    
    if (target.active > 0) {
        int tx = (int)target.x; int ty = (int)target.y;
        draw_text(tx, ty, "/====\\", C_MAGENT);
        draw_text(tx - 1, ty + 1, "| BAKA |", C_GREEN);
        draw_text(tx, ty + 2, "\\====/", C_MAGENT);
    }
    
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

    for (int i = 0; i < MAX_POWERUPS; i++)
        if (powerups[i].active) draw_char((int)powerups[i].x, (int)powerups[i].y, '$', C_GREEN);
}

void setup_entities() {
    for(int i=0; i<MAX_BALLS; i++) balls[i].active = 0;
    for(int i=0; i<MAX_POWERUPS; i++) powerups[i].active = 0;
    target.x = 20.0f; target.y = 1.0f;
    target.active = 2 + (level / 2); 
    target.vel_x = 0.15f + (level * 0.04f);
    if (target.vel_x > 0.5f) target.vel_x = 0.5f;

    for (int i = 0; i < MAX_OBSTACLES; i++) {
        obstacles[i].x = (float)(5 + (i % 8) * 9);
        obstacles[i].y = (float)(6 + (i / 8) * 3);
        obstacles[i].active = (i < 3 + level);
        obstacles[i].type = (i % 3 == 0) ? 1 : 0;
        float speed = 0.12f + (level * 0.02f);
        obstacles[i].vel_x = ((i/8)%2 == 0) ? speed : -speed;
    }
}

void reset_game() {
    level = 1; score = 0; ammo = 10; power = 1.5f; angle = 90; cannon_x = 40;
    game_state = STATE_PLAYING;
    setup_entities();
}

void game_thread(void* arg) {
    while(1) {
        if (game_state == STATE_PLAYING) {
            target.x += target.vel_x;
            if (target.x <= 1 || target.x >= 71) target.vel_x *= -1;

            for(int i=0; i<MAX_OBSTACLES; i++) {
                if(obstacles[i].active) {
                    obstacles[i].x += obstacles[i].vel_x;
                    if(obstacles[i].x <= 1 || obstacles[i].x >= 77) obstacles[i].vel_x *= -1;
                }
            }

            for(int i=0; i<MAX_POWERUPS; i++) {
                if(powerups[i].active) {
                    powerups[i].y += powerups[i].vel_y;
                    // Recogida: debe tocar la fila 24 en la posición del cañón
                    if((int)powerups[i].y == 24 && (int)powerups[i].x >= cannon_x - 1 && (int)powerups[i].x <= cannon_x + 1) {
                        ammo += 5; score += 100; powerups[i].active = 0;
                    }
                    if(powerups[i].y > 25) powerups[i].active = 0;
                }
            }

            int balls_in_air = 0;
            for(int i=0; i<MAX_BALLS; i++) {
                if(!balls[i].active) continue;
                balls_in_air++;
                balls[i].x += balls[i].vel_x;
                balls[i].y += balls[i].vel_y;
                balls[i].vel_y += 0.035f;

                if ((int)balls[i].x >= (int)target.x - 1 && (int)balls[i].x < (int)target.x + 7 &&
                    (int)balls[i].y >= (int)target.y && (int)balls[i].y < (int)target.y + 3) {
                    target.active--; score += 50; balls[i].active = 0;
                    if (target.active <= 0) { level++; ammo += 5; setup_entities(); }
                }

                for (int j = 0; j < MAX_OBSTACLES; j++) {
                    if (obstacles[j].active && (int)balls[i].x >= (int)obstacles[j].x && 
                        (int)balls[i].x < (int)obstacles[j].x + 3 && (int)balls[i].y == (int)obstacles[j].y) {
                        if(obstacles[j].type == 1) {
                            for(int p=0; p<MAX_POWERUPS; p++) {
                                if(!powerups[p].active) {
                                    powerups[p].x = obstacles[j].x + 1; powerups[p].y = obstacles[j].y;
                                    powerups[p].vel_y = 0.35f; powerups[p].active = 1; break;
                                }
                            }
                        }
                        obstacles[j].active = 0; balls[i].active = 0; score += 20;
                    }
                }
                if (balls[i].x < 0 || balls[i].x >= 80) balls[i].vel_x *= -1;
                if (balls[i].y >= 25 || balls[i].y < 0) balls[i].active = 0;
            }
            if (ammo <= 0 && balls_in_air == 0) game_state = STATE_GAMEOVER;
        }
        WaitForTick();
    }
}

void graphics_thread(void* arg) {
    while(1) {
        clear_buffer();
        if (game_state == STATE_PLAYING) {
            draw_hud();
            draw_cannon();
            draw_entities();
        } else {
            draw_text(32, 11, " GAME OVER ", C_WHITE);
            draw_text(25, 13, "PUNTUACION FINAL:", C_YELLOW); draw_number(43, 13, score, C_WHITE);
            draw_text(28, 15, "Presiona 'R' para reiniciar", C_CYAN);
        }
        flush_buffer();
    }
}

void fire_ball() {
    for(int i=0; i<MAX_BALLS; i++) {
        if(!balls[i].active) {
            float rad = (float)angle * 3.1415f / 180.0f;
            // La bala sale desde la fila 23 para no chocar con el cañón
            balls[i].x = (float)cannon_x; balls[i].y = 23.0f;
            balls[i].vel_x = cos_approx(rad) * power;
            balls[i].vel_y = -sin_approx(rad) * power;
            balls[i].active = 1; ammo--; break;
        }
    }
}

void k_event(char key, int pressed) {
    if (!pressed) return;
    if (key >= 'A' && key <= 'Z') key += 32;

    if (game_state == STATE_PLAYING) {
        // ÁNGULO LIMITADO: 30 a 150 grados
        if (key == 'a' && angle < 150) angle += 5;
        if (key == 'd' && angle > 30)  angle -= 5;
        
        if (key == 'w' && power < 3.0f) power += 0.1f;
        if (key == 's' && power > 1.5f) power -= 0.1f;
        
        // Límites estrictos para evitar Page Fault lateral
        if (key == 'q' && cannon_x > 2)  cannon_x -= 1;
        if (key == 'e' && cannon_x < 77) cannon_x += 1;
        
        if (key == 'x' && ammo > 0) fire_ball();
    } else if (key == 'r') reset_game();
}

int __attribute__ ((__section__(".text.main"))) main(void) {
    reset_game();
    KeyboardEvent(k_event);
    ThreadCreate(game_thread, 0);
    ThreadCreate(graphics_thread, 0);
    while(1);
}
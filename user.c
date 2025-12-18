#include <libc.h>

#define COLS 80
#define ROWS 25
#define MAX_BALLS 5
#define MAX_OBSTACLES 30
#define MAX_POWERUPS 2

typedef struct {
    unsigned char color; 
    char character;      
} ScreenCell;

ScreenCell screen_buffer[COLS * ROWS];

struct obj {
    float x, y;
    float vel_x, vel_y;
    int active;
    int type; // Para obstáculos (0: normal, 1: móvil) o Powerups (0: Multi, 1: Ammo)
};

// --- Variables Globales ---
int angle = 90;
float power = 1.2f;
int level = 1;
int score = 0;
int ammo = 10;
int cannon_x = 40;

struct obj balls[MAX_BALLS];
struct obj obstacles[MAX_OBSTACLES];
struct obj powerups[MAX_POWERUPS];
struct obj target;

// --- Colores ---
#define C_RED    0x0C
#define C_GREEN  0x0A
#define C_YELLOW 0x0E
#define C_WHITE  0x0F
#define C_GRAY   0x08
#define C_CYAN   0x0B
#define C_MAGENT 0x0D
#define C_BLUE   0x09

// --- Matemáticas ---
float cos_approx(float x) {
    float x2 = x * x;
    return 1.0f - (x2 / 2.0f) + (x2 * x2 / 24.0f);
}

float sin_approx(float x) {
    float x2 = x * x;
    return x - (x * x2 / 6.0f) + (x * x2 * x2 / 120.0f);
}

// --- Utilidades de Dibujo ---
void clear_buffer() {
    for (int i = 0; i < COLS * ROWS; i++) {
        screen_buffer[i].character = ' ';
        screen_buffer[i].color = 0x00;
    }
}

void flush_buffer() {
    write(10, (char *)screen_buffer, COLS * ROWS * 2);
}

void draw_char(int x, int y, char c, unsigned char col) {
    if (x >= 0 && x < COLS && y >= 0 && y < ROWS) {
        int pos = y * COLS + x;
        screen_buffer[pos].character = c;
        screen_buffer[pos].color = col;
    }
}

void draw_text(int x, int y, const char *t, unsigned char col) {
    for (int i = 0; t[i] != '\0' && (x + i) < COLS; i++) draw_char(x + i, y, t[i], col);
}

void draw_number(int x, int y, int n, unsigned char col) {
    char buf[10]; int i = 0;
    if (n <= 0) buf[i++] = '0';
    else {
        int t = n; 
        while (t > 0 && i < 9) { buf[i++] = (t % 10) + '0'; t /= 10; }
    }
    for (int j = 0; j < i; j++) draw_char(x + (i - 1 - j), y, buf[j], col);
}

// --- Lógica ---
void init_level() {
    for(int i=0; i<MAX_BALLS; i++) balls[i].active = 0;
    for(int i=0; i<MAX_POWERUPS; i++) powerups[i].active = 0;
    
    // CONFIGURACIÓN DEL OBJETIVO MÓVIL
    target.x = 35.0f; 
    target.y = 2.0f;
    target.active = 5 + level; // Vida
    // El objetivo se mueve más rápido según el nivel
    target.vel_x = 0.15f + (level * 0.05f); 

    // CONFIGURACIÓN DE OBSTÁCULOS (BARRERAS)
    for (int i = 0; i < MAX_OBSTACLES; i++) {
        obstacles[i].x = (float)(5 + (i % 10) * 7);
        obstacles[i].y = (float)(6 + (i / 10) * 3); // Más espacio entre filas
        obstacles[i].active = (i < 6 + level * 2);
        
        // MOVIMIENTO MEJORADO: Filas alternas se mueven en direcciones opuestas
        float speed = 0.1f + (level * 0.03f);
        if ((i / 10) % 2 == 0) {
            obstacles[i].vel_x = speed;  // Fila par va a la derecha
        } else {
            obstacles[i].vel_x = -speed; // Fila impar va a la izquierda
        }
    }
}

void spawn_powerup(float x, float y) {
    for(int i=0; i<MAX_POWERUPS; i++) {
        if(!powerups[i].active) {
            powerups[i].x = x; powerups[i].y = y;
            powerups[i].active = 1;
            powerups[i].type = (x > 40) ? 1 : 0;
            break;
        }
    }
}

void game_thread(void* arg) {
    while(1) {
        // 1. MOVER EL OBJETIVO (PATRULLA)
        if (target.active > 0) {
            target.x += target.vel_x;
            // Rebotar en los bordes (el objetivo mide 4 de ancho)
            if (target.x <= 0 || target.x >= 75) {
                target.vel_x *= -1;
            }
        }

        // 2. MOVER OBSTÁCULOS (BARRERAS CRUZADAS)
        for(int i=0; i<MAX_OBSTACLES; i++) {
            if(obstacles[i].active) {
                obstacles[i].x += obstacles[i].vel_x;
                // Rebotar obstáculos para que siempre estén bloqueando
                if(obstacles[i].x <= 1 || obstacles[i].x >= 77) {
                    obstacles[i].vel_x *= -1;
                }
            }
        }

        // 3. MOVER PROYECTILES Y COLISIONES
        for(int i=0; i<MAX_BALLS; i++) {
            if(!balls[i].active) continue;
            balls[i].x += balls[i].vel_x;
            balls[i].y += balls[i].vel_y;
            balls[i].vel_y += 0.03f; // Gravedad

            // Colisión con Objetivo Móvil
            if ((int)balls[i].x >= (int)target.x && (int)balls[i].x < (int)target.x + 4 &&
                (int)balls[i].y >= (int)target.y && (int)balls[i].y < (int)target.y + 2) {
                target.active--; score += 50; balls[i].active = 0;
                ammo += 2;
                if (target.active <= 0) { level++; init_level(); }
            }

            // Colisión con Obstáculos
            for (int j = 0; j < MAX_OBSTACLES; j++) {
                if (obstacles[j].active && (int)balls[i].x >= (int)obstacles[j].x && 
                    (int)balls[i].x < (int)obstacles[j].x + 2 && (int)balls[i].y == (int)obstacles[j].y) {
                    obstacles[j].active = 0; balls[i].active = 0; score += 20;
                    ammo += 1;
                }
            }

            if (balls[i].x < 0 || balls[i].x >= 80) balls[i].vel_x *= -1;
            if (balls[i].y >= 25 || balls[i].y < 0) balls[i].active = 0;
        }

        // 4. POWERUPS
        for(int i=0; i<MAX_POWERUPS; i++) {
            if(powerups[i].active) {
                powerups[i].y += 0.08f;
                if(powerups[i].y >= 24 && (int)powerups[i].x >= cannon_x-2 && (int)powerups[i].x <= cannon_x+2) {
                    powerups[i].active = 0; ammo += 10;
                }
                if(powerups[i].y > 25) powerups[i].active = 0;
            }
        }

        for (volatile int i = 0; i < 200000; i++); // Un poco más rápido para fluidez
    }
}

void graphics_thread(void* arg) {
    while(1) {
        clear_buffer();
        
        // HUD mejorado
        draw_text(1, 0, "BALAS:", C_WHITE); draw_number(8, 0, ammo, C_GREEN);
        draw_text(15, 0, "POTENCIA [W-S]:", C_CYAN); draw_number(31, 0, (int)(power*10), C_WHITE);
        draw_text(40, 0, "SCORE:", C_YELLOW); draw_number(47, 0, score, C_WHITE);
        draw_text(60, 0, "OBJ HP:", C_RED); draw_number(68, 0, target.active, C_WHITE);

        // 1. CÁLCULO DE DIRECCIÓN
        float rad = (float)angle * 3.1415f / 180.0f;
        float vx = cos_approx(rad); 
        float vy = -sin_approx(rad);

        // 2. DIBUJAR BARRIL DEL CAÑÓN (Asteriscos fijos)
        for(int i = 1; i <= 3; i++) {
            draw_char(cannon_x + (int)(vx * i), 24 + (int)(vy * i), '*', C_CYAN);
        }
        draw_text(cannon_x - 1, 24, "HMMH", C_BLUE);

        // 3. DIBUJAR TRAYECTORIA (Puntos que escalan con la POTENCIA)
        // Dibujamos una hilera de puntos que muestra el camino inicial
        // La longitud de la guía depende de la variable 'power'
        int guia_longitud = (int)(power * 8); 
        for(int i = 4; i < 4 + guia_longitud; i += 2) {
            int px = cannon_x + (int)(vx * i);
            int py = 24 + (int)(vy * i);
            draw_char(px, py, '.', C_GRAY);
        }

        // 4. DIBUJAR PROYECTILES ACTIVOS
        for(int i = 0; i < MAX_BALLS; i++) {
            if(balls[i].active) {
                draw_char((int)balls[i].x, (int)balls[i].y, 'O', C_WHITE);
            }
        }

        // 5. DIBUJAR POWERUPS
        for(int i = 0; i < MAX_POWERUPS; i++) {
            if(powerups[i].active) draw_char((int)powerups[i].x, (int)powerups[i].y, '?', C_MAGENT);
        }

        // 6. DIBUJAR OBJETIVO Y ENEMIGOS
        if(target.active > 0) {
            draw_text((int)target.x, (int)target.y, "####", C_GREEN);
            draw_text((int)target.x, (int)target.y + 1, "####", C_GREEN);
        }
        
        for (int i = 0; i < MAX_OBSTACLES; i++) {
            if (obstacles[i].active) {
                draw_text((int)obstacles[i].x, (int)obstacles[i].y, "[]", C_GRAY);
            }
        }

        flush_buffer();
    }
}

void shoot() {
    if (ammo <= 0) return;
    for(int i=0; i<MAX_BALLS; i++) {
        if(!balls[i].active) {
            float rad = (float)angle * 3.1415f / 180.0f;
            balls[i].x = (float)cannon_x; balls[i].y = 23.0f;
            balls[i].vel_x = cos_approx(rad) * power;
            balls[i].vel_y = -sin_approx(rad) * power;
            balls[i].active = 1;
            ammo--;
            break;
        }
    }
}

void k_event(char key, int pressed) {
    if (!pressed) return;
    if (key >= 'A' && key <= 'Z') key += 32;

    if (key == 'a' && angle < 170) angle += 5;
    if (key == 'd' && angle > 10)  angle -= 5;
    if (key == 'w' && power < 2.5f) power += 0.1f;
    if (key == 's' && power > 0.5f) power -= 0.1f;
    if (key == 'q' && cannon_x > 3) cannon_x -= 3;
    if (key == 'e' && cannon_x < 76) cannon_x += 3;
    if (key == 'x') shoot(); // CAMBIADO A TECLA 'X'
}

int __attribute__ ((__section__(".text.main"))) main(void) {
    init_level();
    KeyboardEvent(k_event);
    ThreadCreate(game_thread, 0);
    ThreadCreate(graphics_thread, 0);
    while(1);
}
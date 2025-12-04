#include <libc.h>

int angle;  // angle in degrees respect to the horizontal coordinates
int level = 1;  // Nivel actual del juego

// Frame buffer: 80 x 25 matriz con 2 bytes por posición (carácter, color)
typedef struct {
    char character;
    unsigned char color;
} ScreenCell;

ScreenCell screen_buffer[80 * 25];  // Buffer intermedio (frame)

struct obj {
    int x, y;
    int size_x, size_y;
    ScreenCell *sprite;  // Matriz de ScreenCell para el sprite
    int vel_x, vel_y;    // Velocidad del objeto
    int active;          // Si el objeto está activo
    int health;          // Vida del objetivo
    int type;            // Tipo de obstáculo (0=normal, 1=teletransporte)
};

// Definir sprite de la bola
ScreenCell ball_sprite[1] = {
    {'o', 0x0C}  // Caracter 'o', color rojo brillante
};

// Definir sprite de obstáculo (bloque 2x1)
ScreenCell obstacle_sprite[2] = {
    {'#', 0x0E}, {'#', 0x0E}  // Bloques amarillos
};

// Definir sprite de obstáculo teletransporte (2x1)
ScreenCell teleport_sprite[2] = {
    {'@', 0x0D}, {'@', 0x0D}  // Bloques magenta (teletransporte)
};

// Definir sprite del objetivo (3x2)
ScreenCell target_sprite[6] = {
    {'/', 0x0A}, {'O', 0x0A}, {'\\', 0x0A},  // Fila 1 - verde brillante
    {'\\', 0x0A}, {'_', 0x0A}, {'/', 0x0A}   // Fila 2
};

#define MAX_OBSTACLES 40  // Aumentado para más obstáculos en niveles altos
struct obj ball;
struct obj obstacles[MAX_OBSTACLES];
struct obj target;  // El objetivo a destruir

void init_obstacles() {
    int rows = 4 + (level / 3);
    if (rows > 6) rows = 6;
    
    int cols = 10 + (level / 5);  // Crece gradualmente
    if (cols > 12) cols = 12;
    
    // Probabilidad de teletransporte aumenta con nivel
    int teleport_chance = (level >= 4) ? (level * 10) : 0;  // 10%, 20%, 30%...
    
    int obstacle_count = 0;
    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < cols; col++) {
            if (obstacle_count >= MAX_OBSTACLES) break;
            
            obstacles[obstacle_count].x = 5 + col * 6;  // Más compacto
            obstacles[obstacle_count].y = 3 + row * 2;
            obstacles[obstacle_count].size_x = 2;
            obstacles[obstacle_count].size_y = 1;
            
            // Usar "aleatorio" basado en posición
            int random = (row * cols + col + level) % 100;
            if (random < teleport_chance) {
                obstacles[obstacle_count].sprite = teleport_sprite;
                obstacles[obstacle_count].type = 1;
            } else {
                obstacles[obstacle_count].sprite = obstacle_sprite;
                obstacles[obstacle_count].type = 0;
            }
            
            obstacles[obstacle_count].active = 1;
            obstacle_count++;
        }
    }
    
    // Desactivar obstáculos restantes
    for (int i = obstacle_count; i < MAX_OBSTACLES; i++) {
        obstacles[i].active = 0;
    }
}

void init_target() {
    // Inicializar el objetivo
    target.x = 35;
    target.y = 1;
    target.size_x = 3;
    target.size_y = 2;
    target.sprite = target_sprite;
    target.vel_x = 0;
    target.vel_y = 0;
    target.active = 1;
    target.health = 5 + level;  // Vida aumenta con el nivel
    target.type = 0;
}

void clear_buffer() {
    // Limpiar el buffer (preparar para el nuevo frame)
    for (int i = 0; i < 80 * 25; i++) {
        screen_buffer[i].character = ' ';
        screen_buffer[i].color = 0x00;
    }
}

void init() {
    angle = 90;
    level = 1;
    
    // Limpiar buffer solo una vez al inicio
    clear_buffer();
    
    // Inicializar la bola (proyectil)
    ball.x = 40;
    ball.y = 23;  // Posición inicial (abajo)
    ball.size_x = 1;
    ball.size_y = 1;
    ball.sprite = ball_sprite;
    ball.vel_x = 0;
    ball.vel_y = -1;  // Se mueve hacia arriba
    ball.active = 0;  // Inicialmente inactiva
    ball.type = 0;
    
    // Inicializar obstáculos y objetivo
    init_obstacles();
    init_target();
}

int check_collision(struct obj *a, struct obj *b) {
    // Detección de colisión simple (AABB)
    if (a->x < b->x + b->size_x &&
        a->x + a->size_x > b->x &&
        a->y < b->y + b->size_y &&
        a->y + a->size_y > b->y) {
        return 1;
    }
    return 0;
}

void move_obstacles() {
    // Velocidad aumenta con el nivel
    int speed_threshold = 10 - (level / 2);  // Más rápido cada 2 niveles
    if (speed_threshold < 3) speed_threshold = 3;  // Mínimo cada 3 ticks
    
    // Mover obstáculos según el nivel
    if (level >= 3) {
        // A partir del nivel 3, los obstáculos se mueven
        static int move_counter = 0;
        move_counter++;
        
        if (move_counter >= speed_threshold) {  // Velocidad variable
            move_counter = 0;
            
            // Determinar dirección de movimiento
            static int direction = 1;  // 1 = derecha, -1 = izquierda
            
            // Verificar si algún obstáculo toca el borde
            int change_direction = 0;
            for (int i = 0; i < MAX_OBSTACLES; i++) {
                if (obstacles[i].active) {
                    if ((obstacles[i].x <= 0 && direction == -1) ||
                        (obstacles[i].x + obstacles[i].size_x >= 80 && direction == 1)) {
                        change_direction = 1;
                        break;
                    }
                }
            }
            
            // Cambiar dirección y bajar si es necesario
            if (change_direction) {
                direction = -direction;
                for (int i = 0; i < MAX_OBSTACLES; i++) {
                    if (obstacles[i].active) {
                        obstacles[i].y += 1;  // Bajar
                    }
                }
            }
            
            // Mover horizontalmente
            for (int i = 0; i < MAX_OBSTACLES; i++) {
                if (obstacles[i].active) {
                    obstacles[i].x += direction;
                }
            }
        }
    }
}

void move_target() {
    // Velocidad del objetivo aumenta con el nivel
    int target_speed = 15 - level;  // Más rápido cada nivel
    if (target_speed < 5) target_speed = 5;  // Mínimo cada 5 ticks
    
    // Mover objetivo según el nivel
    if (level >= 2) {
        // A partir del nivel 2, el objetivo se mueve
        static int target_counter = 0;
        target_counter++;
        
        if (target_counter >= target_speed) {
            target_counter = 0;
            
            static int target_direction = 1;  // 1 = derecha, -1 = izquierda
            
            // Cambiar dirección si toca los bordes
            if (target.x <= 0) {
                target_direction = 1;
            } else if (target.x + target.size_x >= 80) {
                target_direction = -1;
            }
            
            target.x += target_direction;
        }
    }
}

void teleport_ball() {
    // Teletransportar la bola a una posición aleatoria
    // Usamos el contador de ticks como "aleatorio"
    static int random_seed = 0;
    random_seed++;
    
    ball.x = 10 + (random_seed * 7) % 60;  // Posición X aleatoria
    ball.y = 15 + (random_seed * 3) % 8;   // Posición Y aleatoria
    
    // Invertir dirección vertical
    ball.vel_y = -ball.vel_y;
}

void game(void) {
    while(1) {
        WaitForTick();  // Sincronizar con el reloj del sistema
        
        // Mover obstáculos (si el nivel lo requiere)
        move_obstacles();
        
        // Mover objetivo (si el nivel lo requiere)
        move_target();
        
        // Actualizar posición del proyectil si está activo
        if (ball.active) {
            // Actualizar posición (solo física/lógica)
            ball.x += ball.vel_x;
            ball.y += ball.vel_y;
            
            // Desactivar si sale de la pantalla
            if (ball.x < 0 || ball.x >= 80 || ball.y < 0 || ball.y >= 25) {
                ball.active = 0;
            }
            
            // Detectar colisión con objetivo
            if (target.active && check_collision(&ball, &target)) {
                target.health--;
                if (target.health <= 0) {
                    target.active = 0;  // Destruir objetivo
                    level++;  // Avanzar al siguiente nivel
                    init_obstacles();  // Reiniciar obstáculos
                    init_target();  // Reiniciar objetivo con más vida
                }
                ball.active = 0;  // Desactivar bola
            }
            
            // Detectar colisiones con obstáculos
            for (int i = 0; i < MAX_OBSTACLES; i++) {
                if (obstacles[i].active && check_collision(&ball, &obstacles[i])) {
                    if (obstacles[i].type == 1) {
                        // Obstáculo de teletransporte
                        teleport_ball();
                    } else {
                        // Obstáculo normal - destruir ambos
                        obstacles[i].active = 0;
                        ball.active = 0;
                    }
                    break;
                }
            }
        }
    }
}

void draw_sprite(struct obj *o) {
    // Dibujar sprite en el buffer
    if (o->x < 0 || o->y < 0 || o->x + o->size_x > 80 || o->y + o->size_y > 25) return;
    
    for (int dy = 0; dy < o->size_y; dy++) {
        for (int dx = 0; dx < o->size_x; dx++) {
            int pos = (o->y + dy) * 80 + (o->x + dx);
            int sprite_pos = dy * o->size_x + dx;
            screen_buffer[pos].character = o->sprite[sprite_pos].character;
            screen_buffer[pos].color = o->sprite[sprite_pos].color;
        }
    }
}

void flush_buffer() {
    // Escribir el buffer completo a la memoria de video usando write con fd 10
    // 80 x 25 x 2 bytes (carácter + color)
    write(10, (char *)screen_buffer, 80 * 25 * 2);
}

void graphics(void) {
    while(1) {
        WaitForTick();  // Sincronizar con el reloj del sistema
        
        // Limpiar el buffer
        clear_buffer();
        
        // Dibujar todos los objetos en el buffer
        if (ball.active) draw_sprite(&ball);
        
        // Dibujar obstáculos
        for (int i = 0; i < MAX_OBSTACLES; i++) {
            if (obstacles[i].active) {
                draw_sprite(&obstacles[i]);
            }
        }
        
        // Dibujar objetivo
        if (target.active) {
            draw_sprite(&target);
        }
        
        // Volcar buffer a pantalla usando write con fd 10
        flush_buffer();
    }
}

void launch_ball() {
    if (!ball.active) {
        // Lanzar la bola según el ángulo
        ball.x = 40;
        ball.y = 23;
        
        // Calcular velocidades usando trigonometría
        // angle está en grados, necesitamos radianes
        // Velocidad base del proyectil
        float speed = 1.0;
        
        // Convertir grados a radianes: rad = deg * PI / 180
        float rad = angle * 3.14159 / 180.0;
        
        // cos(angle) da la componente horizontal
        // sin(angle) da la componente vertical
        ball.vel_x = (int)(speed * cos_approx(rad));
        ball.vel_y = -(int)(speed * sin_approx(rad)); // Negativo porque Y crece hacia abajo
        
        ball.active = 1;
    }
}

// Aproximación de coseno usando serie de Taylor (primeros términos)
float cos_approx(float x) {
    // cos(x) ≈ 1 - x²/2 + x⁴/24
    float x2 = x * x;
    return 1.0 - x2/2.0 + (x2*x2)/24.0;
}

// Aproximación de seno usando serie de Taylor (primeros términos)
float sin_approx(float x) {
    // sin(x) ≈ x - x³/6 + x⁵/120
    float x2 = x * x;
    return x - (x*x2)/6.0 + (x*x2*x2)/120.0;
}

void k_event(char key, int pressed) {
    if (!pressed) return;
    
    switch (key)
    {
    case 'a':
        if (angle < 180) angle += 5;  // Girar izquierda
        break;
    case 'd':
        if (angle > 0) angle -= 5;    // Girar derecha
        break;
    case ' ':
        launch_ball();  // Lanzar proyectil con espacio
        break;
    
    default:
        break;
    }
}

int __attribute__ ((__section__(".text.main")))
  main(void)
{
    init();
    KeyboardEvent(k_event);
    ThreadCreate(game, 0);
    ThreadCreate(graphics, 0);
}
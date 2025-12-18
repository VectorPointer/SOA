#include <libc.h>
#include <errno.h>

#define NULL ((void*)0)
#define SCREEN_BYTES (80*25*2)
#define TICKS_PER_SECOND 18
#define FPS_THRESHOLD 30

char buff[24];
int pid;
int shared_counter = 0;
int thread_finished = 0;
int test4_value = 0;
int thread_errno_value = 0;

/* Variables para tests de pilas separadas */
int thread1_done = 0;
int thread2_done = 0;
int thread1_stack_ok = 0;
int thread2_stack_ok = 0;
int main_errno_before = 0;
int main_errno_after = 0;
char screen_frame[SCREEN_BYTES];
int test16_ok = 0;
int test17_ok = 0;
int test17_fps = 0;

// TEST 1: Crear y destruir thread
void test1_thread_func(void* a) { thread_finished = 1; }

void test1_create_destroy() {
    char msg[] = "TEST 1: Crear y destruir thread... ";
    write(1, msg, strlen(msg));
    
    thread_finished = 0;
    int tid = ThreadCreate(test1_thread_func, (void*)0);
    if (tid < 0) { char f[] = "FAIL\n"; write(1, f, strlen(f)); return; }
    
    int i;
    for (i = 0; i < 1000 && !thread_finished; i++) yield();
    
    if (thread_finished) { char ok[] = "OK\n"; write(1, ok, strlen(ok)); }
    else { char f[] = "FAIL\n"; write(1, f, strlen(f)); }
}

// TEST 2: Memoria compartida
void test2_thread_func(void* a) {
    int i;
    for (i = 0; i < 100; i++) shared_counter++;
    thread_finished = 1;
}

void test2_shared_memory() {
    char msg[] = "TEST 2: Memoria compartida... ";
    write(1, msg, strlen(msg));
    
    shared_counter = 0;
    thread_finished = 0;
    int tid = ThreadCreate(test2_thread_func, (void*)0);
    if (tid < 0) { char f[] = "FAIL\n"; write(1, f, strlen(f)); return; }
    
    int i;
    for (i = 0; i < 1000 && !thread_finished; i++) yield();
    
    if (shared_counter == 100) { char ok[] = "OK (counter=100)\n"; write(1, ok, strlen(ok)); }
    else { char f[] = "FAIL\n"; write(1, f, strlen(f)); }
}

// TEST 3: TLS errno independiente - verifica que threads tienen errno separado
void test3_thread_func(void* a) {
    errno = 42;
    thread_errno_value = errno;
    thread_finished = 1;
}

void test3_tls_errno() {
    char msg[] = "TEST 3: TLS errno independiente... ";
    write(1, msg, strlen(msg));
    
    errno = 99;  // Valor en thread principal
    main_errno_before = errno;
    
    thread_finished = 0;
    thread_errno_value = 0;
    int tid = ThreadCreate(test3_thread_func, (void*)0);
    if (tid < 0) { char f[] = "FAIL (create)\n"; write(1, f, strlen(f)); return; }
    
    int i;
    for (i = 0; i < 1000 && !thread_finished; i++) yield();
    
    main_errno_after = errno;  // Debería seguir siendo 99
    
    if (thread_errno_value == 42 && main_errno_after == 99) { 
        char ok[] = "OK (thread=42, main=99)\n"; 
        write(1, ok, strlen(ok)); 
    }
    else { char f[] = "FAIL\n"; write(1, f, strlen(f)); }
}

// TEST 4: Paso de parámetros
void test4_thread_func(void* a) {
    int* ptr = (int*)a;
    *ptr = (*ptr) * 2;
    thread_finished = 1;
}

void test4_parameters() {
    char msg[] = "TEST 4: Paso de parametros... ";
    write(1, msg, strlen(msg));
    
    thread_finished = 0;
    test4_value = 21;
    int tid = ThreadCreate(test4_thread_func, &test4_value);
    if (tid < 0) { char f[] = "FAIL\n"; write(1, f, strlen(f)); return; }
    
    int i;
    for (i = 0; i < 1000 && !thread_finished; i++) yield();
    
    if (test4_value == 42) { char ok[] = "OK (21*2=42)\n"; write(1, ok, strlen(ok)); }
    else { char f[] = "FAIL\n"; write(1, f, strlen(f)); }
}

// TEST 5: Crecimiento de pila + errno sigue funcionando
void test5_thread_func(void* a) {
    // Usar mucha pila para forzar crecimiento (page fault)
    volatile char big_array[4096];  // 4KB en la pila - fuerza crecimiento
    int i;
    for (i = 0; i < 4096; i++) big_array[i] = (char)i;
    
    // Verificar que big_array tiene los valores correctos (evita optimización)
    int sum = 0;
    for (i = 0; i < 4096; i++) sum += big_array[i];
    
    // Verificar que errno sigue funcionando tras crecer la pila
    errno = 123;
    if (errno == 123 && sum != 0) {
        test4_value = 1;  // OK
    } else {
        test4_value = 0;  // FAIL
    }
    thread_finished = 1;
}

void test5_stack_growth() {
    char msg[] = "TEST 5: Crecimiento pila + errno... ";
    write(1, msg, strlen(msg));
    
    thread_finished = 0;
    test4_value = 0;
    int tid = ThreadCreate(test5_thread_func, (void*)0);
    if (tid < 0) { char f[] = "FAIL (create)\n"; write(1, f, strlen(f)); return; }
    
    int i;
    for (i = 0; i < 2000 && !thread_finished; i++) yield();
    
    if (thread_finished && test4_value == 1) { 
        char ok[] = "OK\n"; 
        write(1, ok, strlen(ok)); 
    }
    else { char f[] = "FAIL\n"; write(1, f, strlen(f)); }
}

// TEST 6: Múltiples threads simultáneos con pilas separadas
void test6_thread1_func(void* a) {
    char local_array[512];
    int i;
    // Llenar con patrón específico
    for (i = 0; i < 512; i++) local_array[i] = 0xAA;
    
    // Esperar un poco
    for (i = 0; i < 100; i++) yield();
    
    // Verificar que nadie machacó nuestra pila
    int ok = 1;
    for (i = 0; i < 512; i++) {
        if (local_array[i] != (char)0xAA) ok = 0;
    }
    thread1_stack_ok = ok;
    thread1_done = 1;
}

void test6_thread2_func(void* a) {
    char local_array[512];
    int i;
    // Llenar con patrón diferente
    for (i = 0; i < 512; i++) local_array[i] = 0x55;
    
    // Esperar un poco
    for (i = 0; i < 100; i++) yield();
    
    // Verificar que nadie machacó nuestra pila
    int ok = 1;
    for (i = 0; i < 512; i++) {
        if (local_array[i] != (char)0x55) ok = 0;
    }
    thread2_stack_ok = ok;
    thread2_done = 1;
}

void test6_multiple_threads() {
    char msg[] = "TEST 6: Pilas separadas (2 threads)... ";
    write(1, msg, strlen(msg));
    
    thread1_done = 0;
    thread2_done = 0;
    thread1_stack_ok = 0;
    thread2_stack_ok = 0;
    
    int tid1 = ThreadCreate(test6_thread1_func, (void*)0);
    int tid2 = ThreadCreate(test6_thread2_func, (void*)0);
    
    if (tid1 < 0 || tid2 < 0) { 
        char f[] = "FAIL (create)\n"; 
        write(1, f, strlen(f)); 
        return; 
    }
    
    int i;
    for (i = 0; i < 2000 && (!thread1_done || !thread2_done); i++) yield();
    
    if (thread1_done && thread2_done && thread1_stack_ok && thread2_stack_ok) { 
        char ok[] = "OK\n"; 
        write(1, ok, strlen(ok)); 
    }
    else { char f[] = "FAIL\n"; write(1, f, strlen(f)); }
}

// TEST 7: Write desde pila de thread (verifica acceso kernel a pila de thread)
void test7_thread_func(void* a) {
    char local_msg[] = "hola";  // String en pila del thread
    int ret = write(1, local_msg, 4);  // write debe poder acceder a esta memoria
    if (ret == 4) {
        test4_value = 1;
    } else {
        test4_value = 0;
    }
    thread_finished = 1;
}

void test7_write_from_thread_stack() {
    char msg[] = "TEST 7: Write desde pila thread... ";
    write(1, msg, strlen(msg));
    
    thread_finished = 0;
    test4_value = 0;
    int tid = ThreadCreate(test7_thread_func, (void*)0);
    if (tid < 0) { char f[] = "FAIL (create)\n"; write(1, f, strlen(f)); return; }
    
    int i;
    for (i = 0; i < 1000 && !thread_finished; i++) yield();
    
    if (thread_finished && test4_value == 1) { 
        char ok[] = " OK\n";  // Espacio porque "hola" ya se imprimió
        write(1, ok, strlen(ok)); 
    }
    else { char f[] = "FAIL\n"; write(1, f, strlen(f)); }
}

// TEST 8: Threads anidados - un thread crea otro thread
volatile int nested_thread_done = 0;
volatile int child_thread_value = 0;

void test8_child_thread(void* a) {
    // Soy el thread hijo (creado por otro thread)
    child_thread_value = 42;
    nested_thread_done = 1;
    // ThreadExit implícito via pthread_wrapper
}

void test8_parent_thread(void* a) {
    // Soy un thread que va a crear otro thread
    int child_tid = ThreadCreate(test8_child_thread, (void*)0);
    if (child_tid < 0) {
        test4_value = -1;  // Error al crear thread hijo
        thread_finished = 1;
        return;
    }
    
    // Esperar a que el thread hijo termine
    int i;
    for (i = 0; i < 1000 && !nested_thread_done; i++) yield();
    
    if (nested_thread_done && child_thread_value == 42) {
        test4_value = 1;  // OK
    } else {
        test4_value = 0;  // FAIL
    }
    thread_finished = 1;
    // ThreadExit implícito via pthread_wrapper
}

void test8_nested_threads() {
    char msg[] = "TEST 8: Threads anidados (A->B)... ";
    write(1, msg, strlen(msg));
    
    thread_finished = 0;
    nested_thread_done = 0;
    test4_value = 0;
    child_thread_value = 0;
    
    int tid = ThreadCreate(test8_parent_thread, (void*)0);
    if (tid < 0) { char f[] = "FAIL (create)\n"; write(1, f, strlen(f)); return; }
    
    int i;
    for (i = 0; i < 3000 && !thread_finished; i++) yield();
    
    if (thread_finished && test4_value == 1) { 
        char ok[] = "OK\n"; 
        write(1, ok, strlen(ok)); 
    }
    else { char f[] = "FAIL\n"; write(1, f, strlen(f)); }
}

// TEST 9: Fork copia pila de usuario
void test9_fork_copies_stack() {
    char msg[] = "TEST 9: Fork copia pila usuario... ";
    write(1, msg, strlen(msg));
    
    // Poner valores en variables locales (en la pila)
    volatile int stack_var1 = 12345;
    volatile int stack_var2 = 67890;
    volatile char stack_array[16];
    int i;
    for (i = 0; i < 16; i++) stack_array[i] = (char)(i + 100);
    
    int child_pid = fork();
    
    if (child_pid < 0) {
        char f[] = "FAIL (fork error)\n";
        write(1, f, strlen(f));
        return;
    }
    
    if (child_pid == 0) {
        // Proceso hijo - verificar que la pila se copió correctamente
        int ok = 1;
        
        if (stack_var1 != 12345) ok = 0;
        if (stack_var2 != 67890) ok = 0;
        for (i = 0; i < 16; i++) {
            if (stack_array[i] != (char)(i + 100)) ok = 0;
        }
        
        if (ok) {
            char m[] = "OK (hijo verifico pila)\n";
            write(1, m, strlen(m));
        } else {
            char m[] = "FAIL (pila no copiada)\n";
            write(1, m, strlen(m));
        }
        
        // Terminar hijo rápido
        exit();
    } else {
        // Proceso padre - pequeña espera y continuar
        for (i = 0; i < 50; i++) yield();
    }
}

// TEST 10: sys_exit debe matar todos los threads del proceso
void test10_thread_func(void* a) {
    shared_counter++;
    /* Simular trabajo corto */
    int i;
    for (i = 0; i < 10; i++) yield();
}

void test10_sys_exit_kills_threads() {
    char msg[] = "TEST 10: sys_exit mata threads... ";
    write(1, msg, strlen(msg));

    int child = fork();
    if (child < 0) {
        char f[] = "FAIL (fork)\n";
        write(1, f, strlen(f));
        return;
    }

    if (child == 0) {
        /* Hijo: crear threads y terminar proceso con exit */
        ThreadCreate(test10_thread_func, (void*)0);
        ThreadCreate(test10_thread_func, (void*)0);

        int i;
        for (i = 0; i < 50; i++) yield();

        exit(); /* No debe dejar threads vivos ni recursos sin liberar */
    }

    /* Padre: deja que el hijo ejecute y muera */
    int i;
    for (i = 0; i < 200; i++) yield();

    char ok[] = "OK\n";
    write(1, ok, strlen(ok));
}

// TEST 18: WaitForTick - esperar por tick de reloj
volatile int tick_count = 0;

void test18_waitfortick() {
    char msg[] = "TEST 18: WaitForTick basico... ";
    write(1, msg, strlen(msg));
    
    int start_time = gettime();
    
    // Esperar 5 ticks del reloj
    int i;
    for (i = 0; i < 5; i++) {
        int ret = WaitForTick();
        if (ret < 0) {
            char f[] = "FAIL (WaitForTick error)\n";
            write(1, f, strlen(f));
            return;
        }
        tick_count++;
    }
    
    int end_time = gettime();
    int elapsed = end_time - start_time;
    
    // Verificar que pasó tiempo (al menos 5 ticks)
    if (elapsed >= 5 && tick_count == 5) {
        char ok[] = "OK (5 ticks)\n";
        write(1, ok, strlen(ok));
    } else {
        char f[] = "FAIL (tiempo)\n";
        write(1, f, strlen(f));
    }
}

// TEST 19: WaitForTick con múltiples threads
volatile int thread_tick_count1 = 0;
volatile int thread_tick_count2 = 0;
volatile int thread_wait_done1 = 0;
volatile int thread_wait_done2 = 0;

void test19_thread1_func(void* a) {
    int i;
    for (i = 0; i < 3; i++) {
        WaitForTick();
        thread_tick_count1++;
    }
    thread_wait_done1 = 1;
}

void test19_thread2_func(void* a) {
    int i;
    for (i = 0; i < 3; i++) {
        WaitForTick();
        thread_tick_count2++;
    }
    thread_wait_done2 = 1;
}

void test19_waitfortick_threads() {
    char msg[] = "TEST 19: WaitForTick con threads... ";
    write(1, msg, strlen(msg));
    
    thread_tick_count1 = 0;
    thread_tick_count2 = 0;
    thread_wait_done1 = 0;
    thread_wait_done2 = 0;
    
    int tid1 = ThreadCreate(test19_thread1_func, (void*)0);
    int tid2 = ThreadCreate(test19_thread2_func, (void*)0);
    
    if (tid1 < 0 || tid2 < 0) {
        char f[] = "FAIL (create)\n";
        write(1, f, strlen(f));
        return;
    }
    
    // Esperar a que ambos threads terminen
    int timeout = 0;
    while ((!thread_wait_done1 || !thread_wait_done2) && timeout < 500) {
        yield();
        timeout++;
    }
    
    if (thread_wait_done1 && thread_wait_done2 && 
        thread_tick_count1 == 3 && thread_tick_count2 == 3) {
        char ok[] = "OK (ambos threads)\n";
        write(1, ok, strlen(ok));
    } else {
        char f[] = "FAIL\n";
        write(1, f, strlen(f));
    }
}

// TEST 11: KeyboardEvent básico - registrar handler

volatile int key_event_count = 0;
volatile char last_key = 0;

void test11_keyboard_handler(char key, int pressed) {
    last_key = key;
    key_event_count++;
}

void test11_keyboard_basic() {
    char msg[] = "TEST 11: KeyboardEvent basico... ";
    write(1, msg, strlen(msg));
    
    int ret = KeyboardEvent(test11_keyboard_handler);
    if (ret < 0) {
        char f[] = "FAIL (registro)\n";
        write(1, f, strlen(f));
        return;
    }
    
    char m[] = "Presiona una tecla...\n";
    write(1, m, strlen(m));
    
    while(key_event_count == 0);
    
    char ok[] = "OK (evento recibido)\n";
    write(1, ok, strlen(ok));
}

// TEST 12: Pila auxiliar separada de pila normal
volatile int handler_ran = 0;

void test12_keyboard_handler(char key, int pressed) {
    // Usar pila del handler
    volatile char handler_local[512];
    int i;
    for (i = 0; i < 512; i++) handler_local[i] = 0xBB;
    
    // Verificar escritura
    for (i = 0; i < 512; i++) {
        if (handler_local[i] != (char)0xBB) return;
    }
    handler_ran = 1;
}

void test12_separate_aux_stack() {
    char msg[] = "TEST 12: Pila auxiliar separada... ";
    write(1, msg, strlen(msg));
    
    // Poner algo en la pila principal
    volatile char main_local[512];
    int i;
    for (i = 0; i < 512; i++) main_local[i] = 0xCC;
    
    handler_ran = 0;
    
    int ret = KeyboardEvent(test12_keyboard_handler);
    if (ret < 0) {
        char f[] = "FAIL (registro)\n";
        write(1, f, strlen(f));
        return;
    }
    
    char m[] = "Presiona una tecla...\n";
    write(1, m, strlen(m));
    while (handler_ran == 0);
    
    // Verificar que la pila principal no se corrompió
    int ok = 1;
    for (i = 0; i < 512; i++) {
        if (main_local[i] != (char)0xCC) ok = 0;
    }
    
    if (ok) {
        char ok_msg[] = "OK (pilas separadas)\n";
        write(1, ok_msg, strlen(ok_msg));
    } else {
        char f[] = "FAIL\n";
        write(1, f, strlen(f));
    }
}

// TEST 13: int 0x2b fuera de keyboard handler no hace nada
void test13_interrupt_2b_outside() {
    char msg[] = "TEST 13: int 0x2b fuera de handler... ";
    write(1, msg, strlen(msg));
    
    interrupt_2b();
    
    char ok[] = "OK (no crash)\n";
    write(1, ok, strlen(ok));
}

// TEST 14: KeyboardEvent con NULL debe fallar
void test14_null_handler() {
    char msg[] = "TEST 14: KeyboardEvent(NULL)... ";
    write(1, msg, strlen(msg));
    
    int ret = KeyboardEvent(NULL);
    
    if (ret < 0) {
        char ok[] = "OK (rechazado)\n";
        write(1, ok, strlen(ok));
    } else {
        char f[] = "FAIL\n";
        write(1, f, strlen(f));
    }
}

// TEST 15: Write desde handler debe fallar
volatile int write_in_handler_failed = 0;

void test15_keyboard_handler(char key, int pressed) {
    char msg[] = "handler intenta write\n";
    int ret = write(1, msg, strlen(msg));
    
    if (ret < 0) {
        write_in_handler_failed = 1;  // OK, write rechazado
    } else {
        write_in_handler_failed = 0;  // FAIL, write permitido
    }
}

void test15_write_in_handler() {
    char msg[] = "TEST 15: Write en handler prohibido... ";
    write(1, msg, strlen(msg));
    
    write_in_handler_failed = 0;
    
    int ret = KeyboardEvent(test15_keyboard_handler);
    if (ret < 0) {
        char f[] = "FAIL (registro)\n";
        write(1, f, strlen(f));
        return;
    }
    
    char m[] = "Presiona una tecla...\n";
    write(1, m, strlen(m));
    
    while (write_in_handler_failed == 0);
    
    char ok[] = "OK (write rechazado)\n";
    write(1, ok, strlen(ok));
}

// TEST 16: write a full screen frame through fd=10
void test16_write_screen() {
    interrupt_2b();  // asegúrate de no quedar marcado como in_kb_ev

    int i;
    for (i = 0; i < SCREEN_BYTES / 2; i++) {
        screen_frame[i*2]   = 0x1E;   // color: yellow on blue-ish
        screen_frame[i*2+1] = ' ';    // space by default
    }
    const char *text = "PANTALLA_TEST_OK";
    for (i = 0; text[i] && i < 80; i++) {
        screen_frame[i*2+1] = text[i];
    }

    int ret_full = write(10, screen_frame, sizeof(screen_frame));
    int ret_over = write(10, screen_frame, sizeof(screen_frame) + 32);

    test16_ok = (ret_full == sizeof(screen_frame) && ret_over < 0);
    /* Imprimir resultado inmediato para que el usuario lo vea en consola */
    char header[] = "=== Resultado Test 16 ===\n";
    write(1, header, strlen(header));
    if (test16_ok) {
        char ok16[] = "TEST 16: OK (frame copiado, tamano exacto obligatorio)\n";
        write(1, ok16, strlen(ok16));
    } else {
        char f16[] = "TEST 16: FAIL\n";
        write(1, f16, strlen(f16));
    }
}

// TEST 17: Calcular FPS escribiendo en pantalla
void test17_screen_fps() {
    interrupt_2b();  // limpiar posible estado de teclado pendiente

    const int frames = 1000;
    int start = gettime();   // ticks antes de pintar

    int i, j;
    for (i = 0; i < frames; i++) {
        for (j = 0; j < SCREEN_BYTES / 2; j++) {
            screen_frame[j*2]   = 0x1E;
            screen_frame[j*2+1] = ' ';   // deja la pantalla limpia (azul)
        }
        int ret = write(10, screen_frame, SCREEN_BYTES);
        if (ret != SCREEN_BYTES) {
            char f[] = "FAIL (write)\n";
            write(1, f, strlen(f));
            return;
        }
    }

    int end = gettime();     // ticks despues de pintar
    int elapsed = end - start;
    if (elapsed <= 0) elapsed = 1;  // evitar division por cero

    /* usando 18 ticks/seg */
    int fps = (frames * TICKS_PER_SECOND) / elapsed;
    char fps_str[16];
    itoa(fps, fps_str);

    test17_fps = fps;
    test17_ok = (fps >= FPS_THRESHOLD);

    /* Imprimir resultados de pantalla al final para que no los borren los frame dumps */
    char header[] = "=== Resultado Test 17 ===\n";
    write(1, header, strlen(header));

    char prefix17[] = "TEST 17: ";
    write(1, prefix17, strlen(prefix17));
    write(1, fps_str, strlen(fps_str));
    if (test17_ok) {
        char ok17[] = " FPS OK\n";
        write(1, ok17, strlen(ok17));
    } else {
        char f17[] = " FPS FAIL\n";
        write(1, f17, strlen(f17));
    }
}

int __attribute__ ((__section__(".text.main")))
  main(void)
{
    char header[] = "\n=== Tests de Threads (Pilas Separadas) ===\n\n";
    write(1, header, strlen(header));
    
    test1_create_destroy();
    test2_shared_memory();
    test3_tls_errno();
    test4_parameters();
    test5_stack_growth();
    test6_multiple_threads();
    test7_write_from_thread_stack();
    test8_nested_threads();
    test9_fork_copies_stack();
    test10_sys_exit_kills_threads();
    
    char keyboard_header[] = "\n=== Tests de Keyboard Events ===\n\n";
    write(1, keyboard_header, strlen(keyboard_header));
    
    test11_keyboard_basic();
    test13_interrupt_2b_outside();
    test14_null_handler();
    test12_separate_aux_stack();
    test15_write_in_handler();

    char screen_header[] = "\n=== Tests de Pantalla ===\n\n";
    write(1, screen_header, strlen(screen_header));
    test16_write_screen();
    test17_screen_fps();
    
    char time_header[] = "\n=== Tests de WaitForTick ===\n\n";
    write(1, time_header, strlen(time_header));
    
    test18_waitfortick();
    test19_waitfortick_threads();

    char footer[] = "\n=== Tests completados ===\n";
    write(1, footer, strlen(footer));

    while(1) { }
}


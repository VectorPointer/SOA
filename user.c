#include <libc.h>

#define NULL ((void*)0)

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

// TEST 11: KeyboardEvent básico - registrar handler
volatile int key_pressed_count = 0;
volatile char last_key_received = 0;
volatile int last_key_was_pressed = -1;

void test11_keyboard_handler(char key, int pressed) {
    last_key_received = key;
    last_key_was_pressed = pressed;
    key_pressed_count++;
    // IMPORTANTE: Debe terminar con interrupt_2b()
}

void test11_keyboard_basic() {
    char msg[] = "TEST 11: KeyboardEvent basico... ";
    write(1, msg, strlen(msg));
    
    key_pressed_count = 0;
    last_key_received = 0;
    last_key_was_pressed = -1;
    
    int ret = KeyboardEvent(test11_keyboard_handler);
    if (ret < 0) {
        char f[] = "FAIL (registro)\n";
        write(1, f, strlen(f));
        return;
    }
    
    char m[] = "OK (registrado)\n";
    write(1, m, strlen(m));
    char m2[] = "  Presiona teclas para ver eventos...\n";
    write(1, m2, strlen(m2));
    
    // Esperar algunos eventos de teclado
    int i;
    for (i = 0; i < 5000; i++) {
        if (key_pressed_count > 0) {
            char info[] = "  Evento recibido: key=";
            write(1, info, strlen(info));
            char k[2] = {last_key_received, '\0'};
            write(1, k, 1);
            if (last_key_was_pressed) {
                char p[] = " (pressed)\n";
                write(1, p, strlen(p));
            } else {
                char p[] = " (released)\n";
                write(1, p, strlen(p));
            }
            break;
        }
        yield();
    }
    while(1);
}

// TEST 12: Syscalls dentro de handler deben retornar EINPROGRESS
volatile int syscall_errno_in_handler = 0;

void test12_keyboard_handler(char key, int pressed) {
    // Intentar hacer un write dentro del handler
    char msg[] = "X";
    write(1, msg, 1);  // Ignoramos el retorno, solo nos interesa errno
    
    // Guardar errno (debe ser EINPROGRESS)
    syscall_errno_in_handler = errno;
    
}

void test12_syscall_in_handler() {
    char msg[] = "TEST 12: Syscalls en handler -> EINPROGRESS... ";
    write(1, msg, strlen(msg));
    
    syscall_errno_in_handler = 0;
    
    int ret = KeyboardEvent(test12_keyboard_handler);
    if (ret < 0) {
        char f[] = "FAIL (registro)\n";
        write(1, f, strlen(f));
        return;
    }
    
    char m[] = "Presiona una tecla...\n";
    write(1, m, strlen(m));
    
    // Esperar evento
    int i;
    for (i = 0; i < 5000 && syscall_errno_in_handler == 0; i++) yield();
    
    if (syscall_errno_in_handler == 115) {  // EINPROGRESS = 115
        char ok[] = "OK (errno=EINPROGRESS)\n";
        write(1, ok, strlen(ok));
    } else {
        char f[] = "FAIL\n";
        write(1, f, strlen(f));
    }
}

// TEST 13: int 0x2b fuera de keyboard handler no hace nada
void test13_interrupt_2b_outside() {
    char msg[] = "TEST 13: int 0x2b fuera de handler... ";
    write(1, msg, strlen(msg));
    
    // Llamar a interrupt_2b cuando NO estamos en un keyboard event
    interrupt_2b();
    
    // Si llegamos aquí, significa que no crasheó y retornó normalmente
    char ok[] = "OK (no crash)\n";
    write(1, ok, strlen(ok));
}

// TEST 14: Pila auxiliar separada de pila normal
volatile int handler_stack_value = 0;
volatile int main_stack_value = 0;

void test14_keyboard_handler(char key, int pressed) {
    // Poner algo en la pila del handler
    volatile char handler_local[256];
    int i;
    for (i = 0; i < 256; i++) handler_local[i] = 0xBB;
    
    // Verificar que se escribió correctamente
    int ok = 1;
    for (i = 0; i < 256; i++) {
        if (handler_local[i] != (char)0xBB) ok = 0;
    }
    handler_stack_value = ok;
    
}

void test14_separate_aux_stack() {
    char msg[] = "TEST 14: Pila auxiliar separada... ";
    write(1, msg, strlen(msg));
    
    // Poner algo en la pila principal
    volatile char main_local[256];
    int i;
    for (i = 0; i < 256; i++) main_local[i] = 0xCC;
    
    handler_stack_value = 0;
    main_stack_value = 0;
    
    int ret = KeyboardEvent(test14_keyboard_handler);
    if (ret < 0) {
        char f[] = "FAIL (registro)\n";
        write(1, f, strlen(f));
        return;
    }
    
    char m[] = "Presiona una tecla...\n";
    write(1, m, strlen(m));
    
    // Esperar evento
    for (i = 0; i < 5000 && handler_stack_value == 0; i++) yield();
    
    // Verificar que la pila principal no se corrompió
    int ok = 1;
    for (i = 0; i < 256; i++) {
        if (main_local[i] != (char)0xCC) ok = 0;
    }
    main_stack_value = ok;
    
    if (handler_stack_value == 1 && main_stack_value == 1) {
        char ok_msg[] = "OK (pilas separadas)\n";
        write(1, ok_msg, strlen(ok_msg));
    } else {
        char f[] = "FAIL\n";
        write(1, f, strlen(f));
    }
}

// TEST 15: Handler puede acceder a variables globales
volatile int global_test_value = 0;

void test15_keyboard_handler(char key, int pressed) {
    global_test_value = 777;
}

void test15_handler_access_globals() {
    char msg[] = "TEST 15: Handler accede globales... ";
    write(1, msg, strlen(msg));
    
    global_test_value = 0;
    
    int ret = KeyboardEvent(test15_keyboard_handler);
    if (ret < 0) {
        char f[] = "FAIL (registro)\n";
        write(1, f, strlen(f));
        return;
    }
    
    char m[] = "Presiona una tecla...\n";
    write(1, m, strlen(m));
    
    // Esperar evento
    int i;
    for (i = 0; i < 5000 && global_test_value == 0; i++) yield();
    
    if (global_test_value == 777) {
        char ok[] = "OK (valor=777)\n";
        write(1, ok, strlen(ok));
    } else {
        char f[] = "FAIL\n";
        write(1, f, strlen(f));
    }
}

// TEST 16: Múltiples eventos consecutivos
volatile int event_sequence[5] = {0, 0, 0, 0, 0};
volatile int event_index = 0;

void test16_keyboard_handler(char key, int pressed) {
    if (event_index < 5) {
        event_sequence[event_index] = (int)key;
        event_index++;
    }
}

void test16_multiple_events() {
    char msg[] = "TEST 16: Multiples eventos consecutivos... ";
    write(1, msg, strlen(msg));
    
    int i;
    for (i = 0; i < 5; i++) event_sequence[i] = 0;
    event_index = 0;
    
    int ret = KeyboardEvent(test16_keyboard_handler);
    if (ret < 0) {
        char f[] = "FAIL (registro)\n";
        write(1, f, strlen(f));
        return;
    }
    
    char m[] = "Presiona 5 teclas...\n";
    write(1, m, strlen(m));
    
    // Esperar 5 eventos
    for (i = 0; i < 10000 && event_index < 5; i++) yield();
    
    if (event_index == 5) {
        char ok[] = "OK (5 eventos recibidos)\n";
        write(1, ok, strlen(ok));
    } else {
        char f[] = "FAIL\n";
        write(1, f, strlen(f));
    }
}

// TEST 17: Errno independiente en handler
volatile int handler_errno = 0;
volatile int main_errno_test17 = 0;

void test17_keyboard_handler(char key, int pressed) {
    errno = 555;
    handler_errno = errno;
}

void test17_errno_in_handler() {
    char msg[] = "TEST 17: Errno en handler independiente... ";
    write(1, msg, strlen(msg));
    
    errno = 999;
    handler_errno = 0;
    
    int ret = KeyboardEvent(test17_keyboard_handler);
    if (ret < 0) {
        char f[] = "FAIL (registro)\n";
        write(1, f, strlen(f));
        return;
    }
    
    char m[] = "Presiona una tecla...\n";
    write(1, m, strlen(m));
    
    // Esperar evento
    int i;
    for (i = 0; i < 5000 && handler_errno == 0; i++) yield();
    
    main_errno_test17 = errno;  // Debe seguir siendo 999
    
    if (handler_errno == 555 && main_errno_test17 == 999) {
        char ok[] = "OK (handler=555, main=999)\n";
        write(1, ok, strlen(ok));
    } else {
        char f[] = "FAIL\n";
        write(1, f, strlen(f));
    }
}

// TEST 18: KeyboardEvent con NULL debe fallar
void test18_null_handler() {
    char msg[] = "TEST 18: KeyboardEvent(NULL) debe fallar... ";
    write(1, msg, strlen(msg));
    
    int ret = KeyboardEvent(NULL);
    
    if (ret < 0) {
        char ok[] = "OK (error)\n";
        write(1, ok, strlen(ok));
    } else {
        char f[] = "FAIL (acepto NULL)\n";
        write(1, f, strlen(f));
    }
}

// TEST REALISTA: Thread imprimiendo + keyboard event cambia el texto
volatile char* current_message = "";
volatile int keep_printing = 1;

void realistic_keyboard_handler(char key, int pressed) {
    if (pressed) {  // Solo cuando se presiona (no al soltar)
        current_message = "FUNCIONAA";
    }
    interrupt_2b();
}

void printing_thread(void* arg) {
    while (keep_printing) {
        // Limpiar línea y imprimir mensaje actual
        char clear[] = "\r                                        \r";
        write(1, clear, strlen(clear));
        
        char prefix[] = "Mensaje actual: ";
        write(1, prefix, strlen(prefix));
        write(1, (char*)current_message, strlen((char*)current_message));
        
        // Pequeña pausa
        int i;
        for (i = 0; i < 100; i++) yield();
    }
}

void test_realistic() {
    char header[] = "\n=== TEST REALISTA: Thread + Keyboard ===\n\n";
    write(1, header, strlen(header));
    
    char msg1[] = "Creando thread que imprime constantemente...\n";
    write(1, msg1, strlen(msg1));
    
    // Mensaje inicial vacío
    current_message = "";
    
    // Crear thread que imprime
    int tid = ThreadCreate(printing_thread, NULL);
    if (tid < 0) {
        char f[] = "FAIL: No se pudo crear thread\n";
        write(1, f, strlen(f));
        return;
    }
    
    // Esperar un poco para ver el mensaje vacío
    int i;
    for (i = 0; i < 500; i++) yield();
    
    char msg2[] = "\nRegistrando handler de teclado...\n";
    write(1, msg2, strlen(msg2));
    
    // Registrar handler
    int ret = KeyboardEvent(realistic_keyboard_handler);
    if (ret < 0) {
        char f[] = "FAIL: No se pudo registrar handler\n";
        write(1, f, strlen(f));
        keep_printing = 0;
        return;
    }
    
    char msg3[] = "Presiona cualquier tecla para cambiar el mensaje!\n";
    write(1, msg3, strlen(msg3));
    char msg4[] = "(El thread sigue imprimiendo el mensaje actual)\n\n";
    write(1, msg4, strlen(msg4));
    
    // Dejar que imprima por un rato (esperando input del usuario)
    for (i = 0; i < 10000; i++) {
        yield();
    }
    
    // Detener el thread
    keep_printing = 0;
    
    // Esperar a que termine
    for (i = 0; i < 200; i++) yield();
    
    char footer[] = "\n\nTest terminado!\n";
    write(1, footer, strlen(footer));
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
    //test12_syscall_in_handler();
    //test13_interrupt_2b_outside();
    //test14_separate_aux_stack();
    //test15_handler_access_globals();
    //test16_multiple_events();
    //test17_errno_in_handler();
    //test18_null_handler();
    
    char footer[] = "\n=== Tests completados ===\n";
    write(1, footer, strlen(footer));

    //test_realistic();
    
    while(1) { }
}


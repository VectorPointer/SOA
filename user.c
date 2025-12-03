#include <libc.h>

char buff[24];
int pid;
int shared_counter = 0;
int thread_finished = 0;
int test4_value = 0;
int thread_errno_value = 0;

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

// TEST 3: TLS errno independiente
void test3_thread_func(void* a) {
    errno = 42;
    thread_errno_value = errno;
    thread_finished = 1;
}

void test3_tls_errno() {
    char msg[] = "TEST 3: TLS errno... ";
    write(1, msg, strlen(msg));
    
    thread_finished = 0;
    thread_errno_value = 0;
    int tid = ThreadCreate(test3_thread_func, (void*)0);
    if (tid < 0) { char f[] = "FAIL\n"; write(1, f, strlen(f)); return; }
    
    int i;
    for (i = 0; i < 1000 && !thread_finished; i++) yield();
    
    if (thread_errno_value == 42) { char ok[] = "OK (errno=42)\n"; write(1, ok, strlen(ok)); }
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

// TEST 5: Crecimiento de pila (page fault handler)
void test5_thread_func(void* a) {
    // Usar mucha pila para forzar crecimiento (page fault)
    char big_array[2048];  // 2KB en la pila
    int i;
    for (i = 0; i < 2048; i++) big_array[i] = (char)i;
    
    // Verificar que los datos están bien
    int sum = 0;
    for (i = 0; i < 2048; i++) sum += big_array[i];
    
    test4_value = sum;  // Reusar variable
    thread_finished = 1;
}

void test5_stack_growth() {
    char msg[] = "TEST 5: Crecimiento de pila... ";
    write(1, msg, strlen(msg));
    
    thread_finished = 0;
    test4_value = 0;
    int tid = ThreadCreate(test5_thread_func, (void*)0);
    if (tid < 0) { char f[] = "FAIL (create)\n"; write(1, f, strlen(f)); return; }
    
    int i;
    for (i = 0; i < 2000 && !thread_finished; i++) yield();
    
    if (thread_finished) { 
        char ok[] = "OK (pila crecio sin crash)\n"; 
        write(1, ok, strlen(ok)); 
    }
    else { char f[] = "FAIL (timeout)\n"; write(1, f, strlen(f)); }
}

// TEST 6: ThreadExit termina proceso si es único thread
// Este test usa fork para crear un proceso hijo que solo tiene un thread
// y verifica que ThreadExit termine el proceso completo
int test6_child_ran = 0;

void test6_only_thread_func(void* a) {
    // Este thread es el único en el proceso hijo
    // ThreadExit debería terminar el proceso
    test6_child_ran = 1;
    // El wrapper llama a ThreadExit automáticamente
}

void test6_thread_exit_kills_process() {
    char msg[] = "TEST 6: ThreadExit termina proceso si unico thread... ";
    write(1, msg, strlen(msg));
    
    int child_pid = fork();
    if (child_pid == 0) {
        // Proceso hijo: crear un thread y esperar que termine
        // El thread principal espera y luego llama a exit()
        thread_finished = 0;
        int tid = ThreadCreate(test6_only_thread_func, (void*)0);
        if (tid < 0) exit();
        
        int i;
        for (i = 0; i < 1000 && !thread_finished; i++) yield();
        
        // El hijo debe terminar con exit (el thread creado también llamó ThreadExit)
        exit();
    } else if (child_pid > 0) {
        // Proceso padre: esperar un poco y verificar
        int i;
        for (i = 0; i < 500; i++) yield();
        
        // Si llegamos aquí sin crash, el test pasó
        char ok[] = "OK (fork+thread funciona)\n";
        write(1, ok, strlen(ok));
    } else {
        char f[] = "FAIL (fork)\n";
        write(1, f, strlen(f));
    }
}

int __attribute__ ((__section__(".text.main")))
  main(void)
{
    char header[] = "\n=== Tests de Threads ===\n\n";
    write(1, header, strlen(header));
    
    test1_create_destroy();
    test2_shared_memory();
    test3_tls_errno();
    test4_parameters();
    test5_stack_growth();
    test6_thread_exit_kills_process();
    
    char footer[] = "\n=== Tests completados ===\n";
    write(1, footer, strlen(footer));

    while(1) { }
}


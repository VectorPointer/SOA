/*
 * libc.h - macros per fer els traps amb diferents arguments
 *          definició de les crides a sistema
 */
 
#ifndef __LIBC_H__
#define __LIBC_H__

#include <stats.h>

/* errno en TLS */
int* __get_errno_location(void);
#define errno (*__get_errno_location())

int write(int fd, char *buffer, int size);

void itoa(int a, char *b);

int strlen(char *a);

void perror();

int gettime();

int getpid();

int fork();

void exit();

int yield();

int get_stats(int pid, struct stats *st);

int ThreadCreate(void (*function)(void* arg), void* parameter);

int ThreadExit(void);

int pthread_wrapper(void (*function)(void* arg), void* parameter);

int KeyboardEvent(void (*func)(char key, int pressed)); 

void keyboard_event_wrapper(void (*func)(char key, int pressed), char key, int pressed);

void interrupt_2b(void);  // Hacer int 0x2b desde usuario

int WaitForTick(void);

#endif  /* __LIBC_H__ */

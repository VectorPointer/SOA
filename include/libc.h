/*
 * libc.h - macros per fer els traps amb diferents arguments
 *          definició de les crides a sistema
 */
 
#ifndef __LIBC_H__
#define __LIBC_H__

#include <stats.h>

/* errno en TLS - usar get_errno() y set_errno() */
int get_errno();
void set_errno(int val);

int write(int fd, char *buffer, int size);

void itoa(int a, char *b);

int strlen(char *a);

void perror();

int getpid();

int fork();

void exit();

int yield();

int get_stats(int pid, struct stats *st);

int ThreadCreate(void (*function)(void* arg), void* parameter);

int ThreadExit(void);

int pthread_wrapper(void (*function)(void* arg), void* parameter);

#endif  /* __LIBC_H__ */

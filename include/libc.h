/*
 * libc.h - macros per fer els traps amb diferents arguments
 *          definició de les crides a sistema
 */
 
#ifndef __LIBC_H__
#define __LIBC_H__

#include <stats.h>
#include <errno.h>
#include <types.h>

int write(int fd, char *buffer, int size);

int gettime();

void perror(void);

void itoa(int a, char *b);

int strlen(char *a);

int getpid();

int fork();

void exit();

void block(void);

int unblock(int PID);

#endif  /* __LIBC_H__ */

#include <libc.h>

char buff[24];

int pid;

int __attribute__ ((__section__(".text.main")))
  main(void)
{
    /* Next line, tries to move value 0 to CR3 register. This register is a privileged one, and so it will raise an exception */
     /* __asm__ __volatile__ ("mov %0, %%cr3"::"r" (0) ); */

	/*
	char* buff = "esto parece que funciona correctamente\n";
	write(1, buff, strlen(buff));
	*/
	//perror();
/*
	char* p = 0;
	*p = 'x';
  */  
	/*
	char a[64];
	itoa(getpid(), a);
	write(1, "Getpid: ", 8);
	write(1, a, strlen(a));
	int pid = fork();
	write(1, "\nFork pid:", 10);
	itoa(pid, a);
	write(1, a, strlen(a));
	write(1, "\n", 1);
	pid = fork();
	write(1, "\nFork2 pid:", 11);
	itoa(pid, a);
	write(1, a, strlen(a));
	write(1, "\n", 1);
	if (pid == 0) {
		itoa(getpid(), a);
		write(1, "Getpid: ", 8);
		write(1, a, strlen(a));
	}
	*/
	// ESTO PETA
	
	char a[64];
	int pid = 2;//fork();
	write(1, "\nFork pid:", 10);
	itoa(pid, a);
	write(1, a, strlen(a));
	if (pid == 0) {
		write(1, "HOLA", 4);
//		block();
	}
	else {
		write(1, "ALGO", 4);
	}
		exit();
	
  while(1) { 
		  /*
	int time = gettime();
	char* str = "";
	itoa(time, str);
	write(1, str, strlen(str));
	write(1, "\n", 1);
	*/
  }
}

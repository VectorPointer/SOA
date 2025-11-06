#include <libc.h>

char buff[24];

int pid;

int __attribute__ ((__section__(".text.main")))
  main(void)
{
    /* Next line, tries to move value 0 to CR3 register. This register is a privileged one, and so it will raise an exception */
     /* __asm__ __volatile__ ("mov %0, %%cr3"::"r" (0) ); */

	char* buff = "esto parece que funciona correctamente\n";
	write(1, buff, strlen(buff));
	perror();
/*
	char* p = 0;
	*p = 'x';
  */  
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

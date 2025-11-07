/*
 * sys.c - Syscalls implementation
 */
#include <devices.h>

#include <utils.h>

#include <io.h>

#include <mm.h>

#include <mm_address.h>

#include <sched.h>

#define LECTURA 0
#define ESCRIPTURA 1

extern int zeos_ticks;

int check_fd(int fd, int permissions)
{
  if (fd!=1) return -9; /*EBADF*/
  if (permissions!=ESCRIPTURA) return -13; /*EACCES*/
  return 0;
}

int sys_ni_syscall()
{
	return -38; /*ENOSYS*/
}

int sys_getpid()
{
	return current()->PID;
}

int sys_fork()
{
  int PID=-1;

  // creates the child process
  
  return PID;
}

void sys_exit()
{  
	// Free data estructure and resources
	struct task_struct* extied = current();
	page_entry_table* exitedPT = getPT(exited);
	for(int i = 0; i < NUM_PAG_DATA; i++) {
		int frame_act = get_frame(exited, i + PAG_LOG_INIT_DATA);
		free_frame(frame_act);
		del_ss_pag(frame_act, i + PAG_LOG_INIT_DATA)
	}

	// Use scheduler to select a new process to be executed and make a context switch
}

/*
fd: file descriptor. In this delivery it must always be 1.
buffer: pointer to the bytes.
size: number of bytes.
return ’ Negative number in case of error (specifying the kind of error) and
the number of bytes written if OK.
*/
int sys_write(int fd, char* buffer, int size) {
	int fd_code = check_fd(fd, ESCRIPTURA);
	if (fd_code < 0) return fd_code;
	if (buffer == NULL) return -19; //-EFAULT
	if (size < 0) return -22; // -EINVAl
	if (size == 0) return 0;
	if (!access_ok(VERIFY_READ, buffer, size)) return -19; //-EFAULT
	char buff[256]; 
	int res = 0;
	while (size > 0) {
		int real_size = (256 < size)? 256 : size; // min(size, 256)
		copy_from_user(buffer, buff, real_size);
		res += sys_write_console(buff, real_size);
		buffer += real_size;
		size -= real_size;
	}
	return res;
}

int sys_gettime() { return zeos_ticks; }

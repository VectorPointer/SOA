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
extern struct list_head freequeue;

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

	// Eliminar de la freequeue el primer elemento para usarlo en el idle
	if (list_empty(&freequeue)) return -1;
	struct list_head * e = list_first(&freequeue);
	list_del(e);

	struct task_struct* ts_child = list_head_to_task_struct(e); 
	copy_data(current(), ts_child, PAGE_SIZE);
	allocate_DIR(ts_child);
	int frame = alloc_frame();
	if (frame < 0) return frame;
	// puede q falte algo
	page_table_entry* pt_child = get_PT(ts_child);
	page_table_entry* pt_current = get_PT(current());
	copy_data(pt_current, pt_child, NUM_PAG_KERNEL*sizeof(long int));	

	
	return PID;
}

void sys_exit()
{  
	// Free data estructure and resources
	/*
	struct task_struct* exited = current();
	//page_table_entry* exitedPT = get_PT(exited);
	for(int i = 0; i < NUM_PAG_DATA; i++) {
	int frame_act = get_frame(exited, i + PAG_LOG_INIT_DATA);
	free_frame(frame_act);
	del_ss_pag(frame_act, i + PAG_LOG_INIT_DATA);
	}

	// Use scheduler to select a new process to be executed and make a context switch
	*/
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

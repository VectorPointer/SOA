/*
 * sys.c - Syscalls implementation
 */
#include <devices.h>

#include <utils.h>

#include <io.h>

#include <mm.h>

#include <mm_address.h>

#include <sched.h>

#include <errno.h>

#define LECTURA 0
#define ESCRIPTURA 1

extern int zeos_ticks;
extern struct list_head freequeue;
extern struct list_head readyqueue;
extern struct list_head blocked;

extern struct task_struct *idle_task;
extern int next_pid;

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

int ret_from_fork();

int sys_fork()
{
	char* buff = "fork ejecutandose...";
	printk(buff);
	if (list_empty(&freequeue)) return -ENOMEM;
	struct list_head * e = list_first(&freequeue);
	list_del(e);

	struct task_struct* ts_child = list_head_to_task_struct(e); 
	union task_union* child = (union task_union*) ts_child;
	copy_data(current(), ts_child, PAGE_SIZE);
	allocate_DIR(ts_child);

	page_table_entry* pt_child = get_PT(ts_child);
	page_table_entry* pt_current = get_PT(current());
	
	// Reservar memoria al hijo
	int npages[NUM_PAG_DATA];
	for (int i = 0; i < NUM_PAG_DATA; ++i) {
		int frame = alloc_frame();
		if (frame < 0) {
			// Deshacer alocation
			for (int j = 0; j < i; ++j) free_frame(npages[j]);
			// Volver a ponerlo en la freequeue;
			list_add_tail(&ts_child->list, &freequeue);
			return -EAGAIN;
		}
		npages[i] = frame;
	}

	// Kernel
	for (int i = 0; i < NUM_PAG_KERNEL; ++i) 
		set_ss_pag(pt_child, i, get_frame(pt_current, i));

	// Code
	for (int i = 0; i < NUM_PAG_CODE; ++i) 
		set_ss_pag(pt_child, PAG_LOG_INIT_CODE + i, get_frame(pt_current, PAG_LOG_INIT_CODE + i));
	
	// User data + stack
	for (int i = 0; i < NUM_PAG_DATA; ++i) 
		set_ss_pag(pt_child, PAG_LOG_INIT_DATA + i, npages[i]); 

	for (int i = NUM_PAG_KERNEL + NUM_PAG_CODE; i < NUM_PAG_CODE + NUM_PAG_KERNEL + NUM_PAG_DATA; ++i) {
		set_ss_pag(pt_current, NUM_PAG_DATA + i, get_frame(pt_child, i));
		copy_data((void *) (i << 12), (void *) ((NUM_PAG_DATA + i) << 12), PAGE_SIZE);
		del_ss_pag(pt_current, NUM_PAG_DATA + i);
	}

	set_cr3(get_DIR(current()));
	ts_child->PID = next_pid++;
	ts_child->state=ST_READY;
	//list_add_tail(&ts_child->list, &readyqueue);

	// Emulamos el contenido que espera una llamada al task switch para que se pueda ejecutar */
	// fake ebp
	// ret
	// @HANDLER
	// CTX SW
	// CTX HW
	// ------
	// CTX HW (5 regs) + CTX SW (11 regs) + @handler = 17 espacios de la pila = 0x11*/
	int idx = 0x11 + 1;
	((unsigned long *)KERNEL_ESP(child))[-(idx + 1)] = (unsigned long) 0; // Fake EBP
	((unsigned long *)KERNEL_ESP(child))[-idx] = (unsigned long)&ret_from_fork; // @ret
	ts_child->k_esp = &((unsigned long *)KERNEL_ESP(child))[-(idx + 1)];

	list_add_tail(&ts_child->list, &readyqueue);
	return ts_child->PID;
}

void sys_exit()
{  
	// Free data estructure and resources
	struct task_struct* exited = current();
	page_table_entry* exited_pt = get_PT(exited);

	struct  list_head *current_childs = list_first(&exited->childs);

	if (exited->PID == 1) {
		printk("\nInvalid task\n");
		return;
	}

	if (current_childs != NULL) {
		list_for_each(current_childs, &exited->childs)
		{
			list_add_tail(current_childs, &idle_task->childs);  
			struct task_struct *child_pcb = list_head_to_task_struct(current_childs); 
			child_pcb->parent = idle_task;
			list_del(current_childs);
		}
	}

	for(int i = 0; i < NUM_PAG_DATA; i++) {
		free_frame(get_frame(exited_pt, i + PAG_LOG_INIT_DATA));
		del_ss_pag(exited_pt, i + PAG_LOG_INIT_DATA);
	}

	exited->PID = -1;
	exited->dir_pages_baseAddr = NULL;
	update_process_state_rr(exited, &freequeue);
	sched_next_rr();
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

void sys_block(void)
{
	struct task_struct *current_pcb = current();
	int pending_unblocks;

	pending_unblocks = current_pcb->pending_unblocks;

	if (pending_unblocks == 0) {
		current_pcb->state = ST_BLOCKED;
		list_add_tail(&current_pcb->list, &blocked);
		schedule();
	}
	else current_pcb->pending_unblocks -= 1;
}

int sys_unblock(int PID) {
	struct task_struct *unblocked_pcb;
	struct list_head *unblocked_list;

	list_for_each(unblocked_list, &current()->childs)
	{
		unblocked_pcb = list_head_to_task_struct(unblocked_list);
		if (unblocked_pcb->PID == PID) {
			if (unblocked_pcb->state == ST_BLOCKED) {
				unblocked_pcb->state = ST_READY;  // Change the state to ready
				// unblocked_pcb->pending_unblocks = 0; // Reset pending unblocks
				list_del(unblocked_list); // Remove from the blocked queue
				list_add_tail(unblocked_list, &readyqueue); // Add to the ready queue
				return 0;
			}
			// If the process is not blocked, return an error
			else {
				current()->pending_unblocks += 1; 
				return 0; // Process not found
			}
		}
	}
	return -ECHILD; // Child not found
}

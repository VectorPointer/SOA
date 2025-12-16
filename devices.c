#include <io.h>
#include <types.h>
#include <utils.h>
#include <list.h>

// Queue for blocked processes in I/O 
struct list_head blocked;

int sys_write_console(char *buffer,int size)
{
  int i;
  
  for (i=0; i<size; i++)
    printc(buffer[i]);
  
  return size;
}

#define SCREEN_COLUMNS 80
#define SCREEN_ROWS    25
#define SCREEN_BYTES   (SCREEN_COLUMNS * SCREEN_ROWS * 2)

/* Copies a full or partial frame directly into the VGA text buffer. */
int sys_write_screen(char *buffer,int size)
{
  if (size <= 0) return 0;

  /* Truncate so we never write past the screen memory. */
  int bytes = (size > SCREEN_BYTES) ? SCREEN_BYTES : size;
  /* Ensure we only process complete (color,char) pairs */
  bytes &= ~1;

  /* Use static storage to avoid overflowing the 1KB kernel stack */
  static char local[SCREEN_BYTES];
  copy_from_user(buffer, local, bytes);

  Word *screen = (Word *)0xb8000;
  int cells = bytes / 2;
  int i;
  for (i = 0; i < cells; i++) {
    Byte color = (Byte)local[i*2];
    Byte ch    = (Byte)local[i*2 + 1];
    screen[i] = (Word)(ch | (color << 8));
  }
  return bytes;
}

/*
 * libc.c 
 */

#include <libc.h>

int errno;

void itoa(int a, char *b)
{
  int i, i1;
  char c;
  
  if (a==0) { b[0]='0'; b[1]=0; return ;}
  
  i=0;
  while (a>0)
  {
    b[i]=(a%10)+'0';
    a=a/10;
    i++;
  }
  
  for (i1=0; i1<i/2; i1++)
  {
    c=b[i1];
    b[i1]=b[i-i1-1];
    b[i-i1-1]=c;
  }
  b[i]=0;
}

int strlen(char *a)
{
  int i;
  
  i=0;
  
  while (a[i]!=0) i++;
  
  return i;
}

void perror(void)
{
    char* msg;
    switch (errno) {
        case 0:             msg = "No error"; break;
        case EPERM:         msg = "Operation not permitted"; break;
        case ENOENT:        msg = "No such file or directory"; break;
        case ESRCH:         msg = "No such process"; break;
        case EINTR:         msg = "Interrupted system call"; break;
        case EIO:           msg = "Input/output error"; break;
        case ENXIO:         msg = "No such device or address"; break;
        case E2BIG:         msg = "Argument list too long"; break;
        case ENOEXEC:       msg = "Exec format error"; break;
        case EBADF:         msg = "Bad file descriptor"; break;
        case ECHILD:        msg = "No child processes"; break;
        case EAGAIN:        msg = "Resource temporarily unavailable"; break;
        case ENOMEM:        msg = "Out of memory"; break;
        case EACCES:        msg = "Permission denied"; break;
        case EFAULT:        msg = "Bad address"; break;
        case ENOSYS:        msg = "Function not implemented"; break;
        case EBUSY:         msg = "Resource busy"; break;
        case EEXIST:        msg = "File exists"; break;
        case EXDEV:         msg = "Cross-device link"; break;
        case ENODEV:        msg = "No such device"; break;
        case ENOTDIR:       msg = "Not a directory"; break;
        case EISDIR:        msg = "Is a directory"; break;
        case EINVAL:        msg = "Invalid argument"; break;
        case ENFILE:        msg = "Too many open files in system"; break;
        case EMFILE:        msg = "Too many open files"; break;
        case ENOTTY:        msg = "Inappropriate I/O control operation"; break;
        case EFBIG:         msg = "File too large"; break;
        case ENOSPC:        msg = "No space left on device"; break;
        case ESPIPE:        msg = "Illegal seek"; break;
        case EROFS:         msg = "Read-only file system"; break;
        case EMLINK:        msg = "Too many links"; break;
        case EPIPE:         msg = "Broken pipe"; break;
        case EDOM:          msg = "Domain error"; break;
        case ERANGE:        msg = "Result too large or too small"; break;
        case EDEADLK:       msg = "Resource deadlock avoided"; break;
        case ENAMETOOLONG:  msg = "Filename too long"; break;
        case ENOLCK:        msg = "No locks available"; break;
        case ENOTEMPTY:     msg = "Directory not empty"; break;
        case EILSEQ:        msg = "Illegal byte sequence"; break;
        default:            msg = "Unknown error"; break;
    }

    write(1, "ERROR: ", 7);
    write(1, msg, strlen(msg));
    write(1, "\n", 1);
}

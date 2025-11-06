/* errno.h - Definiciones de códigos de error para ZeOS */
#ifndef _ERRNO_H_
#define _ERRNO_H_

/* Errores comunes */
#define EPERM       1   /* Operation not permitted */
#define ENOENT      2   /* No such file or directory */
#define ESRCH       3   /* No such process */
#define EINTR       4   /* Interrupted system call */
#define EIO         5   /* Input/output error */
#define ENXIO       6   /* No such device or address */
#define E2BIG       7   /* Argument list too long */
#define ENOEXEC     8   /* Exec format error */
#define EBADF       9   /* Bad file descriptor */
#define ECHILD     10   /* No child processes */
#define EAGAIN     11   /* Resource temporarily unavailable */
#define ENOMEM     12   /* Out of memory */
#define EACCES     13   /* Permission denied */
#define EFAULT     14   /* Bad address */
#define ENOSYS     15   /* Function not implemented */

/* Errores de archivo y dispositivo */
#define EBUSY      16   /* Resource busy */
#define EEXIST     17   /* File exists */
#define EXDEV      18   /* Cross-device link */
#define ENODEV     19   /* No such device */
#define ENOTDIR    20   /* Not a directory */
#define EISDIR     21   /* Is a directory */
#define EINVAL     22   /* Invalid argument */
#define ENFILE     23   /* Too many open files in system */
#define EMFILE     24   /* Too many open files */
#define ENOTTY     25   /* Inappropriate I/O control operation */
#define EFBIG      27   /* File too large */
#define ENOSPC     28   /* No space left on device */
#define ESPIPE     29   /* Illegal seek */
#define EROFS      30   /* Read-only file system */
#define EMLINK     31   /* Too many links */
#define EPIPE      32   /* Broken pipe */

/* Errores de matemáticas */
#define EDOM       33   /* Domain error */
#define ERANGE     34   /* Result too large or too small */

/* Otros */
#define EDEADLK    36   /* Resource deadlock avoided */
#define ENAMETOOLONG 38 /* Filename too long */
#define ENOLCK     39   /* No locks available */
#define EILSEQ     42   /* Illegal byte sequence */
#define ENOTEMPTY  41   /* Directory not empty */

#endif /* _ERRNO_H_ */


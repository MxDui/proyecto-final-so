#define _POSIX_C_SOURCE 200809L

#include "core/procfs.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

#define INITIAL_BUF_CAP     4096U
#define MAX_PROC_FILE_BYTES (4U * 1024U * 1024U)

/*
 * @brief  Duplica la capacidad del arreglo dinámico hasta MAX_PROC_FILE_BYTES.
 * @param  buf  puntero al arreglo actual (se actualiza si crece).
 * @param  cap  capacidad actual en bytes (se actualiza si crece).
 * @return 0 si logró crecer, -1 si alcanzó el límite o falló realloc().
 */
static int grow_buffer(char **buf, size_t *cap) {
    if (*cap >= MAX_PROC_FILE_BYTES) {
        errno = EFBIG;
        return -1;
    }

    size_t new_cap = *cap * 2U;
    if (new_cap > MAX_PROC_FILE_BYTES) {
        new_cap = MAX_PROC_FILE_BYTES;
    }

    char *tmp = realloc(*buf, new_cap);
    if (!tmp) {
        return -1;
    }
    *buf = tmp;
    *cap = new_cap;
    return 0;
}

/*
 * @brief  Lee el archivo completo duplicando el tamaño reservado conforme hace
 *         falta, ya que en /proc no reportan su tamaño real antes de leerlos.
 * @param  path     ruta del archivo a leer.
 * @param  out_len  si no es NULL, guarda los bytes leídos.
 * @return Cadena terminada en '\0' (liberar con free()), o NULL si falla.
 */
char *procfs_read(const char *path, size_t *out_len) {
    if (!path) {
        errno = EINVAL;
        return NULL;
    }

    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return NULL;
    }

    size_t cap = INITIAL_BUF_CAP;
    size_t len = 0;
    char *buf = malloc(cap);
    if (!buf) {
        int saved_errno = errno;
        close(fd);
        errno = saved_errno;
        return NULL;
    }

    for (;;) {
        if (len + 1 >= cap && grow_buffer(&buf, &cap) != 0) {
            int saved_errno = errno;
            free(buf);
            close(fd);
            errno = saved_errno;
            return NULL;
        }

        ssize_t n = read(fd, buf + len, cap - len - 1U);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            int saved_errno = errno;
            free(buf);
            close(fd);
            errno = saved_errno;
            return NULL;
        }
        if (n == 0) {
            break;
        }
        len += (size_t)n;
    }

    close(fd);
    buf[len] = '\0';

    if (out_len) {
        *out_len = len;
    }
    return buf;
}

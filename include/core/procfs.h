#ifndef CORE_PROCFS_H
#define CORE_PROCFS_H

#include <stddef.h>

/*
 * @brief  Lee un archivo completo (como los de /proc) con open, read y close.
 * @param  path     ruta del archivo a leer.
 * @param  out_len  si no es NULL, guarda los bytes leídos.
 * @return Cadena terminada en '\0' (liberar con free()), o NULL si falla.
 */
char *procfs_read(const char *path, size_t *out_len);

#endif

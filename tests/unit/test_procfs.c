#define _POSIX_C_SOURCE 200809L

#include "core/procfs.h"
#include "test.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/*
 * @brief  Crea un archivo temporal de nbytes bytes, lo lee con procfs_read() y
 *         verifica que el contenido, la longitud y el '\0' final coincidan.
 * @param  nbytes  tamaño del archivo temporal en bytes.
 * @return 0 si coincide todo, 1 si falla.
 */
static int verify_exact_read_size(size_t nbytes) {
    char tmpl[] = "/tmp/monigen_procfs_XXXXXX";
    int fd = mkstemp(tmpl);
    ASSERT_TRUE(fd >= 0);

    char *expected = malloc(nbytes + 1U);
    if (!expected) {
        close(fd);
        unlink(tmpl);
        return 1;
    }

    for (size_t i = 0; i < nbytes; i++) {
        expected[i] = (char)('A' + (i % 26U));
    }
    expected[nbytes] = '\0';

    size_t written = 0;
    while (written < nbytes) {
        ssize_t n = write(fd, expected + written, nbytes - written);
        if (n <= 0) {
            free(expected);
            close(fd);
            unlink(tmpl);
            return 1;
        }
        written += (size_t)n;
    }
    close(fd);

    size_t got_len = 999999U;
    char *actual = procfs_read(tmpl, &got_len);
    unlink(tmpl);

    int failed = 0;
    if (!actual || got_len != nbytes || actual[nbytes] != '\0' ||
        memcmp(actual, expected, nbytes) != 0) {
        fprintf(stderr, "FALLO [%s:%d]: lectura inexacta para %zu bytes (got %zu)\n",
                __FILE__, __LINE__, nbytes, got_len);
        failed = 1;
    }

    free(actual);
    free(expected);
    return failed;
}

/*
 * @brief  Comprueba que NULL deje EINVAL y una ruta inexistente deje ENOENT.
 * @return 0 si pasa, 1 si falla.
 */
static int test_error_invariants(void) {
    errno = 0;
    ASSERT_TRUE(procfs_read(NULL, NULL) == NULL);
    ASSERT_TRUE(errno == EINVAL);

    errno = 0;
    ASSERT_TRUE(procfs_read("/proc/archivo_inexistente_monigen", NULL) == NULL);
    ASSERT_TRUE(errno == ENOENT);
    return 0;
}

/*
 * @brief  Prueba archivos vacíos, alrededor de 4096 bytes y archivos más
 *         grandes.
 * @return 0 si pasa, 1 si falla.
 */
static int test_buffer_growth_boundaries(void) {
    const size_t sizes[] = {0U, 1U, 4095U, 4096U, 4097U, 10000U};
    size_t count = sizeof(sizes) / sizeof(sizes[0]);
    for (size_t i = 0; i < count; i++) {
        if (verify_exact_read_size(sizes[i]) != 0) {
            return 1;
        }
    }
    return 0;
}

/*
 * @brief  Comprueba que /proc/stat y /proc/meminfo reales se lean completos.
 * @return 0 si pasa, 1 si falla.
 */
static int test_live_procfs_completeness(void) {
    size_t stat_len = 0;
    char *stat_buf = procfs_read("/proc/stat", &stat_len);
    ASSERT_TRUE(stat_buf != NULL);
    ASSERT_TRUE(stat_len > 0);
    ASSERT_TRUE(strlen(stat_buf) == stat_len);
    ASSERT_TRUE(strncmp(stat_buf, "cpu", 3) == 0);
    ASSERT_TRUE(strstr(stat_buf, "btime ") != NULL);
    ASSERT_TRUE(strstr(stat_buf, "processes ") != NULL);
    free(stat_buf);

    size_t mem_len = 0;
    char *mem_buf = procfs_read("/proc/meminfo", &mem_len);
    ASSERT_TRUE(mem_buf != NULL);
    ASSERT_TRUE(mem_len > 0);
    ASSERT_TRUE(strlen(mem_buf) == mem_len);
    ASSERT_TRUE(strstr(mem_buf, "MemTotal:") != NULL);
    ASSERT_TRUE(strstr(mem_buf, "SwapTotal:") != NULL);
    free(mem_buf);
    return 0;
}

/*
 * @brief  Corre las pruebas de core/procfs.
 * @return Número de fallos (0 si todas pasan).
 */
int test_procfs(void) {
    int failures = 0;
    failures += test_error_invariants();
    failures += test_buffer_growth_boundaries();
    failures += test_live_procfs_completeness();
    return failures;
}

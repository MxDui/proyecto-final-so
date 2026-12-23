#ifndef TESTS_TEST_H
#define TESTS_TEST_H

#include <math.h>
#include <stdio.h>

#define ASSERT_TRUE(cond)                                                          \
    do {                                                                           \
        if (!(cond)) {                                                             \
            fprintf(stderr, "FALLO [%s:%d]: %s\n", __FILE__, __LINE__, #cond);     \
            return 1;                                                              \
        }                                                                          \
    } while (0)

#define ASSERT_NEAR(actual, expected, eps)                                         \
    do {                                                                           \
        double _a = (actual);                                                      \
        double _e = (expected);                                                    \
        if (fabs(_a - _e) > (eps)) {                                               \
            fprintf(stderr, "FALLO [%s:%d]: %.4f != %.4f (tol %.4f)\n",            \
                    __FILE__, __LINE__, _a, _e, (eps));                            \
            return 1;                                                              \
        }                                                                          \
    } while (0)

/*
 * @brief  Corre las pruebas del módulo core/procfs.
 * @return Número de fallos (0 si todas pasan).
 */
int test_procfs(void);

/*
 * @brief  Corre las pruebas del módulo metrics/cpu.
 * @return Número de fallos (0 si todas pasan).
 */
int test_cpu(void);

/*
 * @brief  Prueba en vivo de metrics/cpu leyendo /proc/stat con carga real.
 * @return 0 si pasa, 1 si falla.
 */
int test_cpu_live_workload(void);

/*
 * @brief  Corre las pruebas del módulo metrics/mem.
 * @return Número de fallos (0 si todas pasan).
 */
int test_mem(void);

/*
 * @brief  Corre las pruebas de integración de línea de comandos y salida.
 * @return Número de fallos (0 si todas pasan).
 */
int test_integration_cli(void);

/*
 * @brief  Corre las pruebas de integración en terminal interactiva (q, Q,
 *         Ctrl+C y SIGTERM).
 * @return Número de fallos (0 si todas pasan).
 */
int test_integration_pty(void);

#endif

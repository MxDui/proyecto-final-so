#include "test.h"

#include <stdio.h>
#include <stdlib.h>

/*
 * @brief  Corre las pruebas de un módulo e imprime si pasó o cuántos fallos
 *         tuvo.
 * @param  name  nombre del módulo.
 * @param  fn    función de pruebas del módulo.
 * @return Número de fallos reportados.
 */
static int run_suite(const char *name, int (*fn)(void)) {
    int fails = fn();
    if (fails == 0) {
        printf("  [OK]    %s\n", name);
    } else {
        fprintf(stderr, "  [ERROR] %s (%d fallo(s))\n", name, fails);
    }
    return fails;
}

/*
 * @brief  Corre todas las pruebas del proyecto.
 * @return EXIT_SUCCESS si todas pasan, EXIT_FAILURE si alguna falla.
 */
int main(void) {
    int total_failures = 0;

    printf("Pruebas unitarias y de módulo (tests/unit/):\n");
    total_failures += run_suite("unit/procfs", test_procfs);
    total_failures += run_suite("unit/cpu", test_cpu);
    total_failures += run_suite("unit/mem", test_mem);

    printf("Pruebas de integración (tests/integration/):\n");
    total_failures += run_suite("integration/cli", test_integration_cli);
    total_failures += run_suite("integration/pty", test_integration_pty);

    if (total_failures == 0) {
        printf("OK: todas las pruebas pasaron (5/5).\n");
        return EXIT_SUCCESS;
    }

    fprintf(stderr, "ERROR: %d fallo(s) en total.\n", total_failures);
    return EXIT_FAILURE;
}

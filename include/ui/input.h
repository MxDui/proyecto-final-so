#ifndef UI_INPUT_H
#define UI_INPUT_H

#include <signal.h>

/*
 * @brief  Activa lectura inmediata de teclas sin eco si stdin es una terminal.
 * @return No retorna valor.
 */
void input_init(void);

/*
 * @brief  Restaura la configuración original de la terminal si fue modificada.
 * @return No retorna valor.
 */
void input_cleanup(void);

/*
 * @brief  Espera ms milisegundos vigilando si el usuario presiona 'q' o si se
 *         activa la bandera stop por señal.
 * @param  ms    tiempo de espera en milisegundos.
 * @param  stop  bandera de terminación modificada por señales.
 * @return 1 si se pidió salir (tecla 'q'/'Q' o *stop activo), 0 si pasó ms.
 */
int input_wait_ms(int ms, const volatile sig_atomic_t *stop);

#endif

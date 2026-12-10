/*
 * Lógica de comandos del LED, independiente del hardware.
 *
 * Este módulo no usa GPIO ni UART: recibe caracteres y devuelve eventos,
 * y aplica los comandos a través de un callback. Así se puede probar con
 * ztest en native_sim sin la tarjeta.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef LED_CMD_H_
#define LED_CMD_H_

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Longitud máxima de una línea de comando (incluye el '\0'). */
#define LINE_EDITOR_MAX_LEN 16

/** Comandos reconocidos. */
enum led_cmd {
	LED_CMD_NONE,    /**< Línea vacía o solo espacios. */
	LED_CMD_ON,      /**< "ON" (sin distinguir mayúsculas). */
	LED_CMD_OFF,     /**< "OFF" (sin distinguir mayúsculas). */
	LED_CMD_UNKNOWN, /**< Cualquier otro texto. */
};

/** Resultado de alimentar un carácter al editor de línea. */
enum line_event {
	LINE_EVENT_NONE,  /**< Carácter ignorado (no imprimible, buffer lleno, etc.). */
	LINE_EVENT_ECHO,  /**< Carácter agregado: hay que hacer eco. */
	LINE_EVENT_ERASE, /**< Backspace aplicado: hay que borrar un carácter en pantalla. */
	LINE_EVENT_READY, /**< Enter con línea no vacía: la línea está lista. */
};

/** Editor de línea mínimo (eco, backspace, Enter). */
struct line_editor {
	char buf[LINE_EDITOR_MAX_LEN];
	size_t len;
};

/** Función que enciende (1) o apaga (0) el LED. */
typedef void (*led_set_fn)(int value);

void line_editor_init(struct line_editor *ed);

/**
 * Procesa un carácter recibido.
 *
 * Con LINE_EVENT_READY la línea queda terminada en '\0' en @c ed->buf;
 * el llamador debe procesarla y después llamar a line_editor_init().
 */
enum line_event line_editor_feed(struct line_editor *ed, char c);

/** Interpreta una línea (ignora espacios al inicio y al final). */
enum led_cmd led_cmd_parse(const char *line);

/**
 * Interpreta la línea y, si es ON u OFF, llama a @p set_led.
 *
 * @return El comando reconocido.
 */
enum led_cmd led_cmd_execute(const char *line, led_set_fn set_led);

#ifdef __cplusplus
}
#endif

#endif /* LED_CMD_H_ */

/*
 * Lógica de comandos del LED, independiente del hardware.
 *
 * Este módulo no usa GPIO ni UART: recibe caracteres y devuelve eventos,
 * interpreta líneas de comando y las aplica sobre el estado lógico del LED
 * (struct rgb_led). Así se puede probar con ztest en native_sim sin la tarjeta.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef LED_CMD_H_
#define LED_CMD_H_

#include <stddef.h>

#include "rgb_led.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Longitud máxima de una línea de comando (incluye el '\0'). */
#define LINE_EDITOR_MAX_LEN 16

/** Tipos de comando reconocidos (sin distinguir mayúsculas). */
enum led_cmd_type {
	LED_CMD_NONE,       /**< Línea vacía o solo espacios. */
	LED_CMD_ON,         /**< "ON". */
	LED_CMD_OFF,        /**< "OFF". */
	LED_CMD_COLOR,      /**< Nombre de color: "rojo", "blue", ... */
	LED_CMD_NEXT_COLOR, /**< "COLOR": siguiente color (igual que el touch pad). */
	LED_CMD_HELP,       /**< "AYUDA" / "HELP" / "?". */
	LED_CMD_TOUCH_INFO, /**< "TOUCH": diagnóstico del touch pad (contador del TSI). */
	LED_CMD_UNKNOWN,    /**< Cualquier otro texto. */
};

/** Comando interpretado. @c color solo es válido con LED_CMD_COLOR. */
struct led_cmd {
	enum led_cmd_type type;
	enum led_color color;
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

void line_editor_init(struct line_editor *ed);

/**
 * Procesa un carácter recibido.
 *
 * Con LINE_EVENT_READY la línea queda terminada en '\0' en @c ed->buf;
 * el llamador debe procesarla y después llamar a line_editor_init().
 */
enum line_event line_editor_feed(struct line_editor *ed, char c);

/** Interpreta una línea (ignora espacios al inicio y al final). */
struct led_cmd led_cmd_parse(const char *line);

/**
 * Aplica un comando sobre el estado del LED.
 *
 * ON/OFF cambian encendido/apagado; COLOR y NEXT_COLOR cambian el color sin
 * encender ni apagar. NONE, HELP y UNKNOWN no modifican el estado.
 *
 * @return true si el estado del LED cambió de forma que hay que actualizar
 *         las salidas.
 */
bool led_cmd_apply(const struct led_cmd *cmd, struct rgb_led *led);

#ifdef __cplusplus
}
#endif

#endif /* LED_CMD_H_ */

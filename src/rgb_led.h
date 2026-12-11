/*
 * Estado del LED RGB (encendido/apagado + color), independiente del hardware.
 *
 * El LED RGB de la FRDM-MCXN947 tiene tres canales digitales (rojo, verde,
 * azul), así que se pueden formar 7 colores combinándolos. Este módulo solo
 * calcula qué canales deben estar activos; main.c escribe los GPIO.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef RGB_LED_H_
#define RGB_LED_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Bits de la máscara de canales. */
#define RGB_CH_RED   0x01U
#define RGB_CH_GREEN 0x02U
#define RGB_CH_BLUE  0x04U

/** Colores disponibles, en el orden en que los recorre el touch pad. */
enum led_color {
	LED_COLOR_RED,
	LED_COLOR_GREEN,
	LED_COLOR_BLUE,
	LED_COLOR_YELLOW,
	LED_COLOR_CYAN,
	LED_COLOR_MAGENTA,
	LED_COLOR_WHITE,
	LED_COLOR_COUNT,
};

/** Estado lógico del LED. */
struct rgb_led {
	bool on;
	enum led_color color;
};

/** Estado inicial: apagado, color rojo. */
void rgb_led_init(struct rgb_led *led);

void rgb_led_set_on(struct rgb_led *led, bool on);

/** Cambia el color (no modifica encendido/apagado). Ignora colores inválidos. */
void rgb_led_set_color(struct rgb_led *led, enum led_color color);

/** Avanza al siguiente color (WHITE vuelve a RED) y lo devuelve. */
enum led_color rgb_led_next_color(struct rgb_led *led);

/** Canales que deben estar activos ahora mismo (0 si el LED está apagado). */
uint8_t rgb_led_mask(const struct rgb_led *led);

/** Canales que forman un color. */
uint8_t led_color_mask(enum led_color color);

/** Nombre del color en español ("rojo", "verde", ...). */
const char *led_color_name(enum led_color color);

/**
 * Busca un color por nombre, en español o inglés, sin distinguir mayúsculas.
 *
 * @param word Inicio del nombre (no necesita terminar en '\0').
 * @param len  Longitud del nombre.
 * @param out  Color encontrado.
 * @return true si el nombre corresponde a un color.
 */
bool led_color_from_name(const char *word, size_t len, enum led_color *out);

#ifdef __cplusplus
}
#endif

#endif /* RGB_LED_H_ */

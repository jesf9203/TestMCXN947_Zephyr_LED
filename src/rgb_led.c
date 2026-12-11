/*
 * Estado del LED RGB (encendido/apagado + color), independiente del hardware.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "rgb_led.h"

#include <ctype.h>
#include <string.h>

struct color_info {
	uint8_t mask;
	const char *name_es;
	const char *name_en;
};

static const struct color_info colors[LED_COLOR_COUNT] = {
	[LED_COLOR_RED] = {RGB_CH_RED, "rojo", "red"},
	[LED_COLOR_GREEN] = {RGB_CH_GREEN, "verde", "green"},
	[LED_COLOR_BLUE] = {RGB_CH_BLUE, "azul", "blue"},
	[LED_COLOR_YELLOW] = {RGB_CH_RED | RGB_CH_GREEN, "amarillo", "yellow"},
	[LED_COLOR_CYAN] = {RGB_CH_GREEN | RGB_CH_BLUE, "cian", "cyan"},
	[LED_COLOR_MAGENTA] = {RGB_CH_RED | RGB_CH_BLUE, "magenta", "magenta"},
	[LED_COLOR_WHITE] = {RGB_CH_RED | RGB_CH_GREEN | RGB_CH_BLUE, "blanco", "white"},
};

static bool color_valid(enum led_color color)
{
	return (unsigned int)color < LED_COLOR_COUNT;
}

void rgb_led_init(struct rgb_led *led)
{
	led->on = false;
	led->color = LED_COLOR_RED;
}

void rgb_led_set_on(struct rgb_led *led, bool on)
{
	led->on = on;
}

void rgb_led_set_color(struct rgb_led *led, enum led_color color)
{
	if (color_valid(color)) {
		led->color = color;
	}
}

enum led_color rgb_led_next_color(struct rgb_led *led)
{
	led->color = (enum led_color)((led->color + 1) % LED_COLOR_COUNT);
	return led->color;
}

uint8_t led_color_mask(enum led_color color)
{
	return color_valid(color) ? colors[color].mask : 0U;
}

uint8_t rgb_led_mask(const struct rgb_led *led)
{
	return led->on ? led_color_mask(led->color) : 0U;
}

const char *led_color_name(enum led_color color)
{
	return color_valid(color) ? colors[color].name_es : "?";
}

/* Compara [word, word+len) con @p name (minúsculas) sin distinguir mayúsculas. */
static bool name_equals(const char *word, size_t len, const char *name)
{
	if (strlen(name) != len) {
		return false;
	}
	for (size_t i = 0; i < len; i++) {
		if (tolower((unsigned char)word[i]) != name[i]) {
			return false;
		}
	}
	return true;
}

bool led_color_from_name(const char *word, size_t len, enum led_color *out)
{
	if (word == NULL || out == NULL) {
		return false;
	}
	for (int c = 0; c < LED_COLOR_COUNT; c++) {
		if (name_equals(word, len, colors[c].name_es) ||
		    name_equals(word, len, colors[c].name_en)) {
			*out = (enum led_color)c;
			return true;
		}
	}
	return false;
}

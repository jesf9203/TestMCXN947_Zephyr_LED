/*
 * Lógica de comandos del LED, independiente del hardware.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "led_cmd.h"

#include <ctype.h>
#include <stdbool.h>
#include <string.h>

void line_editor_init(struct line_editor *ed)
{
	memset(ed->buf, 0, sizeof(ed->buf));
	ed->len = 0;
}

enum line_event line_editor_feed(struct line_editor *ed, char c)
{
	if (c == '\r' || c == '\n') {
		if (ed->len == 0) {
			return LINE_EVENT_NONE; /* línea vacía o '\n' de un "\r\n" */
		}
		ed->buf[ed->len] = '\0';
		return LINE_EVENT_READY;
	}

	if (c == '\b' || c == 0x7F) { /* backspace / DEL */
		if (ed->len == 0) {
			return LINE_EVENT_NONE;
		}
		ed->len--;
		ed->buf[ed->len] = '\0';
		return LINE_EVENT_ERASE;
	}

	if (!isprint((unsigned char)c)) {
		return LINE_EVENT_NONE;
	}

	if (ed->len >= LINE_EDITOR_MAX_LEN - 1) {
		return LINE_EVENT_NONE; /* buffer lleno: se descarta */
	}

	ed->buf[ed->len++] = c;
	return LINE_EVENT_ECHO;
}

/* Compara [start, start+len) con @p word sin distinguir mayúsculas. */
static bool word_equals(const char *start, size_t len, const char *word)
{
	if (strlen(word) != len) {
		return false;
	}
	for (size_t i = 0; i < len; i++) {
		if (toupper((unsigned char)start[i]) != word[i]) {
			return false;
		}
	}
	return true;
}

struct led_cmd led_cmd_parse(const char *line)
{
	struct led_cmd cmd = {.type = LED_CMD_NONE, .color = LED_COLOR_RED};

	if (line == NULL) {
		return cmd;
	}

	const char *start = line;

	while (*start != '\0' && isspace((unsigned char)*start)) {
		start++;
	}

	size_t len = strlen(start);

	while (len > 0 && isspace((unsigned char)start[len - 1])) {
		len--;
	}

	if (len == 0) {
		cmd.type = LED_CMD_NONE;
	} else if (word_equals(start, len, "ON")) {
		cmd.type = LED_CMD_ON;
	} else if (word_equals(start, len, "OFF")) {
		cmd.type = LED_CMD_OFF;
	} else if (word_equals(start, len, "COLOR")) {
		cmd.type = LED_CMD_NEXT_COLOR;
	} else if (word_equals(start, len, "AYUDA") || word_equals(start, len, "HELP") ||
		   word_equals(start, len, "?")) {
		cmd.type = LED_CMD_HELP;
	} else if (word_equals(start, len, "TOUCH")) {
		cmd.type = LED_CMD_TOUCH_INFO;
	} else if (led_color_from_name(start, len, &cmd.color)) {
		cmd.type = LED_CMD_COLOR;
	} else {
		cmd.type = LED_CMD_UNKNOWN;
	}
	return cmd;
}

bool led_cmd_apply(const struct led_cmd *cmd, struct rgb_led *led)
{
	if (cmd == NULL || led == NULL) {
		return false;
	}

	switch (cmd->type) {
	case LED_CMD_ON:
		rgb_led_set_on(led, true);
		return true;
	case LED_CMD_OFF:
		rgb_led_set_on(led, false);
		return true;
	case LED_CMD_COLOR:
		rgb_led_set_color(led, cmd->color);
		return true;
	case LED_CMD_NEXT_COLOR:
		rgb_led_next_color(led);
		return true;
	case LED_CMD_NONE:
	case LED_CMD_HELP:
	case LED_CMD_TOUCH_INFO:
	case LED_CMD_UNKNOWN:
	default:
		return false;
	}
}

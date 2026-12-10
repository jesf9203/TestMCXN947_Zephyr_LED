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

enum led_cmd led_cmd_parse(const char *line)
{
	if (line == NULL) {
		return LED_CMD_NONE;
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
		return LED_CMD_NONE;
	}
	if (word_equals(start, len, "ON")) {
		return LED_CMD_ON;
	}
	if (word_equals(start, len, "OFF")) {
		return LED_CMD_OFF;
	}
	return LED_CMD_UNKNOWN;
}

enum led_cmd led_cmd_execute(const char *line, led_set_fn set_led)
{
	enum led_cmd cmd = led_cmd_parse(line);

	if (set_led != NULL) {
		if (cmd == LED_CMD_ON) {
			set_led(1);
		} else if (cmd == LED_CMD_OFF) {
			set_led(0);
		}
	}
	return cmd;
}

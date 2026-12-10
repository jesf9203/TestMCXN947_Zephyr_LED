/*
 * Unit tests del módulo led_cmd (parseo de comandos y editor de línea).
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/ztest.h>
#include <string.h>

#include "led_cmd.h"

/* ---------- LED falso para verificar las llamadas ---------- */

static int fake_led_calls;
static int fake_led_last_value;

static void fake_led_set(int value)
{
	fake_led_calls++;
	fake_led_last_value = value;
}

static void reset_fake_led(void *fixture)
{
	ARG_UNUSED(fixture);
	fake_led_calls = 0;
	fake_led_last_value = -1;
}

/* Alimenta una cadena completa al editor y devuelve el último evento. */
static enum line_event feed_str(struct line_editor *ed, const char *s)
{
	enum line_event ev = LINE_EVENT_NONE;

	while (*s != '\0') {
		ev = line_editor_feed(ed, *s++);
	}
	return ev;
}

/* ======================= led_cmd_parse ======================= */

ZTEST_SUITE(led_cmd_parse, NULL, NULL, NULL, NULL, NULL);

ZTEST(led_cmd_parse, test_on_any_case)
{
	zassert_equal(led_cmd_parse("ON"), LED_CMD_ON);
	zassert_equal(led_cmd_parse("on"), LED_CMD_ON);
	zassert_equal(led_cmd_parse("On"), LED_CMD_ON);
	zassert_equal(led_cmd_parse("oN"), LED_CMD_ON);
}

ZTEST(led_cmd_parse, test_off_any_case)
{
	zassert_equal(led_cmd_parse("OFF"), LED_CMD_OFF);
	zassert_equal(led_cmd_parse("off"), LED_CMD_OFF);
	zassert_equal(led_cmd_parse("oFf"), LED_CMD_OFF);
}

ZTEST(led_cmd_parse, test_surrounding_spaces_are_ignored)
{
	zassert_equal(led_cmd_parse("  on"), LED_CMD_ON);
	zassert_equal(led_cmd_parse("off   "), LED_CMD_OFF);
	zassert_equal(led_cmd_parse("\t ON \t"), LED_CMD_ON);
}

ZTEST(led_cmd_parse, test_empty_lines)
{
	zassert_equal(led_cmd_parse(""), LED_CMD_NONE);
	zassert_equal(led_cmd_parse("    "), LED_CMD_NONE);
	zassert_equal(led_cmd_parse(NULL), LED_CMD_NONE);
}

ZTEST(led_cmd_parse, test_unknown_commands)
{
	zassert_equal(led_cmd_parse("O"), LED_CMD_UNKNOWN);
	zassert_equal(led_cmd_parse("ONN"), LED_CMD_UNKNOWN);
	zassert_equal(led_cmd_parse("OF"), LED_CMD_UNKNOWN);
	zassert_equal(led_cmd_parse("OFFF"), LED_CMD_UNKNOWN);
	zassert_equal(led_cmd_parse("O N"), LED_CMD_UNKNOWN);
	zassert_equal(led_cmd_parse("toggle"), LED_CMD_UNKNOWN);
}

/* ======================= led_cmd_execute ======================= */

ZTEST_SUITE(led_cmd_execute, NULL, NULL, reset_fake_led, NULL, NULL);

ZTEST(led_cmd_execute, test_on_turns_led_on)
{
	zassert_equal(led_cmd_execute("on", fake_led_set), LED_CMD_ON);
	zassert_equal(fake_led_calls, 1);
	zassert_equal(fake_led_last_value, 1);
}

ZTEST(led_cmd_execute, test_off_turns_led_off)
{
	zassert_equal(led_cmd_execute("OFF", fake_led_set), LED_CMD_OFF);
	zassert_equal(fake_led_calls, 1);
	zassert_equal(fake_led_last_value, 0);
}

ZTEST(led_cmd_execute, test_unknown_does_not_touch_led)
{
	zassert_equal(led_cmd_execute("blink", fake_led_set), LED_CMD_UNKNOWN);
	zassert_equal(led_cmd_execute("", fake_led_set), LED_CMD_NONE);
	zassert_equal(fake_led_calls, 0);
}

ZTEST(led_cmd_execute, test_null_callback_is_safe)
{
	zassert_equal(led_cmd_execute("ON", NULL), LED_CMD_ON);
}

/* ======================= line_editor ======================= */

ZTEST_SUITE(line_editor, NULL, NULL, NULL, NULL, NULL);

ZTEST(line_editor, test_printable_chars_are_echoed)
{
	struct line_editor ed;

	line_editor_init(&ed);
	zassert_equal(line_editor_feed(&ed, 'O'), LINE_EVENT_ECHO);
	zassert_equal(line_editor_feed(&ed, 'N'), LINE_EVENT_ECHO);
	zassert_equal(ed.len, 2);
}

ZTEST(line_editor, test_enter_completes_line)
{
	struct line_editor ed;

	line_editor_init(&ed);
	feed_str(&ed, "ON");
	zassert_equal(line_editor_feed(&ed, '\r'), LINE_EVENT_READY);
	zassert_str_equal(ed.buf, "ON");
}

ZTEST(line_editor, test_crlf_produces_single_line)
{
	struct line_editor ed;

	line_editor_init(&ed);
	zassert_equal(feed_str(&ed, "off\r"), LINE_EVENT_READY);
	zassert_str_equal(ed.buf, "off");
	line_editor_init(&ed);
	/* El '\n' que sigue al '\r' no debe generar otra línea. */
	zassert_equal(line_editor_feed(&ed, '\n'), LINE_EVENT_NONE);
}

ZTEST(line_editor, test_empty_enter_is_ignored)
{
	struct line_editor ed;

	line_editor_init(&ed);
	zassert_equal(line_editor_feed(&ed, '\r'), LINE_EVENT_NONE);
	zassert_equal(line_editor_feed(&ed, '\n'), LINE_EVENT_NONE);
}

ZTEST(line_editor, test_backspace_erases_last_char)
{
	struct line_editor ed;

	line_editor_init(&ed);
	feed_str(&ed, "OFX");
	zassert_equal(line_editor_feed(&ed, '\b'), LINE_EVENT_ERASE);
	feed_str(&ed, "F");
	zassert_equal(line_editor_feed(&ed, '\n'), LINE_EVENT_READY);
	zassert_str_equal(ed.buf, "OFF");
}

ZTEST(line_editor, test_del_key_acts_as_backspace)
{
	struct line_editor ed;

	line_editor_init(&ed);
	feed_str(&ed, "ONX");
	zassert_equal(line_editor_feed(&ed, 0x7F), LINE_EVENT_ERASE);
	zassert_equal(line_editor_feed(&ed, '\r'), LINE_EVENT_READY);
	zassert_str_equal(ed.buf, "ON");
}

ZTEST(line_editor, test_backspace_on_empty_line)
{
	struct line_editor ed;

	line_editor_init(&ed);
	zassert_equal(line_editor_feed(&ed, '\b'), LINE_EVENT_NONE);
	zassert_equal(ed.len, 0);
}

ZTEST(line_editor, test_non_printable_chars_are_ignored)
{
	struct line_editor ed;

	line_editor_init(&ed);
	zassert_equal(line_editor_feed(&ed, 0x1B), LINE_EVENT_NONE); /* ESC */
	zassert_equal(line_editor_feed(&ed, '\0'), LINE_EVENT_NONE);
	zassert_equal(ed.len, 0);
}

ZTEST(line_editor, test_overflow_is_truncated)
{
	struct line_editor ed;
	int echoed = 0;

	line_editor_init(&ed);
	for (int i = 0; i < 2 * LINE_EDITOR_MAX_LEN; i++) {
		if (line_editor_feed(&ed, 'A') == LINE_EVENT_ECHO) {
			echoed++;
		}
	}
	zassert_equal(echoed, LINE_EDITOR_MAX_LEN - 1);
	zassert_equal(line_editor_feed(&ed, '\r'), LINE_EVENT_READY);
	zassert_equal(strlen(ed.buf), LINE_EDITOR_MAX_LEN - 1);
}

ZTEST(line_editor, test_full_session_to_command)
{
	struct line_editor ed;

	reset_fake_led(NULL);
	line_editor_init(&ed);
	zassert_equal(feed_str(&ed, "  oN \r"), LINE_EVENT_READY);
	zassert_equal(led_cmd_execute(ed.buf, fake_led_set), LED_CMD_ON);
	zassert_equal(fake_led_last_value, 1);
}

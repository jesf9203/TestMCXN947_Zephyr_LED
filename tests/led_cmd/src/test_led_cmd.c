/*
 * Unit tests de la lógica del LED: estado RGB, parseo de comandos y editor
 * de línea de la UART.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/ztest.h>
#include <string.h>

#include "led_cmd.h"
#include "rgb_led.h"

/* Alimenta una cadena completa al editor y devuelve el último evento. */
static enum line_event feed_str(struct line_editor *ed, const char *s)
{
	enum line_event ev = LINE_EVENT_NONE;

	while (*s != '\0') {
		ev = line_editor_feed(ed, *s++);
	}
	return ev;
}

/* Comprueba que la línea se interprete como el color esperado. */
#define ASSERT_COLOR(line, expected)                                                           \
	do {                                                                                   \
		struct led_cmd _c = led_cmd_parse(line);                                       \
		zassert_equal(_c.type, LED_CMD_COLOR, "\"%s\" no es color", line);             \
		zassert_equal(_c.color, expected, "\"%s\" color incorrecto", line);            \
	} while (0)

/* ======================= rgb_led ======================= */

ZTEST_SUITE(rgb_led, NULL, NULL, NULL, NULL, NULL);

ZTEST(rgb_led, test_initial_state_is_off_red)
{
	struct rgb_led led;

	rgb_led_init(&led);
	zassert_false(led.on);
	zassert_equal(led.color, LED_COLOR_RED);
	zassert_equal(rgb_led_mask(&led), 0);
}

ZTEST(rgb_led, test_color_masks)
{
	zassert_equal(led_color_mask(LED_COLOR_RED), RGB_CH_RED);
	zassert_equal(led_color_mask(LED_COLOR_GREEN), RGB_CH_GREEN);
	zassert_equal(led_color_mask(LED_COLOR_BLUE), RGB_CH_BLUE);
	zassert_equal(led_color_mask(LED_COLOR_YELLOW), RGB_CH_RED | RGB_CH_GREEN);
	zassert_equal(led_color_mask(LED_COLOR_CYAN), RGB_CH_GREEN | RGB_CH_BLUE);
	zassert_equal(led_color_mask(LED_COLOR_MAGENTA), RGB_CH_RED | RGB_CH_BLUE);
	zassert_equal(led_color_mask(LED_COLOR_WHITE), RGB_CH_RED | RGB_CH_GREEN | RGB_CH_BLUE);
	zassert_equal(led_color_mask(LED_COLOR_COUNT), 0, "color inválido debe dar 0");
}

ZTEST(rgb_led, test_all_colors_are_distinct)
{
	for (int a = 0; a < LED_COLOR_COUNT; a++) {
		zassert_not_equal(led_color_mask(a), 0);
		for (int b = a + 1; b < LED_COLOR_COUNT; b++) {
			zassert_not_equal(led_color_mask(a), led_color_mask(b));
		}
	}
}

ZTEST(rgb_led, test_mask_follows_on_off)
{
	struct rgb_led led;

	rgb_led_init(&led);
	rgb_led_set_color(&led, LED_COLOR_CYAN);
	zassert_equal(rgb_led_mask(&led), 0, "apagado no debe encender canales");
	rgb_led_set_on(&led, true);
	zassert_equal(rgb_led_mask(&led), RGB_CH_GREEN | RGB_CH_BLUE);
	rgb_led_set_on(&led, false);
	zassert_equal(rgb_led_mask(&led), 0);
	zassert_equal(led.color, LED_COLOR_CYAN, "apagar no debe perder el color");
}

ZTEST(rgb_led, test_next_color_cycles_through_all_and_wraps)
{
	struct rgb_led led;

	rgb_led_init(&led);
	for (int i = 1; i < LED_COLOR_COUNT; i++) {
		zassert_equal(rgb_led_next_color(&led), i);
	}
	zassert_equal(led.color, LED_COLOR_WHITE);
	zassert_equal(rgb_led_next_color(&led), LED_COLOR_RED, "después de blanco va rojo");
}

ZTEST(rgb_led, test_next_color_keeps_on_state)
{
	struct rgb_led led;

	rgb_led_init(&led);
	rgb_led_next_color(&led);
	zassert_false(led.on, "cambiar color no debe encender");
	rgb_led_set_on(&led, true);
	rgb_led_next_color(&led);
	zassert_true(led.on, "cambiar color no debe apagar");
}

ZTEST(rgb_led, test_invalid_color_is_ignored)
{
	struct rgb_led led;

	rgb_led_init(&led);
	rgb_led_set_color(&led, LED_COLOR_BLUE);
	rgb_led_set_color(&led, LED_COLOR_COUNT);
	zassert_equal(led.color, LED_COLOR_BLUE);
}

ZTEST(rgb_led, test_color_names)
{
	zassert_str_equal(led_color_name(LED_COLOR_RED), "rojo");
	zassert_str_equal(led_color_name(LED_COLOR_WHITE), "blanco");
	zassert_str_equal(led_color_name(LED_COLOR_COUNT), "?");
}

ZTEST(rgb_led, test_color_from_name)
{
	enum led_color c;

	zassert_true(led_color_from_name("azul", 4, &c));
	zassert_equal(c, LED_COLOR_BLUE);
	zassert_true(led_color_from_name("YELLOW", 6, &c));
	zassert_equal(c, LED_COLOR_YELLOW);
	/* Solo se compara la longitud indicada. */
	zassert_true(led_color_from_name("verde!!!", 5, &c));
	zassert_equal(c, LED_COLOR_GREEN);
	zassert_false(led_color_from_name("morado", 6, &c));
	zassert_false(led_color_from_name("roj", 3, &c));
	zassert_false(led_color_from_name(NULL, 0, &c));
}

/* ======================= led_cmd_parse ======================= */

ZTEST_SUITE(led_cmd_parse, NULL, NULL, NULL, NULL, NULL);

ZTEST(led_cmd_parse, test_on_off_any_case)
{
	zassert_equal(led_cmd_parse("ON").type, LED_CMD_ON);
	zassert_equal(led_cmd_parse("on").type, LED_CMD_ON);
	zassert_equal(led_cmd_parse("oN").type, LED_CMD_ON);
	zassert_equal(led_cmd_parse("OFF").type, LED_CMD_OFF);
	zassert_equal(led_cmd_parse("oFf").type, LED_CMD_OFF);
}

ZTEST(led_cmd_parse, test_spanish_color_names)
{
	ASSERT_COLOR("rojo", LED_COLOR_RED);
	ASSERT_COLOR("verde", LED_COLOR_GREEN);
	ASSERT_COLOR("azul", LED_COLOR_BLUE);
	ASSERT_COLOR("amarillo", LED_COLOR_YELLOW);
	ASSERT_COLOR("cian", LED_COLOR_CYAN);
	ASSERT_COLOR("magenta", LED_COLOR_MAGENTA);
	ASSERT_COLOR("blanco", LED_COLOR_WHITE);
}

ZTEST(led_cmd_parse, test_english_color_names)
{
	ASSERT_COLOR("red", LED_COLOR_RED);
	ASSERT_COLOR("green", LED_COLOR_GREEN);
	ASSERT_COLOR("blue", LED_COLOR_BLUE);
	ASSERT_COLOR("yellow", LED_COLOR_YELLOW);
	ASSERT_COLOR("cyan", LED_COLOR_CYAN);
	ASSERT_COLOR("white", LED_COLOR_WHITE);
}

ZTEST(led_cmd_parse, test_color_names_any_case_and_spaces)
{
	ASSERT_COLOR("AZUL", LED_COLOR_BLUE);
	ASSERT_COLOR("  Verde  ", LED_COLOR_GREEN);
	ASSERT_COLOR("\tMaGeNtA", LED_COLOR_MAGENTA);
}

ZTEST(led_cmd_parse, test_next_color_and_help)
{
	zassert_equal(led_cmd_parse("color").type, LED_CMD_NEXT_COLOR);
	zassert_equal(led_cmd_parse("COLOR").type, LED_CMD_NEXT_COLOR);
	zassert_equal(led_cmd_parse("ayuda").type, LED_CMD_HELP);
	zassert_equal(led_cmd_parse("HELP").type, LED_CMD_HELP);
	zassert_equal(led_cmd_parse("?").type, LED_CMD_HELP);
}

ZTEST(led_cmd_parse, test_touch_info)
{
	zassert_equal(led_cmd_parse("touch").type, LED_CMD_TOUCH_INFO);
	zassert_equal(led_cmd_parse(" TOUCH ").type, LED_CMD_TOUCH_INFO);
	zassert_equal(led_cmd_parse("touchpad").type, LED_CMD_UNKNOWN);
}

ZTEST(led_cmd_parse, test_empty_lines)
{
	zassert_equal(led_cmd_parse("").type, LED_CMD_NONE);
	zassert_equal(led_cmd_parse("    ").type, LED_CMD_NONE);
	zassert_equal(led_cmd_parse(NULL).type, LED_CMD_NONE);
}

ZTEST(led_cmd_parse, test_unknown_commands)
{
	zassert_equal(led_cmd_parse("ONN").type, LED_CMD_UNKNOWN);
	zassert_equal(led_cmd_parse("OF").type, LED_CMD_UNKNOWN);
	zassert_equal(led_cmd_parse("O N").type, LED_CMD_UNKNOWN);
	zassert_equal(led_cmd_parse("morado").type, LED_CMD_UNKNOWN);
	zassert_equal(led_cmd_parse("rojo azul").type, LED_CMD_UNKNOWN);
	zassert_equal(led_cmd_parse("colores").type, LED_CMD_UNKNOWN);
}

/* ======================= led_cmd_apply ======================= */

ZTEST_SUITE(led_cmd_apply, NULL, NULL, NULL, NULL, NULL);

ZTEST(led_cmd_apply, test_on_off)
{
	struct rgb_led led;
	struct led_cmd on = {.type = LED_CMD_ON};
	struct led_cmd off = {.type = LED_CMD_OFF};

	rgb_led_init(&led);
	zassert_true(led_cmd_apply(&on, &led));
	zassert_true(led.on);
	zassert_equal(rgb_led_mask(&led), RGB_CH_RED);
	zassert_true(led_cmd_apply(&off, &led));
	zassert_false(led.on);
}

ZTEST(led_cmd_apply, test_color_keeps_power_state)
{
	struct rgb_led led;
	struct led_cmd blue = led_cmd_parse("azul");

	rgb_led_init(&led);
	zassert_true(led_cmd_apply(&blue, &led));
	zassert_equal(led.color, LED_COLOR_BLUE);
	zassert_false(led.on, "cambiar color no debe encender el LED");

	rgb_led_set_on(&led, true);
	struct led_cmd white = led_cmd_parse("white");

	zassert_true(led_cmd_apply(&white, &led));
	zassert_true(led.on);
	zassert_equal(rgb_led_mask(&led), RGB_CH_RED | RGB_CH_GREEN | RGB_CH_BLUE);
}

ZTEST(led_cmd_apply, test_next_color_same_as_touch)
{
	struct rgb_led led;
	struct led_cmd next = {.type = LED_CMD_NEXT_COLOR};

	rgb_led_init(&led);
	zassert_true(led_cmd_apply(&next, &led));
	zassert_equal(led.color, LED_COLOR_GREEN);
}

ZTEST(led_cmd_apply, test_non_led_commands_do_not_change_state)
{
	struct rgb_led led;
	const char *lines[] = {"", "ayuda", "touch", "algo"};

	rgb_led_init(&led);
	rgb_led_set_on(&led, true);
	rgb_led_set_color(&led, LED_COLOR_CYAN);

	for (size_t i = 0; i < ARRAY_SIZE(lines); i++) {
		struct led_cmd cmd = led_cmd_parse(lines[i]);

		zassert_false(led_cmd_apply(&cmd, &led), "\"%s\" no debe cambiar el LED",
			      lines[i]);
	}
	zassert_true(led.on);
	zassert_equal(led.color, LED_COLOR_CYAN);
}

ZTEST(led_cmd_apply, test_null_arguments_are_safe)
{
	struct rgb_led led;
	struct led_cmd on = {.type = LED_CMD_ON};

	rgb_led_init(&led);
	zassert_false(led_cmd_apply(NULL, &led));
	zassert_false(led_cmd_apply(&on, NULL));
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

ZTEST(line_editor, test_longest_color_name_fits)
{
	struct line_editor ed;

	line_editor_init(&ed);
	zassert_equal(feed_str(&ed, "  amarillo  \r"), LINE_EVENT_READY);
	ASSERT_COLOR(ed.buf, LED_COLOR_YELLOW);
}

ZTEST(line_editor, test_full_session_to_led)
{
	struct line_editor ed;
	struct rgb_led led;

	rgb_led_init(&led);
	line_editor_init(&ed);
	zassert_equal(feed_str(&ed, "  oN \r"), LINE_EVENT_READY);
	struct led_cmd cmd = led_cmd_parse(ed.buf);

	zassert_true(led_cmd_apply(&cmd, &led));
	zassert_equal(rgb_led_mask(&led), RGB_CH_RED);
}

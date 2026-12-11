/*
 * FRDM-MCXN947 - Zephyr: cuatro tareas controlan el LED RGB.
 *
 *   SW2 (alias sw0)  -> tarea "led_on"   -> enciende el LED con el color actual
 *   SW3 (alias sw1)  -> tarea "led_off"  -> apaga el LED
 *   Touch pad (TSI)  -> tarea "touch"    -> cambia al siguiente color
 *   UART consola     -> tarea "uart_cmd" -> ON, OFF, nombre de color, COLOR, AYUDA
 *
 * Cada botón genera una interrupción GPIO; el ISR solo libera un semáforo.
 * La tarea correspondiente despierta, aplica un antirrebote simple y
 * actualiza el LED. El touch pad usa el driver TSI del subsistema input de
 * Zephyr: su callback libera un semáforo para la tarea "touch". La UART recibe
 * por interrupción hacia una cola de mensajes y la tarea "uart_cmd" arma la
 * línea y la procesa.
 *
 * El estado del LED (encendido + color) vive en struct rgb_led y se protege
 * con un mutex; led_update_locked() lo traduce a los tres GPIO.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/input/input.h>
#include <zephyr/sys/printk.h>

#include <zephyr/app_version.h>

#include <fsl_tsi_v6.h>

#include "led_cmd.h"
#include "rgb_led.h"

#define LED_R_NODE   DT_ALIAS(led0)
#define LED_G_NODE   DT_ALIAS(led1)
#define LED_B_NODE   DT_ALIAS(led2)
#define BTN_ON_NODE  DT_ALIAS(sw0)
#define BTN_OFF_NODE DT_ALIAS(sw1)
#define TOUCH_NODE   DT_NODELABEL(tsi0)

#if !DT_NODE_HAS_STATUS_OKAY(BTN_OFF_NODE)
#error "sw1 (SW3) no está habilitado: revisa boards/frdm_mcxn947_mcxn947_cpu0.overlay"
#endif
#if !DT_NODE_HAS_STATUS_OKAY(LED_B_NODE)
#error "led2 (LED azul) no está habilitado: revisa boards/frdm_mcxn947_mcxn947_cpu0.overlay"
#endif
#if !DT_NODE_HAS_STATUS_OKAY(TOUCH_NODE)
#error "tsi0 (touch pad) no está habilitado"
#endif

/* Código de input que reporta el touch pad (INPUT_BTN_3 en esta tarjeta). */
#define TOUCH_INPUT_CODE DT_PROP_BY_IDX(TOUCH_NODE, input_codes, 0)
/* Registros del TSI, solo para el comando de diagnóstico TOUCH. */
#define TOUCH_TSI_BASE ((TSI_Type *)DT_REG_ADDR(TOUCH_NODE))

#define TASK_STACK_SIZE 1024
#define TASK_PRIORITY   5
#define DEBOUNCE_MS     30

/* UART de la consola (LPUART4, sale por el VCOM de la MCU-Link). */
static const struct device *const uart_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
K_MSGQ_DEFINE(uart_rx_msgq, sizeof(uint8_t), 64, 1);

static const struct gpio_dt_spec led_r = GPIO_DT_SPEC_GET(LED_R_NODE, gpios);
static const struct gpio_dt_spec led_g = GPIO_DT_SPEC_GET(LED_G_NODE, gpios);
static const struct gpio_dt_spec led_b = GPIO_DT_SPEC_GET(LED_B_NODE, gpios);
static const struct gpio_dt_spec btn_on = GPIO_DT_SPEC_GET(BTN_ON_NODE, gpios);
static const struct gpio_dt_spec btn_off = GPIO_DT_SPEC_GET(BTN_OFF_NODE, gpios);

static struct gpio_callback btn_on_cb;
static struct gpio_callback btn_off_cb;

K_SEM_DEFINE(sem_on, 0, 1);
K_SEM_DEFINE(sem_off, 0, 1);
K_SEM_DEFINE(sem_touch, 0, 1);
K_MUTEX_DEFINE(led_mutex);

/* Toques detectados por el driver TSI desde el arranque (diagnóstico). */
static atomic_t touch_count;

/* Estado lógico del LED; solo se toca con led_mutex tomado. */
static struct rgb_led led_state;

/* ---------- ISRs y callbacks: solo señalizan a la tarea ---------- */

static void btn_on_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	k_sem_give(&sem_on);
}

static void btn_off_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	k_sem_give(&sem_off);
}

static void uart_rx_isr(const struct device *dev, void *user_data)
{
	uint8_t c;

	uart_irq_update(dev);
	while (uart_irq_rx_ready(dev)) {
		if (uart_fifo_read(dev, &c, 1) == 1) {
			/* Si la cola está llena se descarta el byte. */
			(void)k_msgq_put(&uart_rx_msgq, &c, K_NO_WAIT);
		}
	}
}

/* Lo llama el hilo del subsistema input cuando el driver TSI reporta un evento. */
static void touch_input_cb(struct input_event *evt, void *user_data)
{
	ARG_UNUSED(user_data);

	/* value == 1: toque detectado (0 sería la liberación). */
	if (evt->type == INPUT_EV_KEY && evt->code == TOUCH_INPUT_CODE && evt->value == 1) {
		atomic_inc(&touch_count);
		k_sem_give(&sem_touch);
	}
}
INPUT_CALLBACK_DEFINE(DEVICE_DT_GET(TOUCH_NODE), touch_input_cb, NULL);

/* ---------- LED ---------- */

/* Escribe los tres canales según led_state. Requiere led_mutex tomado. */
static void led_update_locked(void)
{
	uint8_t mask = rgb_led_mask(&led_state);

	gpio_pin_set_dt(&led_r, (mask & RGB_CH_RED) ? 1 : 0);
	gpio_pin_set_dt(&led_g, (mask & RGB_CH_GREEN) ? 1 : 0);
	gpio_pin_set_dt(&led_b, (mask & RGB_CH_BLUE) ? 1 : 0);
}

/* Aplica un comando al LED y devuelve una copia del estado resultante. */
static struct rgb_led led_apply(const struct led_cmd *cmd)
{
	struct rgb_led snapshot;

	k_mutex_lock(&led_mutex, K_FOREVER);
	if (led_cmd_apply(cmd, &led_state)) {
		led_update_locked();
	}
	snapshot = led_state;
	k_mutex_unlock(&led_mutex);
	return snapshot;
}

static void print_color(const char *tag, const struct rgb_led *st)
{
	printk("[%s] Color: %s%s\n", tag, led_color_name(st->color),
	       st->on ? "" : " (LED apagado: se verá al encenderlo)");
}

static int led_init(const struct gpio_dt_spec *spec)
{
	if (!gpio_is_ready_dt(spec)) {
		return -ENODEV;
	}
	return gpio_pin_configure_dt(spec, GPIO_OUTPUT_INACTIVE);
}

/* ---------- Botones ---------- */

/* Espera una pulsación válida (con antirrebote) del botón dado. */
static void wait_for_press(struct k_sem *sem, const struct gpio_dt_spec *btn)
{
	while (true) {
		k_sem_take(sem, K_FOREVER);
		k_msleep(DEBOUNCE_MS);
		k_sem_reset(sem); /* descarta flancos de rebote */
		if (gpio_pin_get_dt(btn) == 1) {
			return; /* el botón sigue presionado: pulsación válida */
		}
	}
}

static int button_init(const struct gpio_dt_spec *btn, struct gpio_callback *cb,
		       gpio_callback_handler_t handler)
{
	int ret;

	if (!gpio_is_ready_dt(btn)) {
		return -ENODEV;
	}
	ret = gpio_pin_configure_dt(btn, GPIO_INPUT);
	if (ret < 0) {
		return ret;
	}
	ret = gpio_pin_interrupt_configure_dt(btn, GPIO_INT_EDGE_TO_ACTIVE);
	if (ret < 0) {
		return ret;
	}
	gpio_init_callback(cb, handler, BIT(btn->pin));
	return gpio_add_callback(btn->port, cb);
}

/* ---------- Tareas ---------- */

static void led_on_task(void *p1, void *p2, void *p3)
{
	const struct led_cmd cmd = {.type = LED_CMD_ON};

	while (true) {
		wait_for_press(&sem_on, &btn_on);
		struct rgb_led st = led_apply(&cmd);

		printk("[led_on  ] SW2 -> LED encendido (%s)\n", led_color_name(st.color));
	}
}

static void led_off_task(void *p1, void *p2, void *p3)
{
	const struct led_cmd cmd = {.type = LED_CMD_OFF};

	while (true) {
		wait_for_press(&sem_off, &btn_off);
		led_apply(&cmd);
		printk("[led_off ] SW3 -> LED apagado\n");
	}
}

static void touch_task(void *p1, void *p2, void *p3)
{
	const struct led_cmd cmd = {.type = LED_CMD_NEXT_COLOR};

	while (true) {
		k_sem_take(&sem_touch, K_FOREVER);
		struct rgb_led st = led_apply(&cmd);

		print_color("touch   ", &st);
	}
}

static void print_help(void)
{
	printk("Comandos:\n"
	       "  ON / OFF       enciende / apaga el LED\n"
	       "  <color>        rojo, verde, azul, amarillo, cian, magenta, blanco\n"
	       "                 (también en inglés: red, green, blue, ...)\n"
	       "  COLOR          siguiente color (igual que el touch pad)\n"
	       "  TOUCH          diagnóstico del touch pad (contador del TSI)\n"
	       "  AYUDA          muestra esta ayuda\n");
}

/*
 * Diagnóstico del touch pad. El driver solo escanea el canal del pad, así que
 * el registro de datos del TSI contiene su última lectura. El contador BAJA al
 * tocar; el driver detecta un toque cuando baja más de touch-threshold
 * respecto al valor calibrado al arrancar (ver el log "baseline" del boot).
 */
static void print_touch_info(void)
{
	printk("[uart_cmd] TSI: contador=%u  umbral=%d  toques=%ld  TSICLKSEL=%u\n",
	       TSI_GetCounter(TOUCH_TSI_BASE), DT_PROP(TOUCH_NODE, touch_threshold),
	       (long)atomic_get(&touch_count), (unsigned int)SYSCON->TSICLKSEL);
	printk("           Repite TOUCH sin tocar y tocando el pad para comparar.\n");
}

static void process_command(const char *line)
{
	struct led_cmd cmd = led_cmd_parse(line);
	struct rgb_led st = led_apply(&cmd);

	switch (cmd.type) {
	case LED_CMD_ON:
		printk("[uart_cmd] LED encendido (%s)\n", led_color_name(st.color));
		break;
	case LED_CMD_OFF:
		printk("[uart_cmd] LED apagado\n");
		break;
	case LED_CMD_COLOR:
	case LED_CMD_NEXT_COLOR:
		print_color("uart_cmd", &st);
		break;
	case LED_CMD_HELP:
		print_help();
		break;
	case LED_CMD_TOUCH_INFO:
		print_touch_info();
		break;
	case LED_CMD_UNKNOWN:
		printk("[uart_cmd] Comando desconocido: \"%s\" (escribe AYUDA)\n", line);
		break;
	case LED_CMD_NONE:
	default:
		break;
	}
}

static void uart_cmd_task(void *p1, void *p2, void *p3)
{
	struct line_editor ed;
	uint8_t c;

	line_editor_init(&ed);
	print_help();
	printk("> ");

	while (true) {
		k_msgq_get(&uart_rx_msgq, &c, K_FOREVER);

		switch (line_editor_feed(&ed, (char)c)) {
		case LINE_EVENT_ECHO:
			printk("%c", c);
			break;
		case LINE_EVENT_ERASE:
			printk("\b \b");
			break;
		case LINE_EVENT_READY:
			printk("\n");
			process_command(ed.buf);
			line_editor_init(&ed);
			printk("> ");
			break;
		case LINE_EVENT_NONE:
		default:
			break;
		}
	}
}

K_THREAD_STACK_DEFINE(led_on_stack, TASK_STACK_SIZE);
K_THREAD_STACK_DEFINE(led_off_stack, TASK_STACK_SIZE);
K_THREAD_STACK_DEFINE(touch_stack, TASK_STACK_SIZE);
K_THREAD_STACK_DEFINE(uart_cmd_stack, TASK_STACK_SIZE);
static struct k_thread led_on_thread;
static struct k_thread led_off_thread;
static struct k_thread touch_thread;
static struct k_thread uart_cmd_thread;

static void start_task(struct k_thread *thread, k_thread_stack_t *stack, size_t stack_size,
		       k_thread_entry_t entry, const char *name)
{
	k_thread_create(thread, stack, stack_size, entry, NULL, NULL, NULL, TASK_PRIORITY, 0,
			K_NO_WAIT);
	k_thread_name_set(thread, name);
}

int main(void)
{
	int ret;

	rgb_led_init(&led_state);

	if (led_init(&led_r) < 0 || led_init(&led_g) < 0 || led_init(&led_b) < 0) {
		printk("Error configurando el LED RGB\n");
		return 0;
	}

	ret = button_init(&btn_on, &btn_on_cb, btn_on_isr);
	if (ret < 0) {
		printk("Error %d configurando SW2\n", ret);
		return 0;
	}
	ret = button_init(&btn_off, &btn_off_cb, btn_off_isr);
	if (ret < 0) {
		printk("Error %d configurando SW3\n", ret);
		return 0;
	}

	if (!device_is_ready(DEVICE_DT_GET(TOUCH_NODE))) {
		printk("Error: touch pad (TSI) no disponible\n");
		return 0;
	}

	if (!device_is_ready(uart_dev)) {
		printk("Error: UART no disponible\n");
		return 0;
	}
	ret = uart_irq_callback_user_data_set(uart_dev, uart_rx_isr, NULL);
	if (ret < 0) {
		printk("Error %d configurando la interrupción de la UART\n", ret);
		return 0;
	}
	uart_irq_rx_enable(uart_dev);

	printk("TestMCXN947_Zephyr_LED v%s\n", APP_VERSION_STRING);
	printk("Listo: SW2 enciende, SW3 apaga, el touch pad cambia de color\n");

	start_task(&led_on_thread, led_on_stack, K_THREAD_STACK_SIZEOF(led_on_stack), led_on_task,
		   "led_on");
	start_task(&led_off_thread, led_off_stack, K_THREAD_STACK_SIZEOF(led_off_stack),
		   led_off_task, "led_off");
	start_task(&touch_thread, touch_stack, K_THREAD_STACK_SIZEOF(touch_stack), touch_task,
		   "touch");
	start_task(&uart_cmd_thread, uart_cmd_stack, K_THREAD_STACK_SIZEOF(uart_cmd_stack),
		   uart_cmd_task, "uart_cmd");
	return 0;
}

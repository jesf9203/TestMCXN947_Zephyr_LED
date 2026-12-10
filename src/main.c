/*
 * FRDM-MCXN947 - Zephyr: dos tareas controlan un LED con dos botones.
 *
 *   SW2 (alias sw0) -> tarea "led_on"  -> enciende el LED rojo (alias led0)
 *   SW3 (alias sw1) -> tarea "led_off" -> apaga    el LED rojo
 *   UART consola    -> tarea "uart_cmd" -> comandos "ON" / "OFF" + Enter
 *
 * Cada botón genera una interrupción GPIO; el ISR solo libera un semáforo.
 * La tarea correspondiente despierta, aplica un antirrebote simple y
 * actualiza el LED. La UART recibe por interrupción: el ISR mete cada byte
 * en una cola de mensajes y la tarea "uart_cmd" arma la línea y la procesa.
 * El acceso al LED se protege con un mutex.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/printk.h>
#include <ctype.h>
#include <string.h>

#define LED_NODE     DT_ALIAS(led0)
#define BTN_ON_NODE  DT_ALIAS(sw0)
#define BTN_OFF_NODE DT_ALIAS(sw1)

#if !DT_NODE_HAS_STATUS_OKAY(BTN_OFF_NODE)
#error "sw1 (SW3) no está habilitado: revisa boards/frdm_mcxn947_mcxn947_cpu0.overlay"
#endif

#define TASK_STACK_SIZE 1024
#define TASK_PRIORITY   5
#define DEBOUNCE_MS     30
#define CMD_MAX_LEN     16

/* UART de la consola (LPUART4, sale por el VCOM de la MCU-Link). */
static const struct device *const uart_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
K_MSGQ_DEFINE(uart_rx_msgq, sizeof(uint8_t), 64, 1);

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED_NODE, gpios);
static const struct gpio_dt_spec btn_on = GPIO_DT_SPEC_GET(BTN_ON_NODE, gpios);
static const struct gpio_dt_spec btn_off = GPIO_DT_SPEC_GET(BTN_OFF_NODE, gpios);

static struct gpio_callback btn_on_cb;
static struct gpio_callback btn_off_cb;

K_SEM_DEFINE(sem_on, 0, 1);
K_SEM_DEFINE(sem_off, 0, 1);
K_MUTEX_DEFINE(led_mutex);

/* ---------- ISRs: solo señalizan a la tarea ---------- */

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

/* ---------- Utilidades ---------- */

static void led_set(int value)
{
	k_mutex_lock(&led_mutex, K_FOREVER);
	gpio_pin_set_dt(&led, value);
	k_mutex_unlock(&led_mutex);
}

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
	while (true) {
		wait_for_press(&sem_on, &btn_on);
		led_set(1);
		printk("[led_on ] SW2 -> LED encendido\n");
	}
}

static void led_off_task(void *p1, void *p2, void *p3)
{
	while (true) {
		wait_for_press(&sem_off, &btn_off);
		led_set(0);
		printk("[led_off] SW3 -> LED apagado\n");
	}
}

static void process_command(char *cmd)
{
	/* Mayúsculas para aceptar "on", "On", "ON", etc. */
	for (char *p = cmd; *p != '\0'; p++) {
		*p = (char)toupper((unsigned char)*p);
	}

	if (strcmp(cmd, "ON") == 0) {
		led_set(1);
		printk("[uart_cmd] LED encendido\n");
	} else if (strcmp(cmd, "OFF") == 0) {
		led_set(0);
		printk("[uart_cmd] LED apagado\n");
	} else if (cmd[0] != '\0') {
		printk("[uart_cmd] Comando desconocido: \"%s\" (usa ON u OFF)\n", cmd);
	}
}

static void uart_cmd_task(void *p1, void *p2, void *p3)
{
	char line[CMD_MAX_LEN];
	size_t len = 0;
	uint8_t c;

	printk("Escribe ON u OFF y presiona Enter\n> ");

	while (true) {
		k_msgq_get(&uart_rx_msgq, &c, K_FOREVER);

		if (c == '\r' || c == '\n') {
			if (len == 0) {
				continue; /* ignora el '\n' de un "\r\n" */
			}
			printk("\n");
			line[len] = '\0';
			process_command(line);
			len = 0;
			printk("> ");
		} else if (c == '\b' || c == 0x7F) { /* backspace */
			if (len > 0) {
				len--;
				printk("\b \b");
			}
		} else if (isprint(c)) {
			if (len < CMD_MAX_LEN - 1) {
				line[len++] = (char)c;
				printk("%c", c); /* eco */
			}
		}
	}
}

K_THREAD_STACK_DEFINE(led_on_stack, TASK_STACK_SIZE);
K_THREAD_STACK_DEFINE(led_off_stack, TASK_STACK_SIZE);
K_THREAD_STACK_DEFINE(uart_cmd_stack, TASK_STACK_SIZE);
static struct k_thread led_on_thread;
static struct k_thread led_off_thread;
static struct k_thread uart_cmd_thread;

int main(void)
{
	int ret;

	if (!gpio_is_ready_dt(&led)) {
		printk("Error: LED no disponible\n");
		return 0;
	}
	ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
	if (ret < 0) {
		printk("Error %d configurando LED\n", ret);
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

	k_thread_create(&led_on_thread, led_on_stack, K_THREAD_STACK_SIZEOF(led_on_stack),
			led_on_task, NULL, NULL, NULL, TASK_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&led_on_thread, "led_on");

	k_thread_create(&led_off_thread, led_off_stack, K_THREAD_STACK_SIZEOF(led_off_stack),
			led_off_task, NULL, NULL, NULL, TASK_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&led_off_thread, "led_off");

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

	printk("Listo: SW2 enciende, SW3 apaga el LED rojo\n");

	k_thread_create(&uart_cmd_thread, uart_cmd_stack, K_THREAD_STACK_SIZEOF(uart_cmd_stack),
			uart_cmd_task, NULL, NULL, NULL, TASK_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&uart_cmd_thread, "uart_cmd");
	return 0;
}

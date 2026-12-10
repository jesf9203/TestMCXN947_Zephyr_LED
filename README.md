# TestMCXN947_Zephyr_LED

Ejemplo de Zephyr RTOS para la tarjeta **NXP FRDM-MCXN947** (core `cpu0`) con tres tareas
que controlan el LED rojo de la tarjeta.

| Tarea      | Entrada                     | Acción          |
|------------|-----------------------------|-----------------|
| `led_on`   | Botón **SW2** (P0_23)       | Enciende el LED |
| `led_off`  | Botón **SW3** (P0_6)        | Apaga el LED    |
| `uart_cmd` | UART consola: `ON` / `OFF`  | Enciende / apaga|

- Los botones generan interrupciones GPIO; cada ISR libera un semáforo que despierta su tarea
  (con antirrebote de 30 ms).
- La UART (LPUART4, VCOM de la MCU-Link) recibe por interrupción hacia una cola de mensajes;
  la tarea `uart_cmd` arma la línea y acepta `ON`/`OFF` sin distinguir mayúsculas.
- El acceso al LED se protege con un mutex.

## Compilar

Requiere un workspace de Zephyr (`west`) y el Zephyr SDK.

```sh
west build -b frdm_mcxn947/mcxn947/cpu0 .
```

o desde VS Code con la extensión MCUXpresso (preset `build`).

El overlay `boards/frdm_mcxn947_mcxn947_cpu0.overlay` habilita SW3, que la tarjeta deja
deshabilitado por defecto.

## Probar

Abre el puerto serie de la MCU-Link a **115200 8N1**, escribe `ON` u `OFF` y presiona Enter.

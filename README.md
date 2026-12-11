# TestMCXN947_Zephyr_LED

[![CI](https://github.com/jesf9203/TestMCXN947_Zephyr_LED/actions/workflows/ci.yml/badge.svg)](https://github.com/jesf9203/TestMCXN947_Zephyr_LED/actions/workflows/ci.yml)

Ejemplo de Zephyr RTOS para la tarjeta **NXP FRDM-MCXN947** (core `cpu0`) con cuatro tareas
que controlan el LED RGB de la tarjeta.

| Tarea      | Entrada                               | Acción                               |
|------------|---------------------------------------|--------------------------------------|
| `led_on`   | Botón **SW2** (P0_23)                 | Enciende el LED con el color actual  |
| `led_off`  | Botón **SW3** (P0_6)                  | Apaga el LED                         |
| `touch`    | **Touch pad** (TSI0 canal 3, P1_3)    | Cambia al siguiente color            |
| `uart_cmd` | UART consola (115200 8N1)             | Comandos de encendido y color        |

Colores (combinando los canales rojo P0_10, verde P0_27 y azul P1_2), en el orden en que los
recorre el touch pad: **rojo → verde → azul → amarillo → cian → magenta → blanco → rojo…**
Cambiar de color no enciende ni apaga el LED: si está apagado, el color se verá al encenderlo.

### Comandos de la UART

| Comando                         | Efecto                                         |
|---------------------------------|------------------------------------------------|
| `ON` / `OFF`                    | Enciende / apaga el LED                        |
| `rojo`, `verde`, `azul`, `amarillo`, `cian`, `magenta`, `blanco` | Cambia a ese color |
| `red`, `green`, `blue`, `yellow`, `cyan`, `white` | Igual, en inglés             |
| `COLOR`                         | Siguiente color (igual que el touch pad)       |
| `TOUCH`                         | Diagnóstico del touch pad (contador del TSI, toques detectados) |
| `AYUDA` / `HELP` / `?`          | Lista los comandos                             |

No distingue mayúsculas e ignora espacios al inicio y al final.

### Cómo funciona

- Los botones generan interrupciones GPIO; cada ISR libera un semáforo que despierta su tarea
  (con antirrebote de 30 ms).
- El touch pad usa el driver **TSI** del subsistema *input* de Zephyr (umbral de toque 60,
  liberación 30, escaneo cada 50 ms, definidos en el devicetree de la tarjeta). Su callback
  libera un semáforo para la tarea `touch`.
- `src/tsi_clock.c` selecciona el reloj funcional del TSI (`clk_in` de 24 MHz, divisor 1, como el
  ejemplo `tsi_v6/self_cap` del MCUXpresso SDK). El driver de Zephyr en MCXN solo abre el gate
  del reloj y no elige la fuente; sin ella el TSI no escanea.
- El log del driver (`CONFIG_INPUT_LOG_LEVEL_DBG`) imprime al arrancar el valor calibrado del pad
  (`Channel 3 baseline: N`) y cada toque/liberación con su `delta`. Si el pad no responde, compara
  con el comando `TOUCH` cuánto baja el contador al tocar y ajusta `touch-threshold` en el overlay.
- La UART (LPUART4, VCOM de la MCU-Link) recibe por interrupción hacia una cola de mensajes;
  la tarea `uart_cmd` arma la línea y la interpreta.
- El estado del LED (encendido + color) se protege con un mutex.
- La lógica (`src/rgb_led.c`, `src/led_cmd.c`) no depende del hardware, así que se prueba con
  unit tests.
- `CONFIG_INPUT_GPIO_KEYS=n`: SW2/SW3 se manejan a mano en `main.c`, así que se desactiva el
  driver `gpio-keys`, que usaría los mismos pines.

## Compilar

Requiere un workspace de Zephyr (`west`) y el Zephyr SDK.

```sh
west build -b frdm_mcxn947/mcxn947/cpu0 .
```

o desde VS Code con la extensión MCUXpresso (preset `build`).

El overlay `boards/frdm_mcxn947_mcxn947_cpu0.overlay` habilita SW3 y el LED azul, que la tarjeta
deja deshabilitados por defecto (P1_2, el pin del LED azul, también es el D6 del header Arduino).

## Probar

Abre el puerto serie de la MCU-Link a **115200 8N1**. Al arrancar se imprime la versión y la
lista de comandos; escribe por ejemplo `ON`, `azul` o `color` y presiona Enter.

## Estructura

```
VERSION                Versión de la app (0.0.0-local; CI la reescribe en cada release)
src/main.c             Tareas, ISRs, GPIO y UART (depende del hardware)
src/rgb_led.[ch]       Estado del LED RGB y colores (sin hardware, testeable)
src/led_cmd.[ch]       Parseo de comandos y editor de línea (sin hardware, testeable)
tests/led_cmd/         Unit tests con ztest
boards/*.overlay       Habilita SW3 y el LED azul
.github/workflows/     CI, releases y validación del título de PR
scripts/               set-version.sh y build-release.sh (usados por semantic-release)
.releaserc.json        Configuración de semantic-release
```

## Unit tests

Los tests usan **ztest** y se ejecutan con **twister** en `native_sim` (Zephyr compilado como
programa de Linux, sin la tarjeta). Requieren Linux o WSL:

```sh
west twister --testsuite-root tests --platform native_sim/native/64 --inline-logs
```

## CI (GitHub Actions)

Cada push y pull request a `main` o `developer` ejecuta dos jobs:

| Job          | Qué hace                                                        | Artefacto            |
|--------------|-----------------------------------------------------------------|----------------------|
| `unit-tests` | Corre los tests de `tests/` con twister en `native_sim/native/64` | `twister-results`    |
| `build`      | Compila el firmware para `frdm_mcxn947/mcxn947/cpu0`            | `firmware-frdm_mcxn947` (`.elf`/`.bin`/`.hex`) |

La revisión de Zephyr está fijada en `west.yml` para que el CI use la misma versión que el
workspace local. Para actualizar Zephyr, cambia `revision` y corre `west update`.

## Versionado (semantic-release)

Las versiones se calculan solas a partir de los mensajes de commit, con
[Conventional Commits](https://www.conventionalcommits.org/es/v1.0.0/):

| Commit (título del PR)              | Efecto en la versión      |
|-------------------------------------|---------------------------|
| `fix: ...`, `perf: ...`, `refactor: ...` | patch: 1.2.**3**     |
| `feat: ...`                         | minor: 1.**3**.0          |
| `feat!: ...` o `BREAKING CHANGE:` en el cuerpo | major: **2**.0.0 |
| `docs:`, `test:`, `ci:`, `build:`, `chore:`, `style:` | sin release |

| Rama        | Tipo de release | Ejemplo de tag   |
|-------------|-----------------|------------------|
| `developer` | pre-release     | `v1.3.0-dev.2`   |
| `main`      | estable         | `v1.3.0`         |

Cada release crea un **tag** y un **GitHub Release** con las notas de cambios y el firmware
(`.elf`, `.bin`, `.hex`) compilado con esa versión. El firmware imprime su versión al
arrancar (`TestMCXN947_Zephyr_LED v1.3.0`); los builds locales muestran `0.0.0-local`,
el valor del archivo `VERSION` del repo. En CI, `scripts/set-version.sh` lo reescribe
antes de compilar el release.

semantic-release **no hace commits** en `main` ni en `developer` (están protegidas): el
historial de cambios vive en la página de Releases de GitHub.

## Flujo de ramas

```
feature/<nombre> ──PR──► developer ──PR──► main
                    (CI)              (CI)
```

- `main`: versión estable (releases). Protegida.
- `developer`: integración; siempre debe compilar y pasar los tests. Protegida.
- `feature/<nombre>` / `fix/<nombre>`: ramas de trabajo, se crean desde `developer`.

`main` y `developer` no aceptan push directo: los cambios entran solo por pull request, con los
checks `Unit tests (ztest en native_sim)` y `Build firmware (frdm_mcxn947/mcxn947/cpu0)` en verde.

| PR                          | Cómo mergear                         |
|-----------------------------|--------------------------------------|
| `feature/*` → `developer`   | **Squash and merge** (el título del PR, en formato Conventional Commits, es el commit) |
| `developer` → `main`        | **Create a merge commit** (conserva los commits para calcular la versión; `main` solo lo permite) |
| `main` → `developer` (tras cada release estable) | **Create a merge commit** |

Después de cada release estable, el job de release deja en su *Summary* un enlace para abrir el PR
`main` → `developer`. Mérgealo **antes** de integrar nuevas features en `developer`: como las dos
ramas exigen estar al día con su destino, si `developer` avanza primero el PR quedará desactualizado
y no se puede actualizar (habría que hacer push a `main`).

```sh
git switch developer && git pull
git switch -c feature/mi-cambio
# ... cambios y commits ...
git push -u origin feature/mi-cambio
gh pr create --base developer --title "feat: descripción del cambio"
```

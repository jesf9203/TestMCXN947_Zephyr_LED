# TestMCXN947_Zephyr_LED

[![CI](https://github.com/jesf9203/TestMCXN947_Zephyr_LED/actions/workflows/ci.yml/badge.svg)](https://github.com/jesf9203/TestMCXN947_Zephyr_LED/actions/workflows/ci.yml)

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
- La lógica de comandos (`src/led_cmd.c`) no depende del hardware, así que se prueba con unit tests.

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

## Estructura

```
VERSION                Versión de la app (0.0.0-local; CI la reescribe en cada release)
src/main.c             Tareas, ISRs, GPIO y UART (depende del hardware)
src/led_cmd.[ch]       Parseo de ON/OFF y editor de línea (sin hardware, testeable)
tests/led_cmd/         Unit tests con ztest
boards/*.overlay       Habilita SW3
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

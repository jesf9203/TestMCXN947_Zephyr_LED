/*
 * Reloj funcional del TSI (touch pad) en MCXN947.
 *
 * El driver TSI de Zephyr (input_mcux_tsi) solo habilita el gate del reloj
 * (CLOCK_EnableClock(kCLOCK_Tsi)) en MCXN, pero nunca selecciona la fuente en
 * SYSCON->TSICLKSEL. Sin fuente, el TSI no completa escaneos: la calibración y
 * la detección de toques no funcionan.
 *
 * Se replica la configuración del ejemplo oficial tsi_v6/self_cap del
 * MCUXpresso SDK para frdmmcxn947: clk_in (cristal de 24 MHz, que board.c ya
 * inicializa) con divisor 1. Se ejecuta en PRE_KERNEL_2, antes de que el
 * driver TSI se inicialice (POST_KERNEL).
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/init.h>
#include <zephyr/devicetree.h>
#include <fsl_clock.h>

#if DT_NODE_HAS_STATUS_OKAY(DT_NODELABEL(tsi0))

static int tsi_clock_init(void)
{
	/* Mismo orden que el ejemplo del SDK: fuente y luego divisor. */
	CLOCK_AttachClk(kCLK_IN_to_TSI);
	CLOCK_SetClkDiv(kCLOCK_DivTsiClk, 1U);
	return 0;
}

SYS_INIT(tsi_clock_init, PRE_KERNEL_2, 0);

#endif

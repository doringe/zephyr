/*
 * Copyright (c) 2026 ICP project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>

#include <cmsis_core.h>

void z_arm_platform_init(void)
{
	/*
	 * Use the normal exception vector address range (0x0-0x1C).
	 */
	unsigned int sctlr = __get_SCTLR();

	sctlr &= ~SCTLR_V_Msk;
	__set_SCTLR(sctlr);

	/*
	 * TODO(SSDK): any D9-specific R5 bring-up the SSDK FreeRTOS BSP does
	 * before the C runtime (clock/PLL gating, cache/TCM enable, peripheral
	 * resets). On real silicon the safety bootloader (DIL2) has usually
	 * already done this, so keep it minimal until proven otherwise.
	 */
}

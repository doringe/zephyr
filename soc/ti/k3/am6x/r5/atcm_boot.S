/*
 * Copyright (c) 2026 ICP Project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief AM64x R5F ATCM bootstrap for DDR-resident Zephyr images
 *
 * TI K3 remoteproc starts the R5 from ATCM address 0x0.  A Zephyr image linked
 * to DDR therefore needs a small executable region in rom_start/ATCM that maps
 * DDR as executable before branching to the regular Zephyr reset path.
 */

#include <zephyr/toolchain.h>
#include <zephyr/linker/sections.h>
#include <zephyr/arch/cpu.h>

_ASM_FILE_PROLOGUE

#define AM64X_R5_DDR_BASE	0xa0000000
#define AM64X_R5_BTCM_BASE	0x41010000

#define AM64X_R5_ATTR_RWX_CACHEABLE	0x0000010b
#define AM64X_R5_ATTR_RWX_NOCACHE	0x00000108
#define AM64X_R5_ATTR_DEVICE_XN		0x00001110

#define AM64X_R5_SIZE_1G_ENABLE		0x0000003b
#define AM64X_R5_SIZE_32K_ENABLE	0x0000001d
#define AM64X_R5_SIZE_64K_ENABLE	0x0000001f
#define AM64X_R5_SIZE_16M_ENABLE	0x0000002f

.extern z_arm_reset

	.section .am64x_r5_atcm_boot, "ax", %progbits
	.align 2
	.global am64x_r5_atcm_reset
	.type am64x_r5_atcm_reset, %function
am64x_r5_atcm_reset:
	/* Region 0: low peripheral window as device/XN, including the ATCM alias. */
	mov	r0, #0
	ldr	r1, =0x00000000
	ldr	r2, =AM64X_R5_ATTR_DEVICE_XN
	ldr	r3, =AM64X_R5_SIZE_1G_ENABLE
	bl	am64x_r5_atcm_region

	/* Region 1: ATCM 0x0, overrides region 0 and stays executable. */
	mov	r0, #1
	ldr	r1, =0x00000000
	ldr	r2, =AM64X_R5_ATTR_RWX_CACHEABLE
	ldr	r3, =AM64X_R5_SIZE_32K_ENABLE
	bl	am64x_r5_atcm_region

	/* Region 2: BTCM. */
	mov	r0, #2
	ldr	r1, =AM64X_R5_BTCM_BASE
	ldr	r2, =AM64X_R5_ATTR_RWX_CACHEABLE
	ldr	r3, =AM64X_R5_SIZE_64K_ENABLE
	bl	am64x_r5_atcm_region

	/* Region 3: Linux remoteproc carveout window, executable and non-cacheable. */
	mov	r0, #3
	ldr	r1, =AM64X_R5_DDR_BASE
	ldr	r2, =AM64X_R5_ATTR_RWX_NOCACHE
	ldr	r3, =AM64X_R5_SIZE_16M_ENABLE
	bl	am64x_r5_atcm_region

	/*
	 * Enable the MPU before the DDR branch. Later Zephyr startup preserves this
	 * bootstrap map and layers any additional regions on top from C.
	 */
	mrc	p15, 0, r0, c1, c0, 0
	orr	r0, r0, #SCTLR_MPU_ENABLE
	mcr	p15, 0, r0, c1, c0, 0
	dsb
	isb

	ldr	r0, =z_arm_reset
	bx	r0

am64x_r5_atcm_region:
	mcr	p15, 0, r0, c6, c2, 0
	mov	r12, #0
	mcr	p15, 0, r12, c6, c1, 2
	mcr	p15, 0, r1, c6, c1, 0
	mcr	p15, 0, r2, c6, c1, 4
	mcr	p15, 0, r3, c6, c1, 2
	bx	lr

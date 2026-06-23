/* SPDX-License-Identifier: Apache-2.0
 *
 * Copyright (c) 2026 ICP project
 */

#include <zephyr/kernel.h>
#include <zephyr/arch/arm/mpu/arm_mpu.h>

/*
 * Region bases reflect the CONFIRMED D9340 R5 safety map from SSDK
 * boards/jd9_ref/safety/configs/mpu_cfg.c:
 *   - R5 image RAM: reserved DDR window @ 0x37200000 (CONFIG_MEM_BASE),
 *     covered by the DDR background region (0x30000000 base).
 *   - APB peripheral + GIC window at R5-view 0xf0000000 (UART @ 0xf04d0000,
 *     GIC1 @ 0xf5400000).
 *   - PCIe1 (0x10000000) / PCIe2 (0x20000000), 256M each, and OSPI1 indirect
 *     space (0x07fffe00), all device memory and all OUTSIDE the DDR
 *     background, so each needs its own region.
 *
 * Not mapped here (inter-core / RPMSG features, add when implemented):
 *   - logbuf  (SEC_MEMBASE,                  size 0x200000, non-cacheable)
 *   - ramoops (SEC_MEMBASE + 0x200000,       size 0x100000, non-cacheable)
 *   - safety<->AP shared (SAF_AP1_MEMBASE,   strongly-ordered)
 *   SEC_MEMBASE / SAF_AP1_MEMBASE come from the SSDK image_cfg.h.
 *
 * Zephyr also derives per-thread/-device MPU regions dynamically, so this
 * static set only provides the fixed background + device windows.
 */

#define MPUTYPE_READ_ONLY_PRIV \
	{ \
		.rasr = (P_RO_U_RO_Msk \
				| (5 << MPU_RASR_TEX_Pos) \
				| MPU_RASR_B_Msk) \
	}

#define MPUTYPE_PRIV_WBWACACHE_XN \
	{ \
		.rasr = (P_RW_U_NA_Msk \
				| (5 << MPU_RASR_TEX_Pos) \
				| MPU_RASR_B_Msk \
				| MPU_RASR_XN_Msk) \
	}

#define MPUTYPE_PRIV_DEVICE \
	{ \
		.rasr = (P_RW_U_NA_Msk \
				| (2 << MPU_RASR_TEX_Pos)) \
	}

extern uint32_t _image_rom_end_order;
static const struct arm_mpu_region mpu_regions[] = {
	/* DDR background covering the R5 safety image window @ 0x37200000. */
	MPU_REGION_ENTRY("SRAM_PRIV",
			0x30000000,
			REGION_2G,
			MPUTYPE_PRIV_WBWACACHE_XN),

	MPU_REGION_ENTRY("SRAM",
			0x30000000,
			((uint32_t)&_image_rom_end_order),
			MPUTYPE_READ_ONLY_PRIV),

	/* APB peripheral + GIC window (R5-view 0xf0000000, top 256M). */
	MPU_REGION_ENTRY("REGISTERS",
			0xf0000000,
			REGION_256M,
			MPUTYPE_PRIV_DEVICE),

	/* PCIe1 controller window. */
	MPU_REGION_ENTRY("PCIE1",
			0x10000000,
			REGION_256M,
			MPUTYPE_PRIV_DEVICE),

	/* PCIe2 controller window. */
	MPU_REGION_ENTRY("PCIE2",
			0x20000000,
			REGION_256M,
			MPUTYPE_PRIV_DEVICE),

	/* OSPI1 indirect address space. */
	MPU_REGION_ENTRY("OSPI1",
			0x07fffe00,
			REGION_512B,
			MPUTYPE_PRIV_DEVICE),
};

const struct arm_mpu_config mpu_config = {
	.num_regions = ARRAY_SIZE(mpu_regions),
	.mpu_regions = mpu_regions,
};

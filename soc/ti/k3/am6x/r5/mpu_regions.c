/*
 * Copyright (c) 2026 ICP Project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/arch/arm/mpu/arm_mpu.h>
#include <zephyr/arch/arm/cortex_a_r/mpu.h>
#include <zephyr/sys/util.h>

/*
 * AM64x R5F uses the ARMv7-R MPU model, so regions must be power-of-two sized
 * and aligned to their size.
 *
 * PERIPH must cover DMASS secure-proxy (0x4a400000 RT/SCFG, 0x4d000000 data)
 * as well as CPSW/Ringacc (0x08xxxxxx, 0x48xxxxxx). 1 GB (0x0..0x3fffffff)
 * stops below 0x4a000000 and causes R5 MMIO hangs on TISCI.
 *
 * DDR is first configured by the ATCM boot stub (atcm_boot.S) before the DDR
 * jump.  This table keeps the same fixed regions when z_arm_mpu_init()
 * reprograms and clears the MPU during normal Zephyr startup.
 */
#define AM64X_R5_DDR_BASE	0xa0000000UL
#define AM64X_R5_PERIPH_BASE	0x00000000UL
#define AM64X_R5_BTCM_BASE	0x41010000UL

#define AM64X_R5_ATTR_RWX_CACHEABLE \
	(MPU_RASR_TEX_Msk | MPU_RASR_C_Msk | MPU_RASR_B_Msk | (1U << MPU_RASR_AP_Pos))

#define AM64X_R5_ATTR_RWX_NOCACHE \
	(MPU_RASR_TEX_Msk | (1U << MPU_RASR_AP_Pos))

#define AM64X_R5_ATTR_DEVICE_XN \
	((2U << MPU_RASR_TEX_Pos) | MPU_RASR_XN_Msk | (1U << MPU_RASR_AP_Pos))

#define REGION_RWX_CACHEABLE_ATTR \
	((struct arm_mpu_region_attr){ \
		.rasr = AM64X_R5_ATTR_RWX_CACHEABLE, \
	})

#define REGION_RWX_NON_CACHEABLE_ATTR \
	((struct arm_mpu_region_attr){ \
		.rasr = AM64X_R5_ATTR_RWX_NOCACHE, \
	})

#define REGION_DEVICE_XN_ATTR \
	((struct arm_mpu_region_attr){ \
		.rasr = AM64X_R5_ATTR_DEVICE_XN, \
	})

static const struct arm_mpu_region mpu_regions[] = {
	{
		.name = "PERIPH",
		.base = AM64X_R5_PERIPH_BASE,
		.size = REGION_2G,
		.attr = REGION_DEVICE_XN_ATTR,
	},
	{
		.name = "ATCM",
		.base = AM64X_R5_PERIPH_BASE,
		.size = REGION_32K,
		.attr = REGION_RWX_CACHEABLE_ATTR,
	},
	{
		.name = "BTCM",
		.base = AM64X_R5_BTCM_BASE,
		.size = REGION_64K,
		.attr = REGION_RWX_CACHEABLE_ATTR,
	},
	{
		.name = "DDR",
		.base = AM64X_R5_DDR_BASE,
		.size = REGION_16M,
		.attr = REGION_RWX_NON_CACHEABLE_ATTR,
	},
};

const struct arm_mpu_config mpu_config = {
	.num_regions = ARRAY_SIZE(mpu_regions),
	.mpu_regions = mpu_regions,
};

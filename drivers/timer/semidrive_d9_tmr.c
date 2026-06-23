/*
 * Copyright (c) 2026 ICP project
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * SemiDrive D9 (D9340) Cortex-R5 system timer.
 *
 * Tick source: one sdrv_tmr channel in periodic auto-reload mode, raising an
 * overflow interrupt every CYCLES_PER_TICK counts (tickful operation).
 * Cycle source: the SemiDrive system counter (syscnt), a free-running 64-bit
 * up-counter, used for sys_clock_cycle_get_*().
 *
 * Register layout mirrors the vendor SSDK drivers
 * (drivers/kunlun/tmr/sdrv_tmr.c and drivers/kunlun/syscnt/sdrv_syscnt.c).
 */

#define DT_DRV_COMPAT semidrive_d9_tmr

#include <zephyr/arch/cpu.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/sys_clock.h>
#include <zephyr/sys/util.h>
#include <zephyr/drivers/timer/system_timer.h>

/* sdrv_tmr (tick) */
#define TMR_BASE		DT_INST_REG_ADDR_BY_NAME(0, tmr)
#define TMR_IRQ			DT_INST_IRQN(0)
#define TMR_FREQ		DT_INST_PROP(0, clock_frequency)

/* syscnt (cycle counter) */
#define SYSCNT_RW_BASE		DT_INST_REG_ADDR_BY_NAME(0, syscnt_rw)
#define SYSCNT_RO_BASE		DT_INST_REG_ADDR_BY_NAME(0, syscnt_ro)
#define SYSCNT_FREQ		DT_INST_PROP(0, syscnt_frequency)

#define TICKS_PER_SEC		CONFIG_SYS_CLOCK_TICKS_PER_SEC
#define CYCLES_PER_TICK		(TMR_FREQ / TICKS_PER_SEC)

/* sdrv_tmr register offsets */
#define TMR_STA			0x00	/* status (write 1 to clear) */
#define TMR_STA_EN		0x04	/* status (latched) enable */
#define TMR_SIG_EN		0x08	/* interrupt signal enable */
#define TMR_CLK_CFG		0x20	/* [15:0] div, [17:16] src sel */
#define TMR_CNT_CFG		0x24	/* per-channel reload bit */
#define TMR_CNT_OVF(id)		(0x28 + (id) * 4)
#define TMR_CNT_VAL(id)		(0x40 + (id) * 4)

#define TMR_CH			0			/* channel 0 */
#define TMR_OVF_BIT		(8 + TMR_CH)		/* STA: counter overflow */
#define TMR_RLD_BIT		(TMR_CH)		/* CNT_CFG: auto reload */
#define TMR_CLK_SEL_SHIFT	16
#define TMR_CLK_LF		2			/* SDRV_TMR_LF_CLK */

/* syscnt register offsets */
#define SYSCNT_CNTCR		0x00			/* RW control */
#define SYSCNT_CNTCR_EN		BIT(0)
#define SYSCNT_CNTCVL_READ	0x00			/* RO low */
#define SYSCNT_CNTCVU_READ	0x04			/* RO high */

BUILD_ASSERT(SYSCNT_FREQ == CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC,
	     "syscnt-frequency must match CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC");

BUILD_ASSERT((TMR_FREQ % TICKS_PER_SEC) == 0,
	     "sdrv_tmr clock must be divisible by the tick rate");

static void d9_tmr_isr(const void *arg)
{
	ARG_UNUSED(arg);

	/* Acknowledge: read-modify-write-1-to-clear the pending status. */
	uint32_t sta = sys_read32(TMR_BASE + TMR_STA);

	sys_write32(sta, TMR_BASE + TMR_STA);

	if (sta & BIT(TMR_OVF_BIT)) {
		sys_clock_announce(1);
	}
}

void sys_clock_set_timeout(int32_t ticks, bool idle)
{
	/* Tickful operation: the periodic tick is fixed, nothing to do. */
	ARG_UNUSED(ticks);
	ARG_UNUSED(idle);
}

uint32_t sys_clock_elapsed(void)
{
	/* Tickful operation: time is announced one tick at a time. */
	return 0;
}

uint32_t sys_clock_cycle_get_32(void)
{
	return sys_read32(SYSCNT_RO_BASE + SYSCNT_CNTCVL_READ);
}

uint64_t sys_clock_cycle_get_64(void)
{
	uint32_t low, low_prev, high;

	/* Read low/high/low to guard against a roll-over between reads. */
	low = sys_read32(SYSCNT_RO_BASE + SYSCNT_CNTCVL_READ);
	do {
		low_prev = low;
		high = sys_read32(SYSCNT_RO_BASE + SYSCNT_CNTCVU_READ);
		low = sys_read32(SYSCNT_RO_BASE + SYSCNT_CNTCVL_READ);
	} while (low_prev > low);

	return ((uint64_t)high << 32) | low;
}

static int sys_clock_driver_init(void)
{
	uint32_t reg;

	/* Enable the free-running system counter (cycle source). */
	reg = sys_read32(SYSCNT_RW_BASE + SYSCNT_CNTCR);
	sys_write32(reg | SYSCNT_CNTCR_EN, SYSCNT_RW_BASE + SYSCNT_CNTCR);

	/* sdrv_tmr: select the LF clock source, divider 1. */
	sys_write32((TMR_CLK_LF << TMR_CLK_SEL_SHIFT) | 1U,
		    TMR_BASE + TMR_CLK_CFG);

	/* Periodic overflow value = one tick worth of counts. */
	sys_write32(CYCLES_PER_TICK, TMR_BASE + TMR_CNT_OVF(TMR_CH));

	/* Auto-reload (periodic) for the channel -> starts counting. */
	reg = sys_read32(TMR_BASE + TMR_CNT_CFG);
	sys_write32(reg | BIT(TMR_RLD_BIT), TMR_BASE + TMR_CNT_CFG);

	/* Enable the channel overflow interrupt (latched status + signal). */
	reg = sys_read32(TMR_BASE + TMR_STA_EN);
	sys_write32(reg | BIT(TMR_OVF_BIT), TMR_BASE + TMR_STA_EN);
	reg = sys_read32(TMR_BASE + TMR_SIG_EN);
	sys_write32(reg | BIT(TMR_OVF_BIT), TMR_BASE + TMR_SIG_EN);

	IRQ_CONNECT(TMR_IRQ, 0, d9_tmr_isr, 0, 0);
	irq_enable(TMR_IRQ);

	return 0;
}

SYS_INIT(sys_clock_driver_init, PRE_KERNEL_2,
	 CONFIG_SYSTEM_CLOCK_INIT_PRIORITY);

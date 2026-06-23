.. _myd_jd9340:

MYIR MYD-JD9340 (SemiDrive D9340, Cortex-R5)
############################################

Overview
********

The MYIR MYD-JD9340 development board is built on the SemiDrive D9340 SoC
(4x Cortex-A55 application cores + 2x Cortex-R5 dual-core-lockstep safety
island). This Zephyr port targets the **Cortex-R5 safety island**; the A55
side is expected to keep running Linux.

.. warning::

   **Skeleton port - not yet verified on real hardware.**

   The memory map, UART, interrupt controller, system timer and load address
   are all CONFIRMED from the SSDK ``boards/jd9_ref/safety`` (D9340 reference
   board, R5 safety domain). The image links at the real load address
   ``0x37200000`` with a working system clock (``sdrv_tmr`` tick + ``syscnt``
   cycles). Remaining before it can run: package/flash ``zephyr.bin`` through
   the vendor boot flow and validate on hardware.

Confirmed hardware values (from SSDK ``boards/jd9_ref/safety``)
**************************************************************

* R5 image load base = ``0x37200000`` (CONFIG_MEM_BASE, reserved DDR window,
  size 0x10000000); DDR R5-view base 0x30000000.
* APB peripheral window R5-view ``0xf0000000``; R5 TCM ``0x004b0000``.
* Console UART = UART10 (MYIR) @ ``0xf04d0000``, DesignWare/ns16550,
  reg-shift 2, 80 MHz, 115200 8N1, IRQ 57 (= GIC_SPI 25). The jd9_ref
  reference console is UART3 @ ``0xf0110000`` / IRQ 50 (fallback).
* Interrupt controller = GICv2, GIC1 @ ``0xf5400000`` (INT_BASE = GIC1_BASE);
  GICD ``0xf5401000`` / GICC ``0xf5402000``.
* System counter (SDRV_SYSCNT) = 3 MHz; alt TIMER2 = 24 MHz.

Build (pure CMake, no west)
***************************

Uses Zephyr SDK 0.16.9 (Zephyr 3.7.2 hard-locks ``0.16...<0.17``) and the
out-of-tree CMSIS module:

.. code-block:: console

   cd <zephyr>
   ZEPHYR_BASE=<zephyr> \
   ZEPHYR_TOOLCHAIN_VARIANT=zephyr \
   ZEPHYR_SDK_INSTALL_DIR=<sdk-0.16.9> \
   cmake -GNinja -B build -DBOARD=myd_jd9340 \
     -DZEPHYR_MODULES=<icp>/cmsis -S samples/hello_world
   cmake --build build

System timer (implemented)
**************************

``drivers/timer/semidrive_d9_tmr.c`` (compatible ``semidrive,d9-tmr``):

* Tick: ``sdrv_tmr`` (TIMER2 @ 0xf0190000, 24 MHz, LF clock) channel 0 in
  periodic auto-reload mode, overflow IRQ = GIC_SPI 196 (INTID 228), tickful
  at ``CONFIG_SYS_CLOCK_TICKS_PER_SEC`` (1 kHz).
* Cycles: ``syscnt`` free-running 64-bit counter (RO @ 0xf1400000, RW @
  0xf1410000), 3 MHz = ``CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC``.

Boot / flash flow
*****************

The SSDK build produces ``boards/jd9_ref/build/ref/gcc/safety/safety.bin``.
The secure/DIL bootloader loads the safety image into DDR at ``0x37200000``
and releases the R5 safety core via the reset generator signal
``rstsig_cr5_saf`` (``boards/jd9_ref/safety/configs/rstgen_cfg.h``). To run
Zephyr: build ``zephyr.bin`` (already linked at ``0x37200000``, ENTRY
``_start``), substitute it for ``safety.bin`` in the partition/image package
(``lib/partition`` + ``tools/sdtools``), flash via the vendor ``dloader``, and
the bootloader will start Zephyr on the R5.

Remaining Phase B work
**********************

#. **Package + flash** ``zephyr.bin`` in place of ``safety.bin`` and bring it
   up on real hardware (vendor tooling, board in hand).
#. **MPU tuning** -> ``soc/semidrive/d9/arm_mpu_regions.c`` currently provides
   a DDR background + the 0xf0000000 peripheral window. Add the PCIe device
   windows (0x10000000 / 0x20000000) and RO/strong-ordered ranges from
   ``boards/jd9_ref/safety/configs/mpu_cfg.c`` if needed at bring-up.
#. **HW validation** -> confirm UART10 vs UART3 routing on the actual MYIR
   board; the app note says UART10 but the SemiDrive reference uses UART3.

First milestone
***************

``hello_world`` printing ``Hello World! myd_jd9340`` over the R5 debug UART on
real hardware.

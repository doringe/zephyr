/*
 * Copyright (c) 2026 ICP Project
 * SPDX-License-Identifier: Apache-2.0
 *
 * Shell backend over DDR shared memory (sys_winstream).
 * Linux reads/writes the same physical addresses via /dev/mem.
 */

#ifndef ZEPHYR_INCLUDE_SHELL_SHMEM_H_
#define ZEPHYR_INCLUDE_SHELL_SHMEM_H_

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/winstream.h>

#ifdef __cplusplus
extern "C" {
#endif

extern const struct shell_transport_api shell_shmem_transport_api;

/** Shell transport using two winstream regions (rx from Linux, tx to Linux). */
struct shell_shmem {
	shell_transport_handler_t shell_handler;
	void *shell_context;
	struct sys_winstream *ws_rx;
	struct sys_winstream *ws_tx;
	uint32_t read_seqno;
	struct k_timer timer;
};

#define SHELL_SHMEM_DEFINE(_name)                              \
	static struct shell_shmem _name##_shell_shmem;         \
	struct shell_transport _name = {                       \
		.api = &shell_shmem_transport_api,              \
		.ctx = (struct shell_shmem *)&_name##_shell_shmem, \
	}

const struct shell *shell_backend_shmem_get_ptr(void);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_INCLUDE_SHELL_SHMEM_H_ */

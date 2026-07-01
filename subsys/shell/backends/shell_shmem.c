/*
 * Copyright (c) 2026 ICP Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/shell/shell_shmem.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(shell_shmem);

#if !DT_HAS_CHOSEN(zephyr_shell_shmem_rx) || !DT_HAS_CHOSEN(zephyr_shell_shmem_tx)
#error "Shell shmem backend requires chosen zephyr,shell-shmem-rx and zephyr,shell-shmem-tx"
#endif

#define RX_NODE   DT_CHOSEN(zephyr_shell_shmem_rx)
#define TX_NODE   DT_CHOSEN(zephyr_shell_shmem_tx)
#define POLL_MS   CONFIG_SHELL_BACKEND_SHMEM_POLL_INTERVAL

SHELL_SHMEM_DEFINE(shell_transport_shmem);
SHELL_DEFINE(shell_shmem, CONFIG_SHELL_BACKEND_SHMEM_PROMPT,
	     &shell_transport_shmem,
	     CONFIG_SHELL_BACKEND_SHMEM_LOG_MESSAGE_QUEUE_SIZE,
	     CONFIG_SHELL_BACKEND_SHMEM_LOG_MESSAGE_QUEUE_TIMEOUT,
	     SHELL_FLAG_OLF_CRLF);

static void timer_handler(struct k_timer *timer)
{
	const struct shell_shmem *sh = k_timer_user_data_get(timer);

	if (sh->shell_handler && sh->shell_context) {
		sh->shell_handler(SHELL_TRANSPORT_EVT_RX_RDY, sh->shell_context);
	}
}

static int init(const struct shell_transport *transport,
		const void *config,
		shell_transport_handler_t evt_handler,
		void *context)
{
	struct shell_shmem *sh = transport->ctx;

	ARG_UNUSED(config);

	sh->shell_handler = evt_handler;
	sh->shell_context = context;
	sh->read_seqno = 0;

	sh->ws_rx = sys_winstream_init((void *)DT_REG_ADDR(RX_NODE), DT_REG_SIZE(RX_NODE));
	sh->ws_tx = sys_winstream_init((void *)DT_REG_ADDR(TX_NODE), DT_REG_SIZE(TX_NODE));

	k_timer_init(&sh->timer, timer_handler, NULL);
	k_timer_user_data_set(&sh->timer, sh);
	k_timer_start(&sh->timer, K_MSEC(POLL_MS), K_MSEC(POLL_MS));

	LOG_INF("shell shmem rx=0x%x tx=0x%x", (unsigned int)DT_REG_ADDR(RX_NODE),
		(unsigned int)DT_REG_ADDR(TX_NODE));

	return 0;
}

static int uninit(const struct shell_transport *transport)
{
	struct shell_shmem *sh = transport->ctx;

	k_timer_stop(&sh->timer);

	return 0;
}

static int enable(const struct shell_transport *transport, bool blocking)
{
	ARG_UNUSED(transport);
	ARG_UNUSED(blocking);

	return 0;
}

static int write(const struct shell_transport *transport,
		 const void *data, size_t length, size_t *cnt)
{
	struct shell_shmem *sh = transport->ctx;

	sys_winstream_write(sh->ws_tx, data, length);
	*cnt = length;

	return 0;
}

static int read(const struct shell_transport *transport,
		void *data, size_t length, size_t *cnt)
{
	struct shell_shmem *sh = transport->ctx;
	uint32_t res;

	res = sys_winstream_read(sh->ws_rx, &sh->read_seqno, data, length);
	*cnt = res;

	return 0;
}

const struct shell_transport_api shell_shmem_transport_api = {
	.init = init,
	.uninit = uninit,
	.enable = enable,
	.write = write,
	.read = read,
};

static int enable_shell_shmem(void)
{
	bool log_backend = CONFIG_SHELL_BACKEND_SHMEM_INIT_LOG_LEVEL > 0;
	uint32_t level = (CONFIG_SHELL_BACKEND_SHMEM_INIT_LOG_LEVEL > LOG_LEVEL_DBG) ?
			 CONFIG_LOG_MAX_LEVEL : CONFIG_SHELL_BACKEND_SHMEM_INIT_LOG_LEVEL;
	static const struct shell_backend_config_flags cfg_flags =
		SHELL_DEFAULT_BACKEND_CONFIG_FLAGS;

	shell_init(&shell_shmem, NULL, cfg_flags, log_backend, level);

	return 0;
}

SYS_INIT(enable_shell_shmem, POST_KERNEL, 0);

const struct shell *shell_backend_shmem_get_ptr(void)
{
	return &shell_shmem;
}

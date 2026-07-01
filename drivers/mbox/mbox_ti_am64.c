/*
 * Copyright (c) 2026 ICP Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/mbox.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/sys_io.h>
#include <string.h>

#define LOG_LEVEL CONFIG_MBOX_LOG_LEVEL
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(mbox_ti_am64);

#define DT_DRV_COMPAT ti_am64_mailbox

#define TI_AM64_MBOX_MAX_CHANNELS 2U
#define TI_AM64_MBOX_TX_CHANNEL   0U
#define TI_AM64_MBOX_RX_CHANNEL   1U

#define MAILBOX_MESSAGE(m)              (0x040U + (4U * (m)))
#define MAILBOX_FIFOSTATUS(m)           (0x080U + (4U * (m)))
#define MAILBOX_MSGSTATUS(m)            (0x0c0U + (4U * (m)))
#define MAILBOX_IRQSTATUS(user)         (0x104U + (0x10U * (user)))
#define MAILBOX_IRQENABLE(user)         (0x108U + (0x10U * (user)))
#define MAILBOX_IRQENABLE_CLR(user)     (0x10cU + (0x10U * (user)))

#define MAILBOX_IRQ_NEWMSG(fifo)        BIT(2U * (fifo))

struct ti_am64_mbox_config {
	uintptr_t base;
	uint8_t tx_fifo;
	uint8_t rx_fifo;
	uint8_t user_id;
};

struct ti_am64_mbox_data {
	mbox_callback_t cb[TI_AM64_MBOX_MAX_CHANNELS];
	void *user_data[TI_AM64_MBOX_MAX_CHANNELS];
	bool enabled[TI_AM64_MBOX_MAX_CHANNELS];
};

static inline uint32_t ti_am64_mbox_read(const struct ti_am64_mbox_config *cfg, uint32_t reg)
{
	return sys_read32(cfg->base + reg);
}

static inline void ti_am64_mbox_write(const struct ti_am64_mbox_config *cfg, uint32_t reg,
				      uint32_t value)
{
	sys_write32(value, cfg->base + reg);
}

static void ti_am64_mbox_clear_rx_irq(const struct ti_am64_mbox_config *cfg)
{
	const uint32_t rx_bit = MAILBOX_IRQ_NEWMSG(cfg->rx_fifo);

	ti_am64_mbox_write(cfg, MAILBOX_IRQSTATUS(cfg->user_id), rx_bit);
	(void)ti_am64_mbox_read(cfg, MAILBOX_IRQSTATUS(cfg->user_id));
}

static void ti_am64_mbox_drain_rx_fifo(const struct ti_am64_mbox_config *cfg)
{
	while (ti_am64_mbox_read(cfg, MAILBOX_MSGSTATUS(cfg->rx_fifo)) != 0U) {
		(void)ti_am64_mbox_read(cfg, MAILBOX_MESSAGE(cfg->rx_fifo));
	}
}

static bool ti_am64_mbox_rx_pending(const struct ti_am64_mbox_config *cfg)
{
	const uint32_t rx_bit = MAILBOX_IRQ_NEWMSG(cfg->rx_fifo);
	uint32_t status;

	if (ti_am64_mbox_read(cfg, MAILBOX_MSGSTATUS(cfg->rx_fifo)) != 0U) {
		return true;
	}

	status = ti_am64_mbox_read(cfg, MAILBOX_IRQSTATUS(cfg->user_id));
	status &= ti_am64_mbox_read(cfg, MAILBOX_IRQENABLE(cfg->user_id));

	return (status & rx_bit) != 0U;
}

static void ti_am64_mbox_isr(const struct device *dev)
{
	const struct ti_am64_mbox_config *cfg = dev->config;
	struct ti_am64_mbox_data *data = dev->data;
	uint32_t pending_ids = 0U;
	static uint32_t isr_msg_ids;
	struct mbox_msg msg;

	if (!ti_am64_mbox_rx_pending(cfg)) {
		return;
	}

	while (ti_am64_mbox_read(cfg, MAILBOX_MSGSTATUS(cfg->rx_fifo)) != 0U) {
		uint32_t id = ti_am64_mbox_read(cfg, MAILBOX_MESSAGE(cfg->rx_fifo));

		if (id <= 1U) {
			pending_ids |= BIT(id);
		}
	}

	ti_am64_mbox_clear_rx_irq(cfg);

	if (data->enabled[TI_AM64_MBOX_RX_CHANNEL] && data->cb[TI_AM64_MBOX_RX_CHANNEL]) {
		isr_msg_ids = pending_ids;
		msg.data = &isr_msg_ids;
		msg.size = sizeof(isr_msg_ids);
		data->cb[TI_AM64_MBOX_RX_CHANNEL](dev, TI_AM64_MBOX_RX_CHANNEL,
						  data->user_data[TI_AM64_MBOX_RX_CHANNEL],
						  &msg);
	}
}

static int ti_am64_mbox_send(const struct device *dev, uint32_t channel, const struct mbox_msg *msg)
{
	const struct ti_am64_mbox_config *cfg = dev->config;
	uint32_t payload = 0U;

	if (channel != TI_AM64_MBOX_TX_CHANNEL) {
		return -EINVAL;
	}

	if (msg != NULL && msg->data != NULL && msg->size >= sizeof(payload)) {
		memcpy(&payload, msg->data, sizeof(payload));
	} else if (msg != NULL && msg->size > 0U) {
		return -ENOTSUP;
	}

	if (ti_am64_mbox_read(cfg, MAILBOX_FIFOSTATUS(cfg->tx_fifo)) != 0U) {
		return -EBUSY;
	}

	ti_am64_mbox_write(cfg, MAILBOX_MESSAGE(cfg->tx_fifo), payload);

	return 0;
}

static int ti_am64_mbox_register_callback(const struct device *dev, uint32_t channel,
					  mbox_callback_t cb, void *user_data)
{
	struct ti_am64_mbox_data *data = dev->data;

	if (channel >= TI_AM64_MBOX_MAX_CHANNELS) {
		return -EINVAL;
	}

	data->cb[channel] = cb;
	data->user_data[channel] = user_data;

	return 0;
}

static int ti_am64_mbox_mtu_get(const struct device *dev)
{
	ARG_UNUSED(dev);

	return 0;
}

static uint32_t ti_am64_mbox_max_channels_get(const struct device *dev)
{
	ARG_UNUSED(dev);

	return TI_AM64_MBOX_MAX_CHANNELS;
}

static int ti_am64_mbox_set_enabled(const struct device *dev, uint32_t channel, bool enable)
{
	const struct ti_am64_mbox_config *cfg = dev->config;
	struct ti_am64_mbox_data *data = dev->data;
	const uint32_t rx_bit = MAILBOX_IRQ_NEWMSG(cfg->rx_fifo);

	if (channel >= TI_AM64_MBOX_MAX_CHANNELS) {
		return -EINVAL;
	}

	data->enabled[channel] = enable;

	if (channel != TI_AM64_MBOX_RX_CHANNEL) {
		return 0;
	}

	if (enable) {
		uint32_t val;

		/* Drop stale doorbells queued before the RX path was enabled. */
		ti_am64_mbox_drain_rx_fifo(cfg);
		ti_am64_mbox_clear_rx_irq(cfg);

		val = ti_am64_mbox_read(cfg, MAILBOX_IRQENABLE(cfg->user_id));
		val |= rx_bit;
		ti_am64_mbox_write(cfg, MAILBOX_IRQENABLE(cfg->user_id), val);
	} else {
		ti_am64_mbox_write(cfg, MAILBOX_IRQENABLE_CLR(cfg->user_id), rx_bit);
	}

	return 0;
}

static const struct mbox_driver_api ti_am64_mbox_driver_api = {
	.send = ti_am64_mbox_send,
	.register_callback = ti_am64_mbox_register_callback,
	.mtu_get = ti_am64_mbox_mtu_get,
	.max_channels_get = ti_am64_mbox_max_channels_get,
	.set_enabled = ti_am64_mbox_set_enabled,
};

static int ti_am64_mbox_init(const struct device *dev)
{
	const struct ti_am64_mbox_config *cfg = dev->config;
	const uint32_t rx_bit = MAILBOX_IRQ_NEWMSG(cfg->rx_fifo);

	ti_am64_mbox_drain_rx_fifo(cfg);
	ti_am64_mbox_write(cfg, MAILBOX_IRQENABLE_CLR(cfg->user_id), rx_bit);
	ti_am64_mbox_write(cfg, MAILBOX_IRQSTATUS(cfg->user_id), rx_bit);
	(void)ti_am64_mbox_read(cfg, MAILBOX_IRQSTATUS(cfg->user_id));

	return 0;
}

#define TI_AM64_MBOX_INIT(idx)                                                                  \
	static struct ti_am64_mbox_data ti_am64_mbox_data_##idx;                               \
	static const struct ti_am64_mbox_config ti_am64_mbox_config_##idx = {                  \
		.base = DT_INST_REG_ADDR(idx),                                                  \
		.tx_fifo = DT_INST_PROP(idx, ti_tx_fifo),                                       \
		.rx_fifo = DT_INST_PROP(idx, ti_rx_fifo),                                       \
		.user_id = DT_INST_PROP(idx, ti_user_id),                                       \
	};                                                                                       \
	static int ti_am64_mbox_init_##idx(const struct device *dev)                            \
	{                                                                                        \
		int ret = ti_am64_mbox_init(dev);                                              \
                                                                                                 \
		if (ret != 0) {                                                                \
			return ret;                                                            \
		}                                                                                \
                                                                                                 \
		IRQ_CONNECT(DT_INST_IRQN(idx), DT_INST_IRQ(idx, priority), ti_am64_mbox_isr,   \
			    DEVICE_DT_INST_GET(idx), DT_INST_IRQ(idx, flags));                \
		irq_enable(DT_INST_IRQN(idx));                                                  \
                                                                                                 \
		return 0;                                                                        \
	}                                                                                        \
	DEVICE_DT_INST_DEFINE(idx, ti_am64_mbox_init_##idx, NULL, &ti_am64_mbox_data_##idx,    \
			      &ti_am64_mbox_config_##idx, POST_KERNEL, CONFIG_MBOX_INIT_PRIORITY, \
			      &ti_am64_mbox_driver_api);

DT_INST_FOREACH_STATUS_OKAY(TI_AM64_MBOX_INIT)

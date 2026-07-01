/* Minimal OpenAMP virtio types for resource_table
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef OPENAMP_VIRTIO_H
#define OPENAMP_VIRTIO_H
#include <stdint.h>
#define VIRTIO_ID_RPMSG 7
struct fw_rsc_vdev {
	uint32_t type, id, dfeatures, features, config_len, status, num_vrings;
	uint8_t reserved[2];
} __attribute__((packed));
struct fw_rsc_vdev_vring {
	uint32_t da, align, num, notifyid, reserved;
} __attribute__((packed));
#endif

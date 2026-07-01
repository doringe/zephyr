/* Minimal OpenAMP remoteproc types for resource_table
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef OPENAMP_REMOTEPROC_H
#define OPENAMP_REMOTEPROC_H
#include <stdint.h>

#define METAL_PACKED_BEGIN
#define METAL_PACKED_END   __attribute__((__packed__))

#define RSC_TRACE 2
#define RSC_VDEV  4

struct resource_table {
	uint32_t ver;
	uint32_t num;
	uint32_t reserved[2];
} METAL_PACKED_END;

struct fw_rsc_trace {
	uint32_t type;
	uint32_t da;
	uint32_t len;
	uint32_t reserved;
	char name[32];
} METAL_PACKED_END;
#endif

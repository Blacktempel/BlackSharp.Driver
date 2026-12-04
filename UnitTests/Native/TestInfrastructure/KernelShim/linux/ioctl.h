// SPDX-License-Identifier: MPL-2.0

#pragma once

// Encode the fixed-size I/O control requests referenced by the production UAPI in kernel-policy tests.
#define _IOR(type, number, structure) ((2UL << 30) | (sizeof(structure) << 16) | ((type) << 8) | (number))
#define _IOWR(type, number, structure) ((3UL << 30) | (sizeof(structure) << 16) | ((type) << 8) | (number))

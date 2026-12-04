// SPDX-License-Identifier: MPL-2.0

#pragma once

// Supply the Linux close-on-exec flag consumed by the simulated descriptor tests on Windows.
#define O_CLOEXEC 0x80000

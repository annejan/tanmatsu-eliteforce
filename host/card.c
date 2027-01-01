// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The PC build's mkdir() answers as the badge's card for the first folder of a path, "/sd" there: FatFs R0.16 (ESP-IDF v6.1)
// says "invalid name" to the root of a volume, where R0.15 said that it exists.
#include <errno.h>
#include <string.h>
#include <sys/stat.h>

int __real_mkdir(const char *path, mode_t mode);
int __wrap_mkdir(const char *path, mode_t mode) {
    if (path[0] == '/' && !strchr(path + 1, '/')) return errno = EINVAL, -1;
    return __real_mkdir(path, mode);
}

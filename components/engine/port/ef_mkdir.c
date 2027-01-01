// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Sys_Mkdir() for the badge and for the PC build (host/card.c has the card's mkdir() there).

#include <sys/stat.h>

#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"

// A folder that is there is good, whatever mkdir() says of it. FS_CreatePath() begins with "/sd", the card itself: the error for
// that is EEXIST with FatFs R0.15 (ESP-IDF v6.0) and EINVAL with R0.16 (v6.1).
qboolean Sys_Mkdir(const char* path) {
    struct stat st;
    return mkdir(path, 0777) == 0 || (stat(path, &st) == 0 && S_ISDIR(st.st_mode));
}

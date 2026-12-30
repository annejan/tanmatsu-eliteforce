#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Writes metadata/LICENSE, the licence file that goes into the app store with the app: what is in it under which licence,
# then the full text of each (LICENSES/*.txt), Raven's agreement first. tools/mklicense.sh [-]   (-: to the screen)
set -e
export LC_ALL=C  # the same order of the texts everywhere
cd "$(dirname "$0")/.."
raven=LICENSES/LicenseRef-Raven-Limited-Use.txt
part() {
    printf '\n================================================================\n%s\n' "$(basename "$1" .txt)"
    printf '================================================================\n\n'
    cat "$1"
}
text() {
    cat <<'T'
Elite Force for the Tanmatsu
============================

Source: https://github.com/annejan/tanmatsu-eliteforce

Two things with two licences come together here.

1. eliteforce.bin, the app: GPL-3.0-or-later as a whole.

   AwayTeamEF's engine (id Software, ioquake3, lilium-voyager,
   VoyagerSP-Android, AwayTeamEF), ioef-sp's renderer, with changes   GPL-2.0-or-later
   libmad (Underbit Technologies)                                     GPL-2.0-or-later
   The port                                                           GPL-2.0-or-later, main/ GPL-3.0-or-later
   libjpeg (the Independent JPEG Group)                               IJG
   zlib, minizip, puff, SDL 2 (headers)                               Zlib
   tanmatsu-port-kit                                                  MIT, BSD-2-Clause, Unlicense OR CC0-1.0
   ESP-IDF and its components                                         Apache-2.0
   FreeRTOS, badge-bsp, hid-host, TLSF                                MIT, BSD-3-Clause
   picolibc                                                           BSD-3-Clause and others like it
   The compiler's libraries                                           GPL-3.0-or-later WITH GCC-exception-3.1

   This software is based in part on the work of the Independent JPEG Group.

2. efgame.plg and efui.plg, the game code: Raven Software's "Limited Use
   Software License Agreement" (LicenseRef-Raven-Limited-Use, the first text
   below). This is not an open source licence. The files are free of charge, for
   non-commercial purposes only, to be passed on by electronic means only and
   with the agreement beside them, and only for use with the full version of
   the game. They are Raven's code with changes by the authors of
   Elite-Reinforce, VoyagerSP-Android, AwayTeamEF and this port. In them also:

   strafe_helper, unchanged                                           MPL-2.0
     its source: efgame/src/speedrun/strafe_helper in
     https://github.com/marinohardin/AwayTeamEF at
     575608033a03684f91718339219429f04f8825b3
   What this port adds to load them                                   MIT
   Parts of the compiler's C++ library                                GPL-3.0-or-later WITH GCC-exception-3.1

No file of the game's data is in the app.
T
    part "$raven"
    for f in LICENSES/*.txt; do
        [ "$f" = "$raven" ] || part "$f"
    done
}
if [ "$1" = - ]; then
    text
else
    text > metadata/LICENSE
    wc -c metadata/LICENSE
fi

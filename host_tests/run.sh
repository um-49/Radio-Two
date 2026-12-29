#!/bin/sh
# Copyright (C) 2026 TuringMindset
# SPDX-License-Identifier: GPL-3.0-only
# See LICENSE at the project root for terms and warranty disclaimer.
set -eu
cd "$(dirname "$0")"
bin="$(mktemp)"
trap 'rm -f "$bin"' EXIT
cc -std=c11 -Wall -Wextra -Werror -I mock -I ../radio_two test_probe.c ../radio_two/si4713_probe.c -o "$bin"
"$bin"
cc -std=c11 -Wall -Wextra -Werror -I mock -I ../radio_two test_tx.c ../radio_two/si4713_tx.c -o "$bin"
"$bin"
cc -std=c11 -Wall -Wextra -Werror -I ../radio_two test_fm_actions.c -o "$bin"
"$bin"
cc -std=c11 -Wall -Wextra -Werror -I ../radio_two test_protocol.c ../radio_two/rt_protocol.c -o "$bin"
"$bin"
cc -std=c11 -Wall -Wextra -Werror -I ../radio_two test_rx_math.c ../radio_two/rt_rx_math.c ../radio_two/rt_protocol.c -o "$bin"
"$bin"
cc -std=c11 -Wall -Wextra -Werror -I mock -I ../radio_two test_fm_receive.c ../radio_two/si4713_rx.c ../radio_two/rt_rx_math.c ../radio_two/rt_protocol.c -o "$bin"
"$bin"
cc -std=c11 -Wall -Wextra -Werror -I mock -I ../radio_two test_tuner.c ../radio_two/si4703_rx.c ../radio_two/rt_rx_math.c ../radio_two/rt_protocol.c -o "$bin"
"$bin"
cc -std=c11 -Wall -Wextra -Werror -I mock -I ../radio_two test_receiver_ui.c ../radio_two/rt_rx_math.c ../radio_two/rt_protocol.c ../radio_two/rt_meter_melody.c ../radio_two/rt_corner_marks.c -o "$bin"
"$bin"
cc -std=c11 -Wall -Wextra -Werror -I ../radio_two test_nrf24.c ../radio_two/rt_nrf24_rx.c ../radio_two/rt_protocol.c -o "$bin"
"$bin"
cc -std=c11 -Wall -Wextra -Werror -I mock -I ../radio_two test_dual.c ../radio_two/rt_dual_bus.c ../radio_two/rt_nrf24_rx.c ../radio_two/rt_protocol.c -o "$bin"
"$bin"
cc -std=c11 -Wall -Wextra -Werror -I mock -I ../radio_two test_intro.c ../radio_two/rt_startup_settings.c ../radio_two/rt_intro_decode.c ../radio_two/rt_intro_art.c ../radio_two/rt_intro_music.c -o "$bin"
"$bin"
cc -std=c11 -Wall -Wextra -Werror -I mock -I ../radio_two test_corner_marks.c ../radio_two/rt_corner_marks.c -o "$bin"
"$bin"
cc -std=c11 -Wall -Wextra -Werror -I ../radio_two test_media.c ../radio_two/rt_media.c -o "$bin"
"$bin"

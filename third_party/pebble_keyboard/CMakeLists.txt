# SPDX-FileCopyrightText: 2026 Tom Bolger
# SPDX-License-Identifier: Apache-2.0

# The keyboard of the pebble-keyboard package, built from the same files as the SDK package.
# include/kb_firmware.h is what it takes from applib.
set(sources
    pebble-keyboard/src/c/kb_layout.c
    pebble-keyboard/src/c/kb_text.c
    pebble-keyboard/src/c/kb_words.c
    pebble-keyboard/src/c/keyboard.c)
pbl_include_directories(include pebble-keyboard/include)
pbl_library_named(pebble_keyboard)
pbl_library_kind(stlib)
pbl_library_sources(${sources})
pbl_library_compile_definitions(KEYBOARD_FIRMWARE)

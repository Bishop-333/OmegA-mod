#!/bin/sh -e

find omega_gamecode/code/bgame \
     omega_gamecode/code/cgame \
     omega_gamecode/code/game \
     omega_gamecode/code/q3_ui \
     -type f \( -name '*.c' -o -name '*.h' \) \
     -exec clang-format -i {} +

find omega_assets/assets -type f -name '*.png' \
     -exec oxipng -o max --strip all {} +

find omega_assets/assets -type f -name '*.jpg' \
     -exec jpegoptim --strip-all --all-normal {} +

find omega_assets -type f -exec chmod 644 {} +

make distclean

#!/bin/sh
# Cross-compile ncurses for Plane9 and install it into the sysroot.
# Run toolchain/setup.sh first.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
prefix=${PLANE9_PREFIX:-$HOME/.local/plane9}
build=$root/build/ncurses
PATH=$prefix/bin:$PATH

mkdir -p "$build"
cd "$build"
plane9-configure "$root/examples/ncurses/ncurses-6.5/configure" \
    --without-cxx --without-cxx-binding --without-ada --without-shared \
    --without-debug --without-tests --without-manpages --without-progs \
    --enable-widec --with-build-cc=gcc --disable-stripping --disable-database \
    --with-fallbacks=plane9,ansi,vt100,xterm,xterm-256color,linux

rm -f ncurses/fallback.c
make -j"$(nproc)" TERMINFO_SRC="$root/examples/plane9.terminfo"
make DESTDIR="$prefix/sysroot" install

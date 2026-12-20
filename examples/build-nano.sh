#!/bin/sh
# Cross-compile nano for Plane9 and install it into the sysroot.
# Run toolchain/setup.sh and build-ncurses.sh first.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
prefix=${PLANE9_PREFIX:-$HOME/.local/plane9}
build=$root/build/nano
PATH=$prefix/bin:$PATH

mkdir -p "$build"
cd "$build"
plane9-configure "$root/examples/nano/nano-9.4/configure" \
    --sysconfdir=/etc --disable-nls --enable-utf8 --disable-libmagic
make -j"$(nproc)"
make DESTDIR="$prefix/sysroot" install

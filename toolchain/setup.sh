#!/bin/sh
# Install the x86_64-unknown-plane9 cross toolchain and sysroot.
# Re-run after changing the libc. Usage: toolchain/setup.sh [prefix]
set -eu

src=$(cd "$(dirname "$0")/.." && pwd)
prefix=$(realpath -m "${1:-${PLANE9_PREFIX:-$HOME/.local/plane9}}")
target=x86_64-unknown-plane9
sysroot=$prefix/sysroot
lib=$sysroot/usr/lib
cc=$(command -v "${HOST_CC:-gcc}")

mkdir -p "$prefix/bin" "$prefix/share" "$lib/pkgconfig" "$sysroot/usr/include"

cmake -S "$src" -B "$src/build/toolchain" -DCMAKE_C_COMPILER="$cc" >/dev/null
cmake --build "$src/build/toolchain" --target c -j"$(nproc)"

cp -R "$src/include/." "$sysroot/usr/include/"
cp "$src/build/toolchain/libc.a" "$src/plane9.ld" "$lib/"
"$cc" -c "$src/src/rt/crt0.S" -o "$lib/crt0.o"

# *link_libgcc in the specs keeps the host library directories out.
libgcc=$("$cc" -print-libgcc-file-name)
sed -e "s|@LIB@|$lib|g" -e "s|@LIBGCC@|$libgcc|g" \
    "$src/toolchain/plane9.specs.in" >"$lib/plane9.specs"
# Many configure scripts add -lm unconditionally.
[ -e "$lib/libm.a" ] || ar rcs "$lib/libm.a"
[ -e "$lib/libpthread.a" ] || ar rcs "$lib/libpthread.a"

sed -e "s|@CC@|$cc|g" -e "s|@SYSROOT@|$sysroot|g" \
    "$src/toolchain/gcc.in" >"$prefix/bin/$target-gcc"
chmod +x "$prefix/bin/$target-gcc"
ln -sf "$target-gcc" "$prefix/bin/$target-cc"

printf '#!/bin/sh\nexec "%s" -E "$@"\n' "$prefix/bin/$target-gcc" \
    >"$prefix/bin/$target-cpp"
chmod +x "$prefix/bin/$target-cpp"

for tool in ar as ld nm objcopy objdump ranlib readelf size strip strings; do
    ln -sf "$(command -v "$tool")" "$prefix/bin/$target-$tool"
done

sed "s|@SYSROOT@|$sysroot|g" "$src/toolchain/pkg-config.in" \
    >"$prefix/bin/$target-pkg-config"
chmod +x "$prefix/bin/$target-pkg-config"

cp "$src/toolchain/plane9-configure" "$prefix/bin/"
cp "$src/toolchain/config.site" "$prefix/share/"
chmod +x "$prefix/bin/plane9-configure"

echo "Installed to $prefix. Add it to PATH:"
echo "  export PATH=\"$prefix/bin:\$PATH\""

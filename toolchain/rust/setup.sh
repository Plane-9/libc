#!/bin/sh
# Install a patched std and the plane9-cargo wrapper. Run toolchain/setup.sh first.
# Usage: toolchain/rust/setup.sh [prefix]
set -eu

src=$(cd "$(dirname "$0")" && pwd)
prefix=$(realpath -m "${1:-${PLANE9_PREFIX:-$HOME/.local/plane9}}")
libc_crate=$(realpath "${PLANE9_RUST_LIBC:-$src/../../../rust-libc}")
# std.patch applies to this nightly's std only.
toolchain=nightly-2026-12-09
target=x86_64-unknown-plane9

[ -x "$prefix/bin/$target-gcc" ] || {
    echo "$prefix/bin/$target-gcc not found: run toolchain/setup.sh first" >&2
    exit 1
}
rust_src=$(rustc "+$toolchain" --print sysroot)/lib/rustlib/src/rust/library
[ -d "$rust_src" ] || {
    echo "Missing std sources: rustup component add rust-src --toolchain $toolchain" >&2
    exit 1
}

library=$prefix/rust/library
rm -rf "${prefix:?}/rust"
mkdir -p "$prefix/rust" "$prefix/share"
cp -R "$rust_src" "$library"
patch -d "$library" -p1 --quiet <"$src/std.patch"
# The manifest ends in its [patch.crates-io] table.
printf 'libc = { path = "%s" }\n' "$libc_crate" >>"$library/Cargo.toml"
cp "$src/$target.json" "$prefix/share/"

cat >"$prefix/bin/plane9-cargo" <<END
#!/bin/sh
# cargo for $target, e.g. plane9-cargo build --release
# build-std does not notice changes to std or libc: run cargo clean after one.
cmd=\$1
shift
export PATH="$prefix/bin:\$PATH"
export __CARGO_TESTS_ONLY_SRC_ROOT="$library"
exec cargo +$toolchain "\$cmd" -Zjson-target-spec -Zbuild-std=std,panic_abort \\
    -Zbuild-std-features= --target "$prefix/share/$target.json" "\$@"
END
chmod +x "$prefix/bin/plane9-cargo"

echo "Installed plane9-cargo to $prefix/bin."

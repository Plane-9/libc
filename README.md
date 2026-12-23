# Libc

This repository defines the C standard library for the Plane 9 Operating System. It is based on the glibc implementation.

## Required Toolchain
To build the library, you will need to cross-compile the code for the x86_64-elf target. This includes the following tools:
- `x86_64-elf-gcc`
- `x86_64-elf-as`
- `x86_64-elf-ld`

## Rust std
`std` runs on this libc, using a port of the `libc` crate (the `plane9` branch of `rust-libc`, expected next to this repository) and a patch to the standard library.

```sh
toolchain/setup.sh        # C toolchain and sysroot
toolchain/rust/setup.sh   # patched std and the plane9-cargo wrapper
plane9-cargo build --release
```

Re-run both scripts after changing the libc, and `cargo clean` after changing std or `rust-libc`.

Not supported yet: networking, non-blocking I/O, file times, backtraces and thread names.

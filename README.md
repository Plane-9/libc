# Libc

This repository defines the C standard library for the Plane 9 Operating System. It is based on the glibc implementation.

## Required Toolchain
To build the library, you will need to cross-compile the code for the x86_64-elf target. This includes the following tools:
- `x86_64-elf-gcc`
- `x86_64-elf-as`
- `x86_64-elf-ld`

## Networking
`sys/socket.h` and `netdb.h` give programs TCP and UDP over IPv4, and name lookups. They use the files of `netd` at `/etc/netd`, so it has to be running; otherwise `socket` fails with `ENETDOWN`.

A socket is an open `data` file of a `netd` conversation: `read`, `write`, `poll`, `select`, `dup`, `fork` and `exec` work on it. Unlike elsewhere:
- `O_NONBLOCK` and the timeouts are kept by the process, not the open file: `dup` shares them, but `fork` gives the child its own and `exec` clears them.
- `MSG_PEEK`, `MSG_OOB`, control messages, `SO_KEEPALIVE` and `SO_LINGER` are not supported.
- The backlog of `listen` is fixed, and service names such as `"http"` are not known: use port numbers.

## Rust std
`std` runs on this libc, using a port of the `libc` crate (the `plane9` branch of `rust-libc`, expected next to this repository) and a patch to the standard library.

```sh
toolchain/setup.sh        # C toolchain and sysroot
toolchain/rust/setup.sh   # patched std and the plane9-cargo wrapper
plane9-cargo build --release
```

Re-run both scripts after changing the libc, and `cargo clean` after changing std or `rust-libc`.

`std::net` works within the limits above, so IPv6, `peek`, TTL and multicast fail.

Not supported yet: `std::os::unix::net`, non-blocking I/O other than on sockets, file times, backtraces and thread names.

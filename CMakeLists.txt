cmake_minimum_required(VERSION 3.20)

project(plane9_libc
    VERSION 0.1.0
    LANGUAGES C ASM
)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Programs load at 0x8000000000, out of reach of the small code model.
set(PLANE9_ABI_FLAGS
    -ffreestanding
    -fno-stack-protector
    -fno-pic
    -mcmodel=large
    -mno-red-zone
    -ftls-model=local-exec
)

add_library(c STATIC
    src/syscall/syscall.S

    src/internal/raw.c
    src/internal/syscall.c
    src/internal/path.c

    src/mem/malloc.c

    src/unistd/exit.c
    src/unistd/file.c
    src/unistd/unistd.c
    src/unistd/process.c
    src/unistd/exec.c
    src/unistd/misc.c
    src/unistd/getopt.c
    src/unistd/uio.c

    src/net/core.c
    src/net/socket.c
    src/net/inet.c
    src/net/netdb.c

    src/assert/assert.c
    src/inttypes/inttypes.c

    src/stdlib/exit.c
    src/stdlib/strtol.c
    src/stdlib/misc.c
    src/stdlib/rand.c
    src/stdlib/env.c
    src/stdlib/mkstemp.c
    src/stdlib/realpath.c
    src/stdlib/strtod.c

    src/search/tsearch.c

    src/string/memcmp.c
    src/string/memcpy.c
    src/string/memset.c
    src/string/strlen.c
    src/string/string.c
    src/string/strerror.c

    src/stdio/file.c
    src/stdio/fs.c
    src/stdio/io.c
    src/stdio/printf.c
    src/stdio/scanf.c

    src/ctype/ctype.c

    src/locale/locale.c

    src/stat/stat.c
    src/dirent/dirent.c
    src/termios/termios.c
    src/termios/ioctl.c
    src/signal/signal.c
    src/signal/sleep.S
    src/setjmp/setjmp.S
    src/setjmp/setjmp.c

    src/wchar/multibyte.c
    src/wchar/wstring.c
    src/wchar/wconvert.c
    src/wchar/wstdio.c
    src/wchar/wctype.c

    src/pwd/pwd.c
    src/grp/grp.c
    src/libgen/libgen.c
    src/wait/wait.c
    src/utime/utime.c

    src/errno/errno.c

    src/time/time.c
    src/poll/poll.c
    src/poll/select.c

    src/pthread/thread_start.S
    src/pthread/thread.c
    src/pthread/mutex.c
    src/pthread/cond.c
    src/pthread/rwlock.c
    src/pthread/sync.c

    src/rt/init.c
    src/rt/tls.c
)

# musl's math and fenv
file(GLOB MATH_SOURCES CONFIGURE_DEPENDS
    src/math/*.c src/math/x86_64/*.c src/math/x86_64/*.s
    src/fenv/*.c src/fenv/*.s)
# Included by their x86_64 versions.
list(FILTER MATH_SOURCES EXCLUDE REGEX "src/math/fmaf?\\.c$")
target_sources(c PRIVATE ${MATH_SOURCES})
set_source_files_properties(${MATH_SOURCES} PROPERTIES
    COMPILE_OPTIONS "$<$<COMPILE_LANGUAGE:C>:-include;${CMAKE_CURRENT_SOURCE_DIR}/src/math/features.h;-ffp-contract=off;-fexcess-precision=standard;-frounding-math;-w>")

target_include_directories(c
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_options(c
    PUBLIC ${PLANE9_ABI_FLAGS}
    PRIVATE -fno-builtin -fno-tree-loop-distribute-patterns -Wall -Wextra
)

add_library(plane9_crt0 OBJECT
    src/rt/crt0.S
)

function(plane9_add_executable name)
    add_executable(${name} ${ARGN} $<TARGET_OBJECTS:plane9_crt0>)
    target_link_libraries(${name} PRIVATE c)
    target_link_options(${name} PRIVATE
        -nostdlib
        -static
        -no-pie
        -T${PROJECT_SOURCE_DIR}/plane9.ld
        -Wl,-z,max-page-size=4096
        -Wl,-z,noexecstack
        -Wl,--build-id=none
    )
    set_target_properties(${name} PROPERTIES
        LINK_DEPENDS ${PROJECT_SOURCE_DIR}/plane9.ld)
endfunction()

plane9_add_executable(hello examples/hello.c)

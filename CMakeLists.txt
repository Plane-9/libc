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

    src/mem/malloc.c

    src/unistd/file.c
    src/unistd/isatty.c

    src/string/memcmp.c
    src/string/memcpy.c
    src/string/memset.c
    src/string/strchr.c
    src/string/strlen.c

    src/stdio/file.c
    src/stdio/fs.c
    src/stdio/io.c

    src/errno/errno.c

    src/rt/init.c
    src/rt/tls.c
)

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

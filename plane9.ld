ENTRY(_start)

PHDRS {
    text   PT_LOAD FLAGS(5);   /* R+X */
    rodata PT_LOAD FLAGS(4);   /* R   */
    data   PT_LOAD FLAGS(6);   /* R+W */
    tls    PT_TLS  FLAGS(4);
}

SECTIONS {
    . = 0x8000000000;

    .text : ALIGN(4K) {
        *(.text .text.* .ltext .ltext.*)
    } :text

        .rodata : ALIGN(4K) {
        *(.rodata .rodata.* .lrodata .lrodata.*)
        *(.data.rel.ro .data.rel.ro.*)
    } :rodata

    . = ALIGN(4K);

    .tdata : {
        *(.tdata .tdata.*)
    } :data :tls

    .tbss : {
        *(.tbss .tbss.*)
    } :data :tls

    .got : {
        *(.got .got.*)
    } :data

    .data : {
        *(.data .data.* .ldata .ldata.*)
    } :data

    .bss : ALIGN(4K) {
        *(.bss .bss.* .lbss .lbss.* COMMON)
    } :data

    /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}

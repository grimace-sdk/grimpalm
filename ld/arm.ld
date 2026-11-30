ENTRY(_start)
PHDRS
{
    code PT_LOAD;
    data PT_LOAD;
}
SECTIONS
{
    . = DEFINED(GRIMPALM_CODE_BASE) ? GRIMPALM_CODE_BASE : 0;
    .text : {
        KEEP(*(.text.grimpalm_start))
        KEEP(*(SORT_BY_NAME(.text.grimpalm_start.*)))
        __grimpalm_loader_end = .;
        *(.text .text.*)
        *(.glue_7 .glue_7t .vfp11_veneer .v4_bx)
        . = ALIGN(4);
        *(.rodata .rodata.*)
        . = ALIGN(4);
        __grimpalm_code_end = .;
    } :code
    . = ALIGN(GRIMPALM_DATA_BASE, 8);
    .data : {
        KEEP(*(.data.grimpalm_context))
        *(.data .data.* .data.rel.ro .data.rel.ro.*)
        . = ALIGN(4);
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array))
        PROVIDE_HIDDEN(__init_array_end = .);
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(SORT_BY_INIT_PRIORITY(.fini_array.*)))
        KEEP(*(.fini_array))
        PROVIDE_HIDDEN(__fini_array_end = .);
        . = ALIGN(4);
    } :data
    .bss (NOLOAD) : {
        *(.bss .bss.* COMMON)
        . = ALIGN(4);
    } :data
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.ARM.attributes) *(.comment) *(.eh_frame) *(.note*) }
}

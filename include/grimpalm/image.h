#ifndef GRIMPALM_IMAGE_H
#define GRIMPALM_IMAGE_H

#define GRIMPALM_IMAGE_MAGIC 0x6C615047
#define GRIMPALM_IMAGE_VERSION 1
#define GRIMPALM_HEADER_OFFSET 4
#define GRIMPALM_HEADER_SIZE 64
#define GRIMPALM_RELOCATION_IN_CODE 0x80000000u
#define GRIMPALM_CODE_FEATURE 0x6770
#define GRIMPALM_FLAG_STARTUP_ALERTS 0x00000001u
#define GRIMPALM_FLAG_SEGMENTED 0x00000002u
#define GRIMPALM_SEGMENT_TABLE_OFFSET (GRIMPALM_HEADER_OFFSET + GRIMPALM_HEADER_SIZE)
#define GRIMPALM_SEGMENT_TABLE_SIZE 64
#define GRIMPALM_MAX_SEGMENTS 15
#define GRIMPALM_STARTUP_ALERT 1002
#define GRIMPALM_CODE_IN_PLACE 0
#define GRIMPALM_CODE_IN_FEATURE 1
#define GRIMPALM_CODE_IN_HEAP 2

#define GRIMPALM_CONTEXT_EMULATION_STATE 0
#define GRIMPALM_CONTEXT_CALL_68K 4
#define GRIMPALM_CONTEXT_SYSTEM_STATIC_BASE 8
#define GRIMPALM_CONTEXT_CODE_BASE 12
#define GRIMPALM_CONTEXT_SIZE 76

#ifndef __ASSEMBLER__
#include <stdint.h>

typedef struct grimpalm_image_header {
    uint32_t magic;
    uint32_t version;
    uint32_t image_size;
    uint32_t code_size;
    uint32_t data_offset;
    uint32_t data_size;
    uint32_t bss_size;
    uint32_t relocation_offset;
    uint32_t relocation_count;
    uint32_t chunk_count;
    uint32_t chunk_size;
    uint32_t resource_type;
    uint32_t first_resource_id;
    uint32_t creator;
    uint32_t data_link_base;
    uint32_t flags;
} grimpalm_image_header;

typedef struct grimpalm_relocation {
    uint32_t location;
    uint32_t value;
} grimpalm_relocation;

typedef uint32_t grimpalm_call_68k_function(const void *emulation_state, uint32_t trap_or_function,
                                            const void *arguments, uint32_t size_and_flags);

typedef struct grimpalm_context {
    const void *emulation_state;
    grimpalm_call_68k_function *call_68k;
    uint32_t system_static_base;
    uint8_t *code_base;
    void *data_block;
    uint32_t data_block_size;
    void *allocation;
    uint16_t memory_owner;
    uint16_t launch_command;
    void *launch_parameters;
    uint16_t launch_flags;
    uint16_t code_location;
    uint32_t image_flags;
    uint32_t creator;
    uint32_t trampoline_return;
    uint8_t trampoline[24];
} grimpalm_context;

_Static_assert(sizeof(grimpalm_image_header) == GRIMPALM_HEADER_SIZE, "image header size");
_Static_assert(__builtin_offsetof(grimpalm_context, call_68k) == GRIMPALM_CONTEXT_CALL_68K, "context layout");
_Static_assert(__builtin_offsetof(grimpalm_context, system_static_base) == GRIMPALM_CONTEXT_SYSTEM_STATIC_BASE,
               "context layout");
_Static_assert(__builtin_offsetof(grimpalm_context, code_base) == GRIMPALM_CONTEXT_CODE_BASE, "context layout");
_Static_assert(sizeof(grimpalm_context) == GRIMPALM_CONTEXT_SIZE, "context size");

extern grimpalm_context __grimpalm_context;
#endif

#endif

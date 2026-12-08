#include <stdint.h>

#include "grimpalm/image.h"

#define LOADER __attribute__((section(".text.grimpalm_start.loader"), noinline))
#define LOADER_TEXT(text)                                                                          \
    ({                                                                                             \
        static const char loader_text[] __attribute__((section(".text.grimpalm_start.text"))) = text; \
        loader_text;                                                                               \
    })
#define TRAP_NUMBER_MASK 0x0FFF
#define WANT_A0 0x10000000
#define TRAP_MEM_CHUNK_NEW 0xA011
#define TRAP_MEM_CHUNK_FREE 0xA012
#define TRAP_MEM_PTR_NEW 0xA013
#define TRAP_FRM_CUSTOM_ALERT 0xA194
#define APP_INFO_MEMORY_OWNER 28
#define TRAP_MEM_HANDLE_LOCK 0xA021
#define TRAP_MEM_HANDLE_UNLOCK 0xA022
#define TRAP_MEM_MOVE 0xA026
#define TRAP_MEM_SET 0xA027
#define TRAP_DM_GET_RESOURCE 0xA05F
#define TRAP_DM_RELEASE_RESOURCE 0xA061
#define TRAP_DM_WRITE 0xA076
#define TRAP_FTR_PTR_NEW 0xA35A
#define TRAP_FTR_PTR_FREE 0xA35B
#define SMALL_ALLOCATION_LIMIT 65000
#define CHUNK_FLAG_NON_MOVABLE 0x0200
#define CHUNK_FLAG_ALLOW_LARGE 0x1000
#define DATA_ALIGNMENT 8

typedef struct system_access {
    const void *emulation_state;
    grimpalm_call_68k_function *call_68k;
} system_access;

LOADER static void put16(uint8_t *at, uint32_t value) {
    at[0] = (uint8_t)(value >> 8);
    at[1] = (uint8_t)value;
}

LOADER static void put32(uint8_t *at, uint32_t value) {
    at[0] = (uint8_t)(value >> 24);
    at[1] = (uint8_t)(value >> 16);
    at[2] = (uint8_t)(value >> 8);
    at[3] = (uint8_t)value;
}

LOADER static uint32_t get16(const uint8_t *at) {
    return ((uint32_t)at[0] << 8) | at[1];
}

LOADER static uint32_t get32(const uint8_t *at) {
    return ((uint32_t)at[0] << 24) | ((uint32_t)at[1] << 16) | ((uint32_t)at[2] << 8) | at[3];
}

LOADER static uint32_t get_native32(const uint8_t *at) {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return get32(at);
#else
    return (uint32_t)at[0] | ((uint32_t)at[1] << 8) | ((uint32_t)at[2] << 16) | ((uint32_t)at[3] << 24);
#endif
}

LOADER static uint32_t call_trap(const system_access *system, uint32_t trap, const uint8_t *arguments, uint32_t size) {
    return system->call_68k(system->emulation_state, trap & TRAP_NUMBER_MASK, arguments, size);
}

LOADER static void *call_trap_pointer(const system_access *system, uint32_t trap, const uint8_t *arguments,
                                      uint32_t size) {
    return (void *)system->call_68k(system->emulation_state, trap & TRAP_NUMBER_MASK, arguments, size | WANT_A0);
}

LOADER static void free_chunk(const system_access *system, void *chunk) {
    uint8_t arguments[4];
    put32(arguments, (uint32_t)chunk);
    call_trap(system, TRAP_MEM_CHUNK_FREE, arguments, 4);
}

LOADER static uint16_t find_owner(const uint8_t *launch) {
    if (!launch) {
        return 0;
    }
    return (uint16_t)(get16(launch + APP_INFO_MEMORY_OWNER) & 0x0F);
}

LOADER static void show_step(const system_access *system, const grimpalm_image_header *header, const char *step) {
    if (!(header->flags & GRIMPALM_FLAG_STARTUP_ALERTS)) {
        return;
    }
    uint8_t arguments[14];
    put16(arguments, GRIMPALM_STARTUP_ALERT);
    put32(arguments + 2, (uint32_t)step);
    put32(arguments + 6, (uint32_t)LOADER_TEXT(""));
    put32(arguments + 10, (uint32_t)LOADER_TEXT(""));
    call_trap(system, TRAP_FRM_CUSTOM_ALERT, arguments, 14);
}

LOADER static void *allocate(const system_access *system, uint32_t size, uint16_t owner) {
    uint8_t arguments[8];
    if (size <= SMALL_ALLOCATION_LIMIT) {
        put32(arguments, size);
        return call_trap_pointer(system, TRAP_MEM_PTR_NEW, arguments, 4);
    }
    put16(arguments, 0);
    put32(arguments + 2, size);
    put16(arguments + 6, CHUNK_FLAG_NON_MOVABLE | CHUNK_FLAG_ALLOW_LARGE | (owner & 0x0F));
    return call_trap_pointer(system, TRAP_MEM_CHUNK_NEW, arguments, 8);
}

LOADER static void move_memory(const system_access *system, void *destination, const void *source, uint32_t size) {
    uint8_t arguments[12];
    put32(arguments, (uint32_t)destination);
    put32(arguments + 4, (uint32_t)source);
    put32(arguments + 8, size);
    call_trap(system, TRAP_MEM_MOVE, arguments, 12);
}

LOADER static void clear_memory(const system_access *system, void *destination, uint32_t size) {
    uint8_t arguments[10];
    put32(arguments, (uint32_t)destination);
    put32(arguments + 4, size);
    arguments[8] = 0;
    arguments[9] = 0;
    call_trap(system, TRAP_MEM_SET, arguments, 10);
}

LOADER static uint32_t write_storage(const system_access *system, void *chunk, uint32_t offset, const void *source,
                                     uint32_t size) {
    uint8_t arguments[16];
    put32(arguments, (uint32_t)chunk);
    put32(arguments + 4, offset);
    put32(arguments + 8, (uint32_t)source);
    put32(arguments + 12, size);
    return call_trap(system, TRAP_DM_WRITE, arguments, 16) & 0xFFFF;
}

LOADER static void free_code_feature(const system_access *system, uint32_t creator) {
    uint8_t arguments[6];
    put32(arguments, creator);
    put16(arguments + 4, GRIMPALM_CODE_FEATURE);
    call_trap(system, TRAP_FTR_PTR_FREE, arguments, 6);
}

LOADER static uint32_t relocated_value(const grimpalm_image_header *header, uint32_t value, const uint8_t *code_base,
                                       const uint8_t *data_block) {
    if (value >= header->data_link_base) {
        return (uint32_t)data_block + (value - header->data_link_base);
    }
    return (uint32_t)code_base + value;
}

LOADER static void store_native32(uint8_t *at, uint32_t value) {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    put32(at, value);
#else
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
    at[2] = (uint8_t)(value >> 16);
    at[3] = (uint8_t)(value >> 24);
#endif
}

LOADER static void relocate_chunk(const grimpalm_image_header *header, const grimpalm_relocation *relocations,
                                  uint8_t *buffer, uint32_t offset, uint32_t size, const uint8_t *code_base,
                                  const uint8_t *data_block) {
    for (uint32_t index = 0; index < header->relocation_count; index++) {
        uint32_t location = relocations[index].location;
        if (!(location & GRIMPALM_RELOCATION_IN_CODE)) {
            continue;
        }
        location &= ~GRIMPALM_RELOCATION_IN_CODE;
        if (location < offset || location + 4 > offset + size) {
            continue;
        }
        store_native32(buffer + location - offset,
                       relocated_value(header, relocations[index].value, code_base, data_block));
    }
}

LOADER static uint32_t read_through(const uint8_t *source, uint32_t size) {
    uint32_t sum = 0;
    for (uint32_t offset = 0; offset + 4 <= size; offset += 4) {
        sum += *(const volatile uint32_t *)(source + offset);
    }
    return sum;
}

LOADER static uint32_t chunk_length(const grimpalm_image_header *header, uint32_t chunk, uint32_t limit) {
    uint32_t offset = chunk * header->chunk_size;
    if (offset >= limit) {
        return 0;
    }
    uint32_t size = limit - offset;
    return size > header->chunk_size ? header->chunk_size : size;
}

LOADER static const uint8_t *lock_chunk(const system_access *system, const grimpalm_image_header *header,
                                        uint32_t chunk, void **handle) {
    uint8_t arguments[6];
    put32(arguments, header->resource_type);
    put16(arguments + 4, header->first_resource_id + chunk);
    *handle = call_trap_pointer(system, TRAP_DM_GET_RESOURCE, arguments, 6);
    if (!*handle) {
        return 0;
    }
    put32(arguments, (uint32_t)*handle);
    return call_trap_pointer(system, TRAP_MEM_HANDLE_LOCK, arguments, 4);
}

LOADER static void release_chunk(const system_access *system, void *handle) {
    uint8_t arguments[4];
    put32(arguments, (uint32_t)handle);
    call_trap(system, TRAP_MEM_HANDLE_UNLOCK, arguments, 4);
    call_trap(system, TRAP_DM_RELEASE_RESOURCE, arguments, 4);
}

LOADER static uint8_t *allocate_feature(const system_access *system, const grimpalm_image_header *header) {
    uint8_t arguments[14];
    uint8_t block_pointer[4];
    free_code_feature(system, header->creator);
    put32(arguments, header->creator);
    put16(arguments + 4, GRIMPALM_CODE_FEATURE);
    put32(arguments + 6, header->image_size);
    put32(arguments + 10, (uint32_t)block_pointer);
    if (call_trap(system, TRAP_FTR_PTR_NEW, arguments, 14) & 0xFFFF) {
        return 0;
    }
    return (uint8_t *)get32(block_pointer);
}

LOADER static uint32_t evict_data_cache(const system_access *system, const grimpalm_image_header *header) {
    uint32_t sum = 0;
    for (uint32_t chunk = 0; chunk < header->chunk_count; chunk++) {
        void *handle;
        const uint8_t *source = lock_chunk(system, header, chunk, &handle);
        if (source) {
            sum += read_through(source, chunk_length(header, chunk, header->image_size));
            release_chunk(system, handle);
        }
    }
    return sum;
}

LOADER static uint32_t copy_chunks(const system_access *system, const grimpalm_image_header *header, uint8_t *block,
                                   int storage) {
    uint32_t error = 0;
    for (uint32_t chunk = 0; chunk < header->chunk_count && !error; chunk++) {
        void *handle;
        const uint8_t *source = lock_chunk(system, header, chunk, &handle);
        if (!source) {
            return 1;
        }
        uint32_t offset = chunk * header->chunk_size;
        uint32_t size = chunk_length(header, chunk, header->image_size);
        if (storage) {
            error = write_storage(system, block, offset, source, size);
        } else {
            move_memory(system, block + offset, source, size);
        }
        release_chunk(system, handle);
    }
    return error;
}

LOADER static uint8_t *gather_into_feature(const system_access *system, const grimpalm_image_header *header,
                                           const uint8_t *data_block, uint16_t owner) {
    uint8_t *buffer = allocate(system, header->chunk_size, owner);
    if (!buffer) {
        return 0;
    }
    uint8_t *block = allocate_feature(system, header);
    if (!block) {
        free_chunk(system, buffer);
        return 0;
    }
    uint32_t error = copy_chunks(system, header, block, 1);
    const grimpalm_relocation *relocations = (const grimpalm_relocation *)(block + header->relocation_offset);
    for (uint32_t chunk = 0; chunk < header->chunk_count && !error; chunk++) {
        uint32_t size = chunk_length(header, chunk, header->code_size);
        if (!size) {
            break;
        }
        uint32_t offset = chunk * header->chunk_size;
        move_memory(system, buffer, block + offset, size);
        relocate_chunk(header, relocations, buffer, offset, size, block, data_block);
        error = write_storage(system, block, offset, buffer, size);
    }
    if (!error) {
        volatile uint32_t sum = evict_data_cache(system, header);
        (void)sum;
    }
    free_chunk(system, buffer);
    if (error) {
        free_code_feature(system, header->creator);
        return 0;
    }
    return block;
}

LOADER static uint8_t *gather_into_heap(const system_access *system, const grimpalm_image_header *header,
                                        const uint8_t *data_block, uint16_t owner) {
    uint8_t *block = allocate(system, header->image_size, owner);
    if (!block) {
        return 0;
    }
    if (copy_chunks(system, header, block, 0)) {
        free_chunk(system, block);
        return 0;
    }
    const grimpalm_relocation *relocations = (const grimpalm_relocation *)(block + header->relocation_offset);
    relocate_chunk(header, relocations, block, 0, header->code_size, block, data_block);
    volatile uint32_t sum = evict_data_cache(system, header);
    (void)sum;
    return block;
}

LOADER static void free_code(const system_access *system, uint16_t location, uint8_t *code_base, uint32_t creator) {
    if (location == GRIMPALM_CODE_IN_FEATURE) {
        free_code_feature(system, creator);
    } else if (location == GRIMPALM_CODE_IN_HEAP) {
        free_chunk(system, code_base);
    }
}

LOADER static int has_code_relocations(const grimpalm_image_header *header, const uint8_t *code_base) {
    const grimpalm_relocation *relocations =
        (const grimpalm_relocation *)(code_base + header->relocation_offset);
    for (uint32_t index = 0; index < header->relocation_count; index++) {
        if (relocations[index].location & GRIMPALM_RELOCATION_IN_CODE) {
            return 1;
        }
    }
    return 0;
}

LOADER static int relocate(const system_access *system, const grimpalm_image_header *header, uint8_t *code_base,
                           uint8_t *data_block) {
    const grimpalm_relocation *relocations =
        (const grimpalm_relocation *)(code_base + header->relocation_offset);
    for (uint32_t index = 0; index < header->relocation_count; index++) {
        uint32_t location = relocations[index].location;
        uint32_t value = relocated_value(header, relocations[index].value, code_base, data_block);
        if (location & GRIMPALM_RELOCATION_IN_CODE) {
            uint32_t offset = location & ~GRIMPALM_RELOCATION_IN_CODE;
            if (get_native32(code_base + offset) != value) {
                uint8_t bytes[4];
                store_native32(bytes, value);
                if (write_storage(system, code_base, offset, bytes, 4)) {
                    return 0;
                }
            }
        } else {
            store_native32(data_block + location, value);
        }
    }
    return 1;
}

LOADER void *__grimpalm_load(const void *emulation_state, const uint8_t *launch, grimpalm_call_68k_function *call_68k,
                             uint8_t *code_base, uint32_t system_static_base) {
    system_access system;
    system.emulation_state = emulation_state;
    system.call_68k = call_68k;
    const grimpalm_image_header *header = (const grimpalm_image_header *)(code_base + GRIMPALM_HEADER_OFFSET);
    if (header->magic != GRIMPALM_IMAGE_MAGIC || header->version != GRIMPALM_IMAGE_VERSION) {
        return 0;
    }
    show_step(&system, header, LOADER_TEXT("loader started"));
    uint16_t owner = find_owner(launch);
    uint32_t block_size = header->data_size + header->bss_size;
    uint8_t *allocation = allocate(&system, block_size + DATA_ALIGNMENT, owner);
    if (!allocation) {
        return 0;
    }
    show_step(&system, header, LOADER_TEXT("globals allocated"));
    uint8_t *block = (uint8_t *)(((uint32_t)allocation + DATA_ALIGNMENT - 1) & ~(uint32_t)(DATA_ALIGNMENT - 1));
    uint16_t code_location = GRIMPALM_CODE_IN_PLACE;
    if (header->chunk_count > 1 || has_code_relocations(header, code_base)) {
        uint8_t *gathered = gather_into_feature(&system, header, block, owner);
        code_location = GRIMPALM_CODE_IN_FEATURE;
        if (!gathered) {
            show_step(&system, header, LOADER_TEXT("feature memory refused"));
            gathered = gather_into_heap(&system, header, block, owner);
            code_location = GRIMPALM_CODE_IN_HEAP;
        }
        if (!gathered) {
            free_chunk(&system, allocation);
            return 0;
        }
        code_base = gathered;
        header = (const grimpalm_image_header *)(code_base + GRIMPALM_HEADER_OFFSET);
        show_step(&system, header, LOADER_TEXT("chunks gathered"));
    }
    move_memory(&system, block, code_base + header->data_offset, header->data_size);
    clear_memory(&system, block + header->data_size, header->bss_size);
    if (!relocate(&system, header, code_base, block)) {
        free_chunk(&system, allocation);
        free_code(&system, code_location, code_base, header->creator);
        return 0;
    }
    show_step(&system, header, LOADER_TEXT("relocated"));
    grimpalm_context *context = (grimpalm_context *)block;
    context->emulation_state = emulation_state;
    context->call_68k = call_68k;
    context->system_static_base = system_static_base;
    context->code_base = code_base;
    context->data_block = block;
    context->data_block_size = block_size;
    context->allocation = allocation;
    context->memory_owner = owner;
    context->code_location = code_location;
    context->creator = header->creator;
    context->image_flags = header->flags;
    if (launch) {
        context->launch_command = (uint16_t)get16(launch);
        context->launch_parameters = (void *)get32(launch + 2);
        context->launch_flags = (uint16_t)get16(launch + 6);
    }
    return block;
}

LOADER void __grimpalm_unload(uint8_t *block) {
    grimpalm_context *context = (grimpalm_context *)block;
    system_access system;
    system.emulation_state = context->emulation_state;
    system.call_68k = context->call_68k;
    uint16_t code_location = context->code_location;
    uint8_t *code_base = context->code_base;
    uint32_t creator = context->creator;
    free_chunk(&system, context->allocation);
    free_code(&system, code_location, code_base, creator);
}

#ifndef GRIMPALM_CALL_H
#define GRIMPALM_CALL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GRIMPALM_MAX_ARGUMENT_BYTES 48

typedef struct grimpalm_arguments {
    uint32_t size;
    uint8_t bytes[GRIMPALM_MAX_ARGUMENT_BYTES];
} grimpalm_arguments;

static inline void grimpalm_push8(grimpalm_arguments *arguments, uint8_t value) {
    arguments->bytes[arguments->size] = value;
    arguments->bytes[arguments->size + 1] = 0;
    arguments->size += 2;
}

static inline void grimpalm_push16(grimpalm_arguments *arguments, uint16_t value) {
    arguments->bytes[arguments->size] = (uint8_t)(value >> 8);
    arguments->bytes[arguments->size + 1] = (uint8_t)value;
    arguments->size += 2;
}

static inline void grimpalm_push32(grimpalm_arguments *arguments, uint32_t value) {
    arguments->bytes[arguments->size] = (uint8_t)(value >> 24);
    arguments->bytes[arguments->size + 1] = (uint8_t)(value >> 16);
    arguments->bytes[arguments->size + 2] = (uint8_t)(value >> 8);
    arguments->bytes[arguments->size + 3] = (uint8_t)value;
    arguments->size += 4;
}

static inline void grimpalm_push_pointer(grimpalm_arguments *arguments, const void *pointer) {
    grimpalm_push32(arguments, (uint32_t)pointer);
}

static inline uint16_t grimpalm_read16(const void *source) {
    const uint8_t *bytes = (const uint8_t *)source;
    return (uint16_t)((bytes[0] << 8) | bytes[1]);
}

static inline uint32_t grimpalm_read32(const void *source) {
    const uint8_t *bytes = (const uint8_t *)source;
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) | ((uint32_t)bytes[2] << 8) | bytes[3];
}

static inline void grimpalm_write16(void *destination, uint16_t value) {
    uint8_t *bytes = (uint8_t *)destination;
    bytes[0] = (uint8_t)(value >> 8);
    bytes[1] = (uint8_t)value;
}

static inline void grimpalm_write32(void *destination, uint32_t value) {
    uint8_t *bytes = (uint8_t *)destination;
    bytes[0] = (uint8_t)(value >> 24);
    bytes[1] = (uint8_t)(value >> 16);
    bytes[2] = (uint8_t)(value >> 8);
    bytes[3] = (uint8_t)value;
}

uint32_t grimpalm_call_68k(uint32_t trap_or_function, const void *arguments, uint32_t size, int want_a0);
uint32_t grimpalm_trap(uint16_t trap, const grimpalm_arguments *arguments);
void *grimpalm_trap_pointer(uint16_t trap, const grimpalm_arguments *arguments);
uint32_t grimpalm_selector_trap(uint16_t trap, uint16_t selector, const grimpalm_arguments *arguments);
void *grimpalm_selector_trap_pointer(uint16_t trap, uint16_t selector, const grimpalm_arguments *arguments);
uint32_t grimpalm_library_trap(uint16_t trap, const grimpalm_arguments *arguments);
uint16_t grimpalm_code_location(void);
uint16_t grimpalm_memory_owner(void);
uint16_t grimpalm_launch_command(void);
void *grimpalm_launch_parameters(void);
uint16_t grimpalm_launch_flags(void);

#ifdef __cplusplus
}
#endif

#endif

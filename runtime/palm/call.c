#include <stdint.h>

#include "grimpalm/call.h"
#include "grimpalm/image.h"

#define TRAP_NUMBER_MASK 0x0FFF
#define WANT_A0 0x10000000

uint32_t __grimpalm_call_68k(uint32_t trap_or_function, const void *arguments, uint32_t size_and_flags);

static const uint8_t no_arguments[4];

uint32_t grimpalm_call_68k(uint32_t trap_or_function, const void *arguments, uint32_t size, int want_a0) {
    return __grimpalm_call_68k(trap_or_function, arguments, size | (want_a0 ? WANT_A0 : 0));
}

uint32_t grimpalm_trap(uint16_t trap, const grimpalm_arguments *arguments) {
    return __grimpalm_call_68k(trap & TRAP_NUMBER_MASK, arguments ? arguments->bytes : no_arguments,
                               arguments ? arguments->size : 0);
}

void *grimpalm_trap_pointer(uint16_t trap, const grimpalm_arguments *arguments) {
    return (void *)__grimpalm_call_68k(trap & TRAP_NUMBER_MASK, arguments ? arguments->bytes : no_arguments,
                                       (arguments ? arguments->size : 0) | WANT_A0);
}

static uint32_t build_selector_trampoline(uint16_t trap, uint16_t selector) {
    uint8_t *code = __grimpalm_context.trampoline;
    uint32_t slot = (uint32_t)&__grimpalm_context.trampoline_return;
    code[0] = 0x23;
    code[1] = 0xDF;
    grimpalm_write32(code + 2, slot);
    code[6] = 0x74;
    code[7] = (uint8_t)selector;
    code[8] = 0x4E;
    code[9] = 0x4F;
    grimpalm_write16(code + 10, trap);
    code[12] = 0x2F;
    code[13] = 0x39;
    grimpalm_write32(code + 14, slot);
    code[18] = 0x4E;
    code[19] = 0x75;
    return (uint32_t)code;
}

uint32_t grimpalm_selector_trap(uint16_t trap, uint16_t selector, const grimpalm_arguments *arguments) {
    return __grimpalm_call_68k(build_selector_trampoline(trap, selector), arguments ? arguments->bytes : no_arguments,
                               arguments ? arguments->size : 0);
}

void *grimpalm_selector_trap_pointer(uint16_t trap, uint16_t selector, const grimpalm_arguments *arguments) {
    return (void *)__grimpalm_call_68k(build_selector_trampoline(trap, selector), arguments ? arguments->bytes : no_arguments,
                                       (arguments ? arguments->size : 0) | WANT_A0);
}

uint32_t grimpalm_library_trap(uint16_t trap, const grimpalm_arguments *arguments) {
    return grimpalm_selector_trap(trap, 0, arguments);
}

uint16_t grimpalm_code_location(void) {
    return __grimpalm_context.code_location;
}

uint16_t grimpalm_memory_owner(void) {
    return __grimpalm_context.memory_owner;
}

uint16_t grimpalm_launch_command(void) {
    return __grimpalm_context.launch_command;
}

void *grimpalm_launch_parameters(void) {
    return __grimpalm_context.launch_parameters;
}

uint16_t grimpalm_launch_flags(void) {
    return __grimpalm_context.launch_flags;
}

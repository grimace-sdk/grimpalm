#include <stdint.h>

#include "grimpalm/image.h"
#include "palm/form.h"

typedef void (*array_function)(void);

extern array_function __init_array_start[];
extern array_function __init_array_end[];
extern array_function __fini_array_start[];
extern array_function __fini_array_end[];

uint32_t PilotMain(uint16_t command, void *parameters, uint16_t flags);
void __grimpalm_run_atexit(void);
void __grimpalm_release_heap(void);

__attribute__((section(".data.grimpalm_context"))) grimpalm_context __grimpalm_context = {0};

static void show_step(const char *step) {
    if (__grimpalm_context.image_flags & GRIMPALM_FLAG_STARTUP_ALERTS) {
        FrmCustomAlert(GRIMPALM_STARTUP_ALERT, step, "", "");
    }
}

uint32_t __grimpalm_main(void) {
    show_step("constructors");
    for (array_function *entry = __init_array_start; entry < __init_array_end; entry++) {
        (*entry)();
    }
    show_step("PilotMain");
    uint32_t result = PilotMain(__grimpalm_context.launch_command, __grimpalm_context.launch_parameters,
                                __grimpalm_context.launch_flags);
    __grimpalm_run_atexit();
    for (array_function *entry = __fini_array_end; entry > __fini_array_start;) {
        (*--entry)();
    }
    __grimpalm_release_heap();
    show_step("returning");
    return result;
}

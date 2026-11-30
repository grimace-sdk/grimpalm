#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define MAXIMUM_EXIT_HANDLERS 32

static void (*exit_handlers[MAXIMUM_EXIT_HANDLERS])(void);
static int exit_handler_count;
static uint32_t random_state = 1;

int atexit(void (*function)(void)) {
    if (exit_handler_count == MAXIMUM_EXIT_HANDLERS) {
        return -1;
    }
    exit_handlers[exit_handler_count++] = function;
    return 0;
}

void __grimpalm_run_atexit(void) {
    while (exit_handler_count) {
        exit_handlers[--exit_handler_count]();
    }
}

int abs(int value) {
    return value < 0 ? -value : value;
}

long labs(long value) {
    return value < 0 ? -value : value;
}

int rand(void) {
    random_state = random_state * 1103515245u + 12345u;
    return (int)((random_state >> 16) & RAND_MAX);
}

void srand(unsigned seed) {
    random_state = seed;
}

static void swap_elements(uint8_t *left, uint8_t *right, size_t size) {
    while (size--) {
        uint8_t held = *left;
        *left++ = *right;
        *right++ = held;
    }
}

void qsort(void *base, size_t count, size_t size, int (*compare)(const void *, const void *)) {
    uint8_t *elements = base;
    for (size_t index = 1; index < count; index++) {
        for (size_t position = index; position > 0; position--) {
            uint8_t *current = elements + position * size;
            uint8_t *previous = current - size;
            if (compare(previous, current) <= 0) {
                break;
            }
            swap_elements(previous, current, size);
        }
    }
}

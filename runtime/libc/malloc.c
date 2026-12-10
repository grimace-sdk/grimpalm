#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "grimpalm/image.h"
#include "palm/memory.h"

#define SMALL_ALLOCATION_LIMIT 65000
#define ALIGNMENT 8
#ifdef __m68k__
#define CHUNK_ALIGNMENT 2
#else
#define CHUNK_ALIGNMENT 4
#endif

typedef struct allocation {
    struct allocation *next;
    struct allocation *previous;
    void *chunk;
    size_t size;
} allocation;

_Static_assert(sizeof(allocation) % ALIGNMENT == 0, "allocation header keeps alignment");

static allocation *allocations;

static void *allocate_chunk(size_t size) {
    if (size <= SMALL_ALLOCATION_LIMIT) {
        return MemPtrNew((UInt32)size);
    }
    return MemChunkNew(0, (UInt32)size,
                       memNewChunkFlagNonMovable | memNewChunkFlagAllowLarge | (__grimpalm_context.memory_owner & 0x0F));
}

void *malloc(size_t size) {
    if (size > 0x7FFFFFF0u - sizeof(allocation) - ALIGNMENT) {
        return 0;
    }
    size_t total = size + sizeof(allocation) + ALIGNMENT - CHUNK_ALIGNMENT;
    void *chunk = allocate_chunk(total);
    if (!chunk) {
        return 0;
    }
    uintptr_t start = ((uintptr_t)chunk + sizeof(allocation) + ALIGNMENT - 1) & ~(uintptr_t)(ALIGNMENT - 1);
    allocation *header = (allocation *)(start - sizeof(allocation));
    header->chunk = chunk;
    header->size = size;
    header->previous = 0;
    header->next = allocations;
    if (allocations) {
        allocations->previous = header;
    }
    allocations = header;
    return (void *)start;
}

void free(void *pointer) {
    if (!pointer) {
        return;
    }
    allocation *header = (allocation *)pointer - 1;
    if (header->previous) {
        header->previous->next = header->next;
    } else {
        allocations = header->next;
    }
    if (header->next) {
        header->next->previous = header->previous;
    }
    MemChunkFree(header->chunk);
}

void *calloc(size_t count, size_t size) {
    if (size && count > (size_t)-1 / size) {
        return 0;
    }
    void *pointer = malloc(count * size);
    if (pointer) {
        memset(pointer, 0, count * size);
    }
    return pointer;
}

void *realloc(void *pointer, size_t size) {
    if (!pointer) {
        return malloc(size);
    }
    if (!size) {
        free(pointer);
        return 0;
    }
    allocation *header = (allocation *)pointer - 1;
    if (size <= header->size) {
        header->size = size;
        return pointer;
    }
    void *replacement = malloc(size);
    if (replacement) {
        memcpy(replacement, pointer, header->size);
        free(pointer);
    }
    return replacement;
}

void __grimpalm_release_heap(void) {
    while (allocations) {
        free(allocations + 1);
    }
}

#include <stdint.h>
#include <string.h>

#ifndef __m68k__
void *memcpy(void *destination, const void *source, size_t size) {
    uint8_t *to = destination;
    const uint8_t *from = source;
    if ((((uintptr_t)to | (uintptr_t)from) & 3) == 0) {
        while (size >= 16) {
            uint32_t *word_to = (uint32_t *)to;
            const uint32_t *word_from = (const uint32_t *)from;
            word_to[0] = word_from[0];
            word_to[1] = word_from[1];
            word_to[2] = word_from[2];
            word_to[3] = word_from[3];
            to += 16;
            from += 16;
            size -= 16;
        }
        while (size >= 4) {
            *(uint32_t *)to = *(const uint32_t *)from;
            to += 4;
            from += 4;
            size -= 4;
        }
    }
    while (size--) {
        *to++ = *from++;
    }
    return destination;
}
#endif

void *memmove(void *destination, const void *source, size_t size) {
    uint8_t *to = destination;
    const uint8_t *from = source;
    if (to == from || size == 0) {
        return destination;
    }
    if (to < from || to >= from + size) {
        return memcpy(destination, source, size);
    }
    to += size;
    from += size;
    while (size--) {
        *--to = *--from;
    }
    return destination;
}

void *memset(void *destination, int value, size_t size) {
    uint8_t *to = destination;
    uint8_t byte = (uint8_t)value;
    while (size && ((uintptr_t)to & 3)) {
        *to++ = byte;
        size--;
    }
    uint32_t word = byte * 0x01010101u;
    while (size >= 16) {
        uint32_t *word_to = (uint32_t *)to;
        word_to[0] = word;
        word_to[1] = word;
        word_to[2] = word;
        word_to[3] = word;
        to += 16;
        size -= 16;
    }
    while (size >= 4) {
        *(uint32_t *)to = word;
        to += 4;
        size -= 4;
    }
    while (size--) {
        *to++ = byte;
    }
    return destination;
}

int memcmp(const void *left, const void *right, size_t size) {
    const uint8_t *a = left;
    const uint8_t *b = right;
    for (size_t index = 0; index < size; index++) {
        if (a[index] != b[index]) {
            return a[index] - b[index];
        }
    }
    return 0;
}

void *memchr(const void *source, int value, size_t size) {
    const uint8_t *bytes = source;
    for (size_t index = 0; index < size; index++) {
        if (bytes[index] == (uint8_t)value) {
            return (void *)(bytes + index);
        }
    }
    return 0;
}

size_t strlen(const char *text) {
    const char *end = text;
    while (*end) {
        end++;
    }
    return (size_t)(end - text);
}

int strcmp(const char *left, const char *right) {
    while (*left && *left == *right) {
        left++;
        right++;
    }
    return (unsigned char)*left - (unsigned char)*right;
}

int strncmp(const char *left, const char *right, size_t size) {
    for (; size; size--, left++, right++) {
        if (*left != *right || !*left) {
            return (unsigned char)*left - (unsigned char)*right;
        }
    }
    return 0;
}

char *strcpy(char *destination, const char *source) {
    char *to = destination;
    while ((*to++ = *source++)) {
    }
    return destination;
}

char *strncpy(char *destination, const char *source, size_t size) {
    size_t index = 0;
    for (; index < size && source[index]; index++) {
        destination[index] = source[index];
    }
    for (; index < size; index++) {
        destination[index] = 0;
    }
    return destination;
}

char *strcat(char *destination, const char *source) {
    strcpy(destination + strlen(destination), source);
    return destination;
}

char *strchr(const char *text, int character) {
    for (;; text++) {
        if (*text == (char)character) {
            return (char *)text;
        }
        if (!*text) {
            return 0;
        }
    }
}

char *strrchr(const char *text, int character) {
    const char *found = 0;
    for (;; text++) {
        if (*text == (char)character) {
            found = text;
        }
        if (!*text) {
            return (char *)found;
        }
    }
}

void __aeabi_memcpy(void *destination, const void *source, size_t size) {
    memcpy(destination, source, size);
}

void __aeabi_memcpy4(void *destination, const void *source, size_t size) __attribute__((alias("__aeabi_memcpy")));
void __aeabi_memcpy8(void *destination, const void *source, size_t size) __attribute__((alias("__aeabi_memcpy")));

void __aeabi_memmove(void *destination, const void *source, size_t size) {
    memmove(destination, source, size);
}

void __aeabi_memmove4(void *destination, const void *source, size_t size) __attribute__((alias("__aeabi_memmove")));
void __aeabi_memmove8(void *destination, const void *source, size_t size) __attribute__((alias("__aeabi_memmove")));

void __aeabi_memset(void *destination, size_t size, int value) {
    memset(destination, value, size);
}

void __aeabi_memset4(void *destination, size_t size, int value) __attribute__((alias("__aeabi_memset")));
void __aeabi_memset8(void *destination, size_t size, int value) __attribute__((alias("__aeabi_memset")));

void __aeabi_memclr(void *destination, size_t size) {
    memset(destination, 0, size);
}

void __aeabi_memclr4(void *destination, size_t size) __attribute__((alias("__aeabi_memclr")));
void __aeabi_memclr8(void *destination, size_t size) __attribute__((alias("__aeabi_memclr")));

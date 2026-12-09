#ifndef GRIMPALM_M68K_FLOAT32_H
#define GRIMPALM_M68K_FLOAT32_H

#include <stdint.h>

#define FLOAT_SIGN 0x80000000u
#define FLOAT_ABSOLUTE 0x7FFFFFFFu
#define FLOAT_INFINITY 0x7F800000u
#define FLOAT_QUIET 0x00400000u
#define FLOAT_QUIET_NAN 0x7FC00000u
#define FLOAT_IMPLICIT 0x00800000u
#define FLOAT_FRACTION 0x007FFFFFu
#define FLOAT_BIAS 127
#define FLOAT_EXPONENT_LIMIT 255
#define EXTRA_BITS 2

uint32_t __grimpalm_divide_significands(uint32_t *remainder, uint32_t divisor, uint32_t count);
uint32_t __grimpalm_multiply_significands(uint32_t left, uint32_t right, uint32_t *low);

static inline uint32_t float_bits(float value) {
    union {
        float value;
        uint32_t bits;
    } pun = {value};
    return pun.bits;
}

static inline float float_value(uint32_t bits) {
    union {
        uint32_t bits;
        float value;
    } pun = {bits};
    return pun.value;
}

static inline int normalise(uint32_t *significand) {
    int exponent = 1;
    while (!(*significand & FLOAT_IMPLICIT)) {
        *significand <<= 1;
        exponent--;
    }
    return exponent;
}

static inline uint32_t round_and_pack(uint32_t sign, int exponent, uint32_t extended, int sticky) {
    if (exponent >= FLOAT_EXPONENT_LIMIT) {
        return sign | FLOAT_INFINITY;
    }
    if (exponent <= 0) {
        int shift = 1 - exponent;
        if (shift > 26) {
            return sign;
        }
        sticky |= (extended & ((1u << shift) - 1)) != 0;
        extended >>= shift;
        exponent = 0;
    }
    uint32_t significand = extended >> EXTRA_BITS;
    uint32_t rest = extended & ((1u << EXTRA_BITS) - 1);
    uint32_t bits = exponent ? ((uint32_t)(exponent - 1) << 23) + significand : significand;
    uint32_t half = 1u << (EXTRA_BITS - 1);
    if (rest > half || (rest == half && (sticky || (significand & 1)))) {
        bits++;
    }
    return sign | bits;
}

#endif

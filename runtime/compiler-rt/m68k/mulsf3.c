#include "float32.h"

float __mulsf3(float multiplicand, float multiplier) {
    uint32_t a = float_bits(multiplicand);
    uint32_t b = float_bits(multiplier);
    uint32_t sign = (a ^ b) & FLOAT_SIGN;
    uint32_t a_abs = a & FLOAT_ABSOLUTE;
    uint32_t b_abs = b & FLOAT_ABSOLUTE;
    int a_exponent = (int)(a_abs >> 23);
    int b_exponent = (int)(b_abs >> 23);
    if (a_exponent == 0 || a_exponent == FLOAT_EXPONENT_LIMIT || b_exponent == 0 ||
        b_exponent == FLOAT_EXPONENT_LIMIT) {
        if (a_abs > FLOAT_INFINITY) {
            return float_value(a | FLOAT_QUIET);
        }
        if (b_abs > FLOAT_INFINITY) {
            return float_value(b | FLOAT_QUIET);
        }
        if (a_abs == FLOAT_INFINITY) {
            return float_value(b_abs ? a_abs | sign : FLOAT_QUIET_NAN);
        }
        if (b_abs == FLOAT_INFINITY) {
            return float_value(a_abs ? b_abs | sign : FLOAT_QUIET_NAN);
        }
        if (!a_abs || !b_abs) {
            return float_value(sign);
        }
    }
    uint32_t a_significand = a_abs & FLOAT_FRACTION;
    uint32_t b_significand = b_abs & FLOAT_FRACTION;
    if (a_exponent) {
        a_significand |= FLOAT_IMPLICIT;
    } else {
        a_exponent = normalise(&a_significand);
    }
    if (b_exponent) {
        b_significand |= FLOAT_IMPLICIT;
    } else {
        b_exponent = normalise(&b_significand);
    }
    uint32_t low;
    uint32_t high = __grimpalm_multiply_significands(a_significand, b_significand, &low);
    int exponent = a_exponent + b_exponent - FLOAT_BIAS;
    int shift = 23 - EXTRA_BITS;
    if (high & 0x8000) {
        exponent++;
        shift++;
    }
    uint32_t extended = (high << (32 - shift)) | (low >> shift);
    int sticky = (low & ((1u << shift) - 1)) != 0;
    return float_value(round_and_pack(sign, exponent, extended, sticky));
}

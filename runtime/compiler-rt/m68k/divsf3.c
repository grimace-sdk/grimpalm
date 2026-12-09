#include "float32.h"

float __divsf3(float dividend, float divisor) {
    uint32_t a = float_bits(dividend);
    uint32_t b = float_bits(divisor);
    uint32_t sign = (a ^ b) & FLOAT_SIGN;
    uint32_t a_abs = a & FLOAT_ABSOLUTE;
    uint32_t b_abs = b & FLOAT_ABSOLUTE;
    if (a_abs > FLOAT_INFINITY) {
        return float_value(a | FLOAT_QUIET);
    }
    if (b_abs > FLOAT_INFINITY) {
        return float_value(b | FLOAT_QUIET);
    }
    if (a_abs == FLOAT_INFINITY) {
        return float_value(b_abs == FLOAT_INFINITY ? FLOAT_QUIET_NAN : a_abs | sign);
    }
    if (b_abs == FLOAT_INFINITY) {
        return float_value(sign);
    }
    if (!a_abs) {
        return float_value(b_abs ? sign : FLOAT_QUIET_NAN);
    }
    if (!b_abs) {
        return float_value(FLOAT_INFINITY | sign);
    }
    int a_exponent = (int)(a_abs >> 23);
    int b_exponent = (int)(b_abs >> 23);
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
    int exponent = a_exponent - b_exponent + FLOAT_BIAS;
    uint32_t remainder = a_significand;
    if (remainder < b_significand) {
        remainder <<= 1;
        exponent--;
    }
    uint32_t quotient = __grimpalm_divide_significands(&remainder, b_significand, 24 + EXTRA_BITS);
    return float_value(round_and_pack(sign, exponent, quotient, remainder != 0));
}

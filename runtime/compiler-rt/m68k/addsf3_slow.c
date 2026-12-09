#define SINGLE_PRECISION
#include "../fp_add_impl.inc"

fp_t __grimpalm_addsf3_slow(fp_t a, fp_t b) { return __addXf3__(a, b); }

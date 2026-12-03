/* (ETAPA 6/10) the prototype compiled for the target, only to measure what it would cost in XIP:
 * one non-inlined wrapper per entry point, no firmware headers, no tables. */
#include <stdint.h>
#include "./formula.c"
void formula_render_pi32(formula_state_t *st, const formula_params_t *p, int32_t *out, uint32_t n, uint32_t inc)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        out[i] = formula_sample(st, p, inc);
}

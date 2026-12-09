// Explicit fmul_w/fadd_w/fsub_w builtins must not contract into fmaddw/fmsubw unless -ffp-contract=fast.
#include <mxu2.h>
v4f32 f(v4f32 a, v4f32 b, v4f32 c) { return __builtin_mxu2_fadd_w(c, __builtin_mxu2_fmul_w(a, b)); }
v4f32 g(v4f32 a, v4f32 b, v4f32 c) { return __builtin_mxu2_fsub_w(c, __builtin_mxu2_fmul_w(a, b)); }

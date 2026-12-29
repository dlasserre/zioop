// In Debug, MSVC mixes `import std;` with <math.h> (pulled in by raymath.h) and builds a broken fabsf():
// it calls std::fabs(float), which calls fabsf() again, until the stack overflows (0xC00000FD).
// The linker keeps the first copy it meets. This file has no `import std;`, so its copy is sound,
// and it is compiled straight into each executable, so it always comes before the libraries.
#include <math.h>

extern float (*const safeFabsf)(float);
float (*const safeFabsf)(float) = fabsf;
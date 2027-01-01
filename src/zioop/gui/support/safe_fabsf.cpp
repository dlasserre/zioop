#include <math.h>

extern float (*const safeFabsf)(float);
float (*const safeFabsf)(float) = fabsf;
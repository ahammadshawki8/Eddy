#include "config.h"

#include <math.h>

/* Inner diameters are typical values; replace after gravimetric calibration. */
static const syringe_t SYRINGES[] = {
    {"10 mL", 10.0, 14.5, 2.0},
    {"20 mL", 20.0, 19.1, 3.5},
    {"50 mL", 50.0, 26.6, 6.0},
};

const syringe_t *syringe_by_ml(int ml) {
    for (size_t i = 0; i < sizeof SYRINGES / sizeof SYRINGES[0]; i++) {
        if ((int)SYRINGES[i].nominal_ml == ml) return &SYRINGES[i];
    }
    return NULL;
}

double steps_per_ml(const syringe_t *s) {
    double steps_per_mm = (double)STEPS_PER_REV * MICROSTEPS / LEAD_MM_PER_REV;
    double r = s->inner_d_mm / 2.0;
    double mm_per_ml = 1000.0 / (M_PI * r * r);
    return steps_per_mm * mm_per_ml;
}

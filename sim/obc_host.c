#include <stdio.h>
#include "mode.h"

static const char *mode_name(obc_mode_t m)
{
    switch (m) {
    case MODE_BOOT:      return "BOOT";
    case MODE_DETUMBLE:  return "DETUMBLE";
    case MODE_NOMINAL:   return "NOMINAL";
    case MODE_LOW_POWER: return "LOW_POWER";
    case MODE_SAFE:      return "SAFE";
    default:             return "UNKNOWN";
    }
}

int main(void)
{
    obc_mode_t mode = MODE_BOOT;
    obc_inputs_t in;
    unsigned long ms;
    unsigned long streak;

        while (scanf("%f %f %lu %lu", &in.soc_percent, &in.rate_dps, &ms, &streak) == 4) {
        in.ms_since_valid_data = (uint32_t)ms;
        in.ms_valid_streak = (uint32_t)streak;
        mode = mode_next(mode, &in);
        printf("%s\n", mode_name(mode));
        fflush(stdout);
    }
    return 0;
}
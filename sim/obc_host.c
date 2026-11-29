#include <stdio.h>
#include "mode.h"
#include "packet.h"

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
    housekeeping_t hk;
    uint8_t packet[HK_PACKET_LEN];
    size_t n;
    size_t i;

    while (scanf("%f %f %lu %lu", &in.soc_percent, &in.rate_dps, &ms, &streak) == 4) {
        in.ms_since_valid_data = (uint32_t)ms;
        in.ms_valid_streak = (uint32_t)streak;
        mode = mode_next(mode, &in);

        hk.mode = mode;
        hk.soc_percent = in.soc_percent;
        hk.rate_dps = in.rate_dps;
        n = pkt_encode_hk(&hk, packet, sizeof packet);

        printf("%s ", mode_name(mode));
        for (i = 0; i < n; i++) {
            printf("%02X", packet[i]);
        }
        printf("\n");
        fflush(stdout);
    }
    return 0;
}
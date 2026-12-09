#include "mode.h"

obc_mode_t mode_next(obc_mode_t current, const obc_inputs_t *in)
{
    /* OBC-04: lost sensor data forces SAFE in every mode except BOOT */
    if ((current != MODE_BOOT) &&
        (in->ms_since_valid_data >= SENSOR_TIMEOUT_MS)) {
        return MODE_SAFE;
    }

    switch (current) {
    case MODE_BOOT:
        /* OBC-01 */
        if (in->rate_dps > DETUMBLE_ENTER_DPS) {
            return MODE_DETUMBLE;
        }
        return MODE_NOMINAL;

    case MODE_DETUMBLE:
        /* OBC-05 */
        if (in->rate_dps < DETUMBLE_EXIT_DPS) {
            return MODE_NOMINAL;
        }
        return MODE_DETUMBLE;

    case MODE_NOMINAL:
        /* OBC-02 */
        if (in->soc_percent < SOC_LOW_PERCENT) {
            return MODE_LOW_POWER;
        }
        return MODE_NOMINAL;

    case MODE_LOW_POWER:
        /* OBC-03 */
        if (in->soc_percent > SOC_RECOVER_PERCENT) {
            return MODE_NOMINAL;
        }
        return MODE_LOW_POWER;

        case MODE_SAFE:
        /* OBC-06 */
        if (in->ms_valid_streak >= SAFE_RECOVERY_MS) {
            if (in->rate_dps > DETUMBLE_ENTER_DPS) {
                return MODE_DETUMBLE;
            }
            if (in->soc_percent > SOC_RECOVER_PERCENT) {
                return MODE_NOMINAL;
            }
            return MODE_LOW_POWER;
        }
        return MODE_SAFE;

    default:
        return MODE_SAFE;
    }
}

#ifndef MODE_H  /*
                 sim/obc_host.c  .>>>  #include "mode.h"       // 1st time mode.h is pasted
                #include "telemetry.h"  // 2nd time mode.h is pasted (indirectly!)
                */
#define MODE_H

#include <stdbool.h>
#include <stdint.h>

/* Operating modes of the satellite */
typedef enum {
    MODE_BOOT,
    MODE_DETUMBLE,
    MODE_NOMINAL,
    MODE_LOW_POWER,
    MODE_SAFE
} obc_mode_t;

/* Everything the mode logic needs to know, once per cycle */
typedef struct {
    float    soc_percent;          /* battery state of charge, 0 to 100 */
    float    rate_dps;             /* angular rate, degrees per second */
    uint32_t ms_since_valid_data;
    uint32_t ms_valid_streak;      /* how long data has been continuously valid */  /* time since last good sensor data */
} obc_inputs_t;

/* Thresholds taken from docs/requirements.md */
#define DETUMBLE_ENTER_DPS   2.0f   /* OBC-01 */
#define DETUMBLE_EXIT_DPS    0.5f   /* OBC-05 */
#define SOC_LOW_PERCENT      30.0f  /* OBC-02 */
#define SOC_RECOVER_PERCENT  40.0f  /* OBC-03 */
#define SENSOR_TIMEOUT_MS    5000U  /* OBC-04 */
#define SAFE_RECOVERY_MS     60000U /* OBC-06 */

/* Decide the next mode from the current mode and the inputs */
obc_mode_t mode_next(obc_mode_t current, const obc_inputs_t *in);


#endif

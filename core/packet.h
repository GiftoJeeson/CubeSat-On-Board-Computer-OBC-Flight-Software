#ifndef PACKET_H
#define PACKET_H

#include <stddef.h>
#include <stdint.h>
#include "mode.h"

#define PKT_SYNC             0xA5U
#define PKT_ID_HOUSEKEEPING  0x01U
#define PKT_HEADER_LEN       3U    /* sync, length, id */
#define PKT_CRC_LEN          2U
#define PKT_MAX_PAYLOAD      32U
#define HK_PAYLOAD_LEN       5U    /* mode (1) + battery (2) + spin (2) */
#define HK_PACKET_LEN        (PKT_HEADER_LEN + HK_PAYLOAD_LEN + PKT_CRC_LEN)

typedef struct {
    obc_mode_t mode;
    float      soc_percent;   /* 0 to 100, sent in steps of 0.1 */
    float      rate_dps;      /* 0 to 600, sent in steps of 0.01 */
} housekeeping_t;

typedef enum {
    PKT_OK = 0,
    PKT_ERR_SHORT,
    PKT_ERR_SYNC,
    PKT_ERR_LENGTH,
    PKT_ERR_CRC,
    PKT_ERR_PAYLOAD
} pkt_status_t;

/* CRC-16/CCITT-FALSE: polynomial 0x1021, start value 0xFFFF */
uint16_t crc16_ccitt(const uint8_t *data, size_t len);

/* Writes one housekeeping packet. Returns the number of bytes written, or 0 on error. */
size_t pkt_encode_hk(const housekeeping_t *hk, uint8_t *out, size_t out_size);

/* Checks and reads one housekeeping packet. */
pkt_status_t pkt_decode_hk(const uint8_t *buf, size_t len, housekeeping_t *hk);

#endif

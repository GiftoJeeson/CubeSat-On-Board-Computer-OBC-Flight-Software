#include "packet.h"

#define SOC_MAX_PERCENT   100.0f
#define RATE_MAX_DPS      600.0f

uint16_t crc16_ccitt(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFFU;
    size_t i;
    int bit;

    for (i = 0; i < len; i++) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (bit = 0; bit < 8; bit++) {
            if ((crc & 0x8000U) != 0U) {
                crc = (uint16_t)((crc << 1) ^ 0x1021U);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

/* Limit a value to 0..max_value, then convert to a whole number in steps of 1/scale. */
static uint16_t scale_clamped(float value, float scale, float max_value)
{
    float v = value;

    if (!(v >= 0.0f)) {          /* also catches "not a number" */
        v = 0.0f;
    }

    if (v > max_value) {
        v = max_value;
    }
    return (uint16_t)(v * scale + 0.5f);
}

size_t pkt_encode_hk(const housekeeping_t *hk, uint8_t *out, size_t out_size)
{
    uint16_t soc_x10;
    uint16_t rate_x100;
    uint16_t crc;

    if ((hk == NULL) || (out == NULL) || (out_size < HK_PACKET_LEN)) {
        return 0U;
    }

    soc_x10   = scale_clamped(hk->soc_percent, 10.0f, SOC_MAX_PERCENT);
    rate_x100 = scale_clamped(hk->rate_dps, 100.0f, RATE_MAX_DPS);

    out[0] = (uint8_t)PKT_SYNC;
    out[1] = (uint8_t)HK_PAYLOAD_LEN;
    out[2] = (uint8_t)PKT_ID_HOUSEKEEPING;
    out[3] = (uint8_t)hk->mode;
    out[4] = (uint8_t)(soc_x10 >> 8);
    out[5] = (uint8_t)(soc_x10 & 0xFFU);
    out[6] = (uint8_t)(rate_x100 >> 8);
    out[7] = (uint8_t)(rate_x100 & 0xFFU);

    crc = crc16_ccitt(out, PKT_HEADER_LEN + HK_PAYLOAD_LEN);
    out[8] = (uint8_t)(crc >> 8);
    out[9] = (uint8_t)(crc & 0xFFU);


    return HK_PACKET_LEN;
}

pkt_status_t pkt_decode_hk(const uint8_t *buf, size_t len, housekeeping_t *hk)
{
    size_t payload_len;
    size_t total;
    uint16_t crc_calc;
    uint16_t crc_rx;
    uint16_t soc_x10;
    uint16_t rate_x100;

    if ((buf == NULL) || (hk == NULL) || (len < (PKT_HEADER_LEN + PKT_CRC_LEN))) {
        return PKT_ERR_SHORT;
    }
    if (buf[0] != PKT_SYNC) {
        return PKT_ERR_SYNC;
    }

    payload_len = buf[1];
    if (payload_len > PKT_MAX_PAYLOAD) {
        return PKT_ERR_LENGTH;
    }
    total = PKT_HEADER_LEN + payload_len + PKT_CRC_LEN;
    if (len != total) {
        return PKT_ERR_LENGTH;
    }

    crc_calc = crc16_ccitt(buf, total - PKT_CRC_LEN);
    crc_rx = (uint16_t)(((uint16_t)buf[total - 2U] << 8) | buf[total - 1U]);
    if (crc_calc != crc_rx) {
        return PKT_ERR_CRC;

    }

    if ((buf[2] != PKT_ID_HOUSEKEEPING) || (payload_len != HK_PAYLOAD_LEN)) {
        return PKT_ERR_PAYLOAD;
    }
    if (buf[3] > (uint8_t)MODE_SAFE) {
        return PKT_ERR_PAYLOAD;
    }

    soc_x10   = (uint16_t)(((uint16_t)buf[4] << 8) | buf[5]);
    rate_x100 = (uint16_t)(((uint16_t)buf[6] << 8) | buf[7]);

    hk->mode        = (obc_mode_t)buf[3];
    hk->soc_percent = (float)soc_x10 / 10.0f;
    hk->rate_dps    = (float)rate_x100 / 100.0f;
    return PKT_OK;
}

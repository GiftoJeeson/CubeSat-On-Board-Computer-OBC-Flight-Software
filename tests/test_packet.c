#include <stdio.h>
#include <string.h>
#include "packet.h"

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK(condition)                                              \
    do {                                                              \
        tests_run++;                                                  \
        if (!(condition)) {                                           \
            tests_failed++;                                           \
            printf("FAIL at line %d: %s\n", __LINE__, #condition);    \
        }                                                             \
    } while (0)

static int near_value(float a, float b, float tolerance)
{
    float d = a - b;
    if (d < 0.0f) {
        d = -d;
    }
    return d < tolerance;
}

static housekeeping_t sample(void)
{
    housekeeping_t hk;
    hk.mode = MODE_NOMINAL;
    hk.soc_percent = 75.5f;
    hk.rate_dps = 0.25f;
    return hk;

}

/* CRC against the standard published test value */
static void test_crc(void)
{
    const uint8_t text[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };

    CHECK(crc16_ccitt(text, sizeof text) == 0x29B1U);
    CHECK(crc16_ccitt(text, 0U) == 0xFFFFU);
}

/* OBC-07: packet layout */
static void test_encode_layout(void)
{
    housekeeping_t hk = sample();
    uint8_t buf[HK_PACKET_LEN];

    CHECK(pkt_encode_hk(&hk, buf, sizeof buf) == HK_PACKET_LEN);
    CHECK(buf[0] == 0xA5U);
    CHECK(buf[1] == 5U);
    CHECK(buf[2] == 0x01U);
    CHECK(buf[3] == (uint8_t)MODE_NOMINAL);
    CHECK(buf[4] == 0x02U && buf[5] == 0xF3U);   /* 755 = 75.5 percent */
    CHECK(buf[6] == 0x00U && buf[7] == 0x19U);   /* 25 = 0.25 deg/s */
    CHECK(pkt_encode_hk(&hk, buf, sizeof buf - 1U) == 0U);
}

/* OBC-07: what goes in comes out */
static void test_round_trip(void)
{
    housekeeping_t in = sample();
    housekeeping_t out;

    uint8_t buf[HK_PACKET_LEN];
    size_t n = pkt_encode_hk(&in, buf, sizeof buf);

    CHECK(pkt_decode_hk(buf, n, &out) == PKT_OK);
    CHECK(out.mode == MODE_NOMINAL);
    CHECK(near_value(out.soc_percent, 75.5f, 0.05f));
    CHECK(near_value(out.rate_dps, 0.25f, 0.005f));
}

/* Values outside the allowed range are limited, not wrapped around */
static void test_clamping(void)
{
    housekeeping_t in = sample();
    housekeeping_t out;
    uint8_t buf[HK_PACKET_LEN];
    size_t n;

    in.soc_percent = 150.0f;
    in.rate_dps = -3.0f;
    n = pkt_encode_hk(&in, buf, sizeof buf);
    CHECK(pkt_decode_hk(buf, n, &out) == PKT_OK);
    CHECK(near_value(out.soc_percent, 100.0f, 0.05f));
    CHECK(near_value(out.rate_dps, 0.0f, 0.005f));
}

/* OBC-08: bad packets are rejected */
static void test_rejects_bad_packets(void)
{
    housekeeping_t in = sample();
    housekeeping_t out;
    uint8_t buf[HK_PACKET_LEN + 1U];
    size_t n = pkt_encode_hk(&in, buf, HK_PACKET_LEN);


    CHECK(pkt_decode_hk(buf, 4U, &out) == PKT_ERR_SHORT);
    CHECK(pkt_decode_hk(NULL, n, &out) == PKT_ERR_SHORT);

    buf[0] = 0x00U;
    CHECK(pkt_decode_hk(buf, n, &out) == PKT_ERR_SYNC);
    buf[0] = (uint8_t)PKT_SYNC;

    CHECK(pkt_decode_hk(buf, n - 1U, &out) == PKT_ERR_LENGTH);
    buf[n] = 0x00U;
    CHECK(pkt_decode_hk(buf, n + 1U, &out) == PKT_ERR_LENGTH);

    buf[1] = 33U;
    CHECK(pkt_decode_hk(buf, n, &out) == PKT_ERR_LENGTH);
    buf[1] = (uint8_t)HK_PAYLOAD_LEN;

    buf[4] ^= 0x01U;
    CHECK(pkt_decode_hk(buf, n, &out) == PKT_ERR_CRC);
}

/* A packet with a correct CRC but an impossible mode is still rejected */
static void test_rejects_invalid_mode(void)
{
    housekeeping_t in = sample();
    housekeeping_t out;
    uint8_t buf[HK_PACKET_LEN];
    size_t n;

    in.mode = (obc_mode_t)9;
    n = pkt_encode_hk(&in, buf, sizeof buf);
    CHECK(pkt_decode_hk(buf, n, &out) == PKT_ERR_PAYLOAD);
}


int main(void)
{
    test_crc();
    test_encode_layout();
    test_round_trip();
    test_clamping();
    test_rejects_bad_packets();
    test_rejects_invalid_mode();

    printf("Tests run: %d, failed: %d\n", tests_run, tests_failed);
    return (tests_failed == 0) ? 0 : 1;
}
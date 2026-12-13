#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "radar_track.h"

static int near(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }

static const radar_track_cfg_t CFG = { 0.6f, 1500, 3000, 2.0f, 1.5f };
static const radar_track_cfg_t CFG_LONG = { 0.6f, 5000, 10000, 2.0f, 1.5f };  /* lost_ms large so only the gate matters */

static radar_point_t P(float x, float y, float z) { radar_point_t p = { x, y, z, 0 }; return p; }

static void test_only_still_no_track(void) {
    radar_track_t t; radar_track_init(&t, &CFG);
    radar_point_t p[] = { P(0, 1, 0) };
    bool m[] = { false };
    float r[4];
    assert(radar_track_frame(&t, p, m, 1, 0, r, 4) == 0);
    assert(!t.active);
}

static void test_moving_seeds(void) {
    radar_track_t t; radar_track_init(&t, &CFG);
    radar_point_t p[] = { P(0, 1, 0) };
    bool m[] = { true };
    float r[4];
    assert(radar_track_frame(&t, p, m, 1, 0, r, 4) == 1);
    assert(near(r[0], 1.0f));
    assert(t.active);
}

static void test_still_in_gate_accepted_and_moves(void) {
    radar_track_t t; radar_track_init(&t, &CFG);
    radar_point_t p0[] = { P(0, 1, 0) };
    bool m0[] = { true };
    float r[4];
    radar_track_frame(&t, p0, m0, 1, 0, r, 4);
    radar_point_t p1[] = { P(0, 1.3f, 0) };
    bool m1[] = { false };
    assert(radar_track_frame(&t, p1, m1, 1, 100, r, 4) == 1);
    assert(near(r[0], 1.3f));
    assert(near(t.y, 1.3f));
}

static void test_still_outside_gate_rejected(void) {
    radar_track_t t; radar_track_init(&t, &CFG);
    radar_point_t p0[] = { P(0, 1, 0) };
    bool m0[] = { true };
    float r[4];
    radar_track_frame(&t, p0, m0, 1, 0, r, 4);
    radar_point_t p1[] = { P(0, 2.5f, 0) };
    bool m1[] = { false };
    assert(radar_track_frame(&t, p1, m1, 1, 100, r, 4) == 0);
    assert(near(t.y, 1.0f));
}

static void test_far_wall_never_accepted(void) {
    radar_track_t t; radar_track_init(&t, &CFG);
    radar_point_t p[] = { P(0, 1, 0), P(0.5f, 6, 0) };
    bool m[] = { true, false };
    float r[4];
    for (uint32_t now = 0; now <= 2000; now += 100)
        assert(radar_track_frame(&t, p, m, 2, now, r, 4) == 1);
}

static void test_lost_ms_expiry(void) {
    radar_track_t t; radar_track_init(&t, &CFG);
    radar_point_t p[] = { P(0, 1, 0) };
    bool m[] = { true };
    float r[4];
    radar_track_frame(&t, p, m, 1, 0, r, 4);
    assert(radar_track_frame(&t, NULL, NULL, 0, 1000, r, 4) == 0);
    assert(t.active);
    radar_track_frame(&t, NULL, NULL, 0, 1600, r, 4);
    assert(!t.active);
}

static void test_move_ms_expiry(void) {
    radar_track_t t; radar_track_init(&t, &CFG);
    radar_point_t p[] = { P(0, 1, 0) };
    bool m[] = { true };
    float r[4];
    radar_track_frame(&t, p, m, 1, 0, r, 4);
    radar_point_t s[] = { P(0, 1, 0) };
    bool sm[] = { false };
    for (uint32_t now = 500; now <= 3000; now += 500)
        assert(radar_track_frame(&t, s, sm, 1, now, r, 4) == 1);
    assert(t.active);
    assert(radar_track_frame(&t, s, sm, 1, 3100, r, 4) == 0);
    assert(!t.active);
}

static void test_millis_wrap(void) {
    radar_track_t t; radar_track_init(&t, &CFG);
    uint32_t t0 = UINT32_MAX - 100;
    radar_point_t p[] = { P(0, 1, 0) };
    bool m[] = { true };
    float r[4];
    radar_track_frame(&t, p, m, 1, t0, r, 4);
    assert(radar_track_frame(&t, p, m, 1, 900, r, 4) == 1);   /* 1001 ms later, still inside lost_ms */
    assert(t.active);

    radar_track_t u; radar_track_init(&u, &CFG);
    radar_track_frame(&u, p, m, 1, t0, r, 4);
    assert(radar_track_frame(&u, NULL, NULL, 0, 200, r, 4) == 0);   /* 301 ms after t0 across the wrap */
    assert(u.active);
    assert(radar_track_frame(&u, NULL, NULL, 0, 1600, r, 4) == 0);  /* 1701 ms after t0 > lost_ms */
    assert(!u.active);
}

static void test_gate_grows_with_silence(void) {
    radar_track_t t; radar_track_init(&t, &CFG_LONG);
    radar_point_t p0[] = { P(0, 1, 0) };
    bool m0[] = { true };
    float r[4];
    radar_track_frame(&t, p0, m0, 1, 0, r, 4);
    radar_point_t p1[] = { P(0, 2, 0) };          /* 1.0 m from the track */
    bool m1[] = { true };
    assert(radar_track_frame(&t, p1, m1, 1, 10, r, 4) == 0);      /* gate 0.62 m right after a detection */
    assert(radar_track_frame(&t, NULL, NULL, 0, 300, r, 4) == 0); /* no detections for 300 ms */
    assert(radar_track_frame(&t, p1, m1, 1, 300, r, 4) == 1);     /* gate 0.6 + 2.0*0.3 = 1.2 m */
    assert(near(t.y, 2.0f));
}

static void test_still_gate_not_grown(void) {
    radar_track_t t; radar_track_init(&t, &CFG_LONG);
    radar_point_t p0[] = { P(0, 1, 0) };
    bool m0[] = { true };
    float r[4];
    radar_track_frame(&t, p0, m0, 1, 0, r, 4);
    assert(radar_track_frame(&t, NULL, NULL, 0, 300, r, 4) == 0);
    radar_point_t s[] = { P(0, 2, 0) };           /* 1.0 m away, still */
    bool sm[] = { false };
    assert(radar_track_frame(&t, s, sm, 1, 300, r, 4) == 0);  /* still gate stays 0.6 m */
    assert(near(t.y, 1.0f));

    radar_track_t u; radar_track_init(&u, &CFG_LONG);
    radar_track_frame(&u, p0, m0, 1, 0, r, 4);
    assert(radar_track_frame(&u, NULL, NULL, 0, 300, r, 4) == 0);
    radar_point_t mv[] = { P(0, 2, 0) };          /* same spot, moving */
    bool mm[] = { true };
    assert(radar_track_frame(&u, mv, mm, 1, 300, r, 4) == 1);  /* moving gate 1.2 m */
}

static void test_gate_capped(void) {
    radar_track_t t; radar_track_init(&t, &CFG_LONG);
    radar_point_t p0[] = { P(0, 1, 0) };
    bool m0[] = { true };
    float r[4];
    radar_track_frame(&t, p0, m0, 1, 0, r, 4);
    assert(radar_track_frame(&t, NULL, NULL, 0, 1400, r, 4) == 0);
    radar_point_t p1[] = { P(0, 2.6f, 0) };       /* 1.6 m from the track: over gate_max_m */
    bool m1[] = { false };
    assert(radar_track_frame(&t, p1, m1, 1, 1400, r, 4) == 0);
    assert(t.active && near(t.y, 1.0f));
    radar_point_t mv_far[] = { P(0, 2.6f, 0) };   /* moving, 1.6 m: over the cap */
    bool mv_m[] = { true };
    assert(radar_track_frame(&t, mv_far, mv_m, 1, 1400, r, 4) == 0);
    assert(near(t.y, 1.0f));
    radar_point_t mv_near[] = { P(0, 2.4f, 0) };  /* moving, 1.4 m: inside the capped gate */
    assert(radar_track_frame(&t, mv_near, mv_m, 1, 1400, r, 4) == 1);
    assert(near(t.y, 2.4f));
}

int main(void) {
    test_only_still_no_track(); test_moving_seeds(); test_still_in_gate_accepted_and_moves();
    test_still_outside_gate_rejected(); test_far_wall_never_accepted(); test_lost_ms_expiry();
    test_move_ms_expiry(); test_millis_wrap(); test_gate_grows_with_silence(); test_still_gate_not_grown(); test_gate_capped();
    puts("track ok");
    return 0;
}

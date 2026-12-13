#ifndef RADAR_TRACK_H
#define RADAR_TRACK_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "radar_parser.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Moving points are gated at gate_m + max_speed_mps * dt (dt = time since the track was last seen), capped at
 * gate_max_m. Still points are gated at gate_m only, so a growing gate cannot pull the track onto a wall. */
typedef struct { float gate_m; uint32_t lost_ms, move_ms; float max_speed_mps, gate_max_m; } radar_track_cfg_t;
typedef struct {
    radar_track_cfg_t cfg;
    bool active;
    float x, y, z;
    uint32_t last_seen_ms, last_moving_ms;
} radar_track_t;

void radar_track_init(radar_track_t *t, const radar_track_cfg_t *cfg);

/* One frame's candidate points (finite, outside the exclusion box) with a moving flag each.
 * Writes the ranges of the points accepted as the target into out_r (up to cap), returns how many written. */
size_t radar_track_frame(radar_track_t *t, const radar_point_t *pts, const bool *moving, size_t n,
                         uint32_t now_ms, float *out_r, size_t cap);

#ifdef __cplusplus
}
#endif
#endif

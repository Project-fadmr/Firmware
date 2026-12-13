#include "radar_track.h"
#include <math.h>

static float range_of(const radar_point_t *p) {
    return sqrtf(p->x * p->x + p->y * p->y + p->z * p->z);
}

void radar_track_init(radar_track_t *t, const radar_track_cfg_t *cfg) {
    t->cfg = *cfg;
    t->active = false;
    t->x = t->y = t->z = 0;
    t->last_seen_ms = t->last_moving_ms = 0;
}

size_t radar_track_frame(radar_track_t *t, const radar_point_t *pts, const bool *moving, size_t n,
                         uint32_t now_ms, float *out_r, size_t cap) {
    /* unsigned subtraction keeps the elapsed time right across the millis() wrap */
    if (t->active && (now_ms - t->last_seen_ms > t->cfg.lost_ms || now_ms - t->last_moving_ms > t->cfg.move_ms))
        t->active = false;

    if (!t->active) {                                 /* seed from the nearest moving point only */
        size_t best = n;
        float best_r = 0;
        for (size_t i = 0; i < n; i++) {
            if (!moving[i]) continue;
            float r = range_of(&pts[i]);
            if (best == n || r < best_r) { best = i; best_r = r; }
        }
        if (best == n) return 0;
        t->x = pts[best].x; t->y = pts[best].y; t->z = pts[best].z;
        t->active = true;
        t->last_seen_ms = t->last_moving_ms = now_ms;
    }

    float gate = t->cfg.gate_m + t->cfg.max_speed_mps * (float)(now_ms - t->last_seen_ms) / 1000.0f;
    if (gate > t->cfg.gate_max_m) gate = t->cfg.gate_max_m;
    float grown2 = gate * gate, base2 = t->cfg.gate_m * t->cfg.gate_m;
    float sx = 0, sy = 0, sz = 0;
    size_t k = 0, written = 0;
    bool any_moving = false;
    for (size_t i = 0; i < n; i++) {
        float dx = pts[i].x - t->x, dy = pts[i].y - t->y, dz = pts[i].z - t->z;
        if (dx * dx + dy * dy + dz * dz > (moving[i] ? grown2 : base2)) continue;  /* still points stay in the base gate */
        sx += pts[i].x; sy += pts[i].y; sz += pts[i].z;
        k++;
        any_moving |= moving[i];
        if (written < cap) out_r[written++] = range_of(&pts[i]);
    }
    if (k) {
        t->x = sx / (float)k; t->y = sy / (float)k; t->z = sz / (float)k;
        t->last_seen_ms = now_ms;
        if (any_moving) t->last_moving_ms = now_ms;
    }
    return written;
}

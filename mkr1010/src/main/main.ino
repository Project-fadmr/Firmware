#include <bsp.h>
#include <display.h>
#include <espnow_drv.h>
#include <radar_parser.h>
#include <radar_track.h>
#include <math.h>

#define BRIGHTNESS 61
#define RED_M 1.5f           // a car 1.5 m from the rear wheel needs the warning earlier than before
#define YELLOW_M 3.0f
#define ARROW_DEADBAND_M 0.1f  // distance change per update below which the arrow keeps its direction; filters jitter
#define STILL_TOL_MPS 0.38f  // half the 0.76 m/s doppler step
#define GATE_M 0.6f          // person moves ~0.15 m per frame; points on a body spread ~0.5 m
#define TRACK_SPEED_MPS 2.0f // gate grows at this speed while the track is unseen: fastest target we follow (walking person); raise for bikes/cars
#define GATE_MAX_M 1.5f      // cap on the grown gate so a long gap cannot pull in a wall or a second person
#define TRACK_LOST_MS 1500   // drop the track after this long with no point in the gate
#define TRACK_MOVE_MS 3000   // drop it if no moving point was in the gate this long (stops it locking onto a wall)
#define UPDATE_MS 500
#define HOLD_MS 5000
#define WIN_MAX 128
#define FRAME_MAX 32        // candidate points per frame; extras are dropped
#define BOX_X -0.03f      // exclusion box centre (sensor coords, m); antenna leakage point (NINA capture 2026-12-13) sits here
#define BOX_Y 0.00f
#define BOX_Z -0.07f
#define BOX_H 0.10f       // half-size on each axis; points inside are dropped

static radar_parser_t parser;
static radar_track_t track;
static float win[WIN_MAX];  // target ranges since the last display update, written only in on_frame_done
static uint32_t win_n;
static radar_point_t frame_pts[FRAME_MAX];  // candidate points of the frame in progress
static bool frame_moving[FRAME_MAX];
static uint32_t frame_n;
static float own_speed_mps = 0;  // shortcut: fixed 0 until the speedometer is read; set it from the speedometer then

static bool in_box(const radar_point_t *pt) {
  return fabsf(pt->x - BOX_X) <= BOX_H && fabsf(pt->y - BOX_Y) <= BOX_H && fabsf(pt->z - BOX_Z) <= BOX_H;
}

// A still object seen from a moving radar closes at own speed times the cosine of its angle.
static bool is_still(const radar_point_t *pt, float r) {
  float cosine = r > 0 ? pt->y / r : 1;
  float expected = -own_speed_mps * cosine;
  return fabsf(pt->doppler - expected) <= STILL_TOL_MPS;
}

// Index 0 starts a new frame: drop the candidates of any frame the parser abandoned.
static void on_point(const radar_frame_t *f, uint32_t index, const radar_point_t *pt, void *) {
  float r = sqrtf(pt->x * pt->x + pt->y * pt->y + pt->z * pt->z);
  bool inside = in_box(pt);
  bool still = is_still(pt, r);
  if (index == 0) { Serial.print("MKR #"); Serial.print(f->frame_num); Serial.print(" p="); frame_n = 0; }  // DEBUG (temporary)
  Serial.print(" ("); Serial.print(pt->x, 2); Serial.print(","); Serial.print(pt->y, 2); Serial.print(","); Serial.print(pt->z, 2); Serial.print(","); Serial.print(pt->doppler, 2); Serial.print(")");  // DEBUG (temporary)
  if (inside) Serial.print("*");  // DEBUG (temporary)
  if (still) Serial.print("s");  // DEBUG (temporary)
  if (!isfinite(r) || inside) return;  // NaN or inf would break the tracker
  if (frame_n < FRAME_MAX) { frame_pts[frame_n] = *pt; frame_moving[frame_n++] = !still; }
}

static void on_frame_done(const radar_frame_t *f, void *) {
  if (!f->num_points) frame_n = 0;  // an abandoned frame may have left candidates; a frame with points resets at index 0
  size_t acc = radar_track_frame(&track, frame_pts, frame_moving, frame_n, millis(),
                                 win + win_n, WIN_MAX - win_n);
  win_n += acc;
  frame_n = 0;
  // DEBUG (temporary): per-frame dump, compare with the C3's "C3 #..." lines
  if (!f->num_points) { Serial.print("MKR #"); Serial.print(f->frame_num); Serial.print(" p="); }
  Serial.print(" acc="); Serial.print(acc);
  if (track.active) { Serial.print(" trk=("); Serial.print(track.x, 2); Serial.print(","); Serial.print(track.y, 2); Serial.print(","); Serial.print(track.z, 2); Serial.print(")"); }
  Serial.print("  n="); Serial.println(f->num_points);
}

// Processing plugs in here. f->data is only valid during this call.
// Keep it under ~4 ms, or wrap heavy work in espnow_drv_hold()/release().
static void frame_job(void *) {
  ep_frame_t f;
  while (espnow_drv_poll(&f)) radar_feed(&parser, f.data, f.len);
}

static void update_job(void *) {
  static uint32_t last_ms;
  static bool cleared;
  static float prev_d = NAN;  // displayed distance at the previous update with points; NAN = none
  static Direction dir;
  static bool have_dir;
  uint32_t pts = win_n;
  float sum = 0;
  for (uint32_t i = 0; i < pts; i++) sum += win[i];
  float d = pts ? sum / pts : 0;  // every range in win belongs to the target
  win_n = 0;
  Serial.print("pts="); Serial.print(pts); Serial.print(" [");
  for (uint32_t i = 0; i < pts; i++) { Serial.print(" "); Serial.print(win[i], 2); }
  Serial.print(" ] ");
  espnow_drv_stats_t st; espnow_drv_stats(&st);  // DEBUG (temporary)
  Serial.print("rx="); Serial.print(st.rx); Serial.print(" bad="); Serial.print(st.bad); Serial.print(" ");  // DEBUG (temporary)
  if (pts > 0) {
    last_ms = millis();
    cleared = false;
    float delta = d - prev_d;  // NAN on the first value, so no direction yet
    if (delta < -ARROW_DEADBAND_M) { dir = DIR_UP; have_dir = true; }
    else if (delta > ARROW_DEADBAND_M) { dir = DIR_DOWN; have_dir = true; }
    prev_d = d;
    Status s = d <= RED_M ? STATUS_RED : d <= YELLOW_M ? STATUS_YELLOW : STATUS_GREEN;
    sm_status(s);
    sm_value(d);
    if (have_dir) sm_arrow(dir, s); else sm_arrow_clear();
    sm_show();
    Serial.print("disp="); Serial.print(d, 2);
    Serial.print(" dir="); Serial.println(have_dir ? (dir == DIR_UP ? "up" : "down") : "-");  // DEBUG (temporary)
  } else if (!cleared && millis() - last_ms >= HOLD_MS) {
    cleared = true;
    prev_d = NAN;  // forget the distance and direction with the display
    have_dir = false;
    sm_clear();
    sm_show();
    Serial.println("clear");
  } else {
    Serial.println("hold");
  }
}

void setup() {
  Serial.begin(115200);
  bsp_init();
  sm_begin(BRIGHTNESS);
  radar_track_cfg_t tcfg = { GATE_M, TRACK_LOST_MS, TRACK_MOVE_MS, TRACK_SPEED_MPS, GATE_MAX_M };
  radar_track_init(&track, &tcfg);
  radar_init(&parser, on_point, on_frame_done, NULL);
  espnow_drv_init();
  bsp_sched_add(frame_job, nullptr, 1);
  bsp_sched_add(update_job, nullptr, UPDATE_MS);
}

void loop() { bsp_loop(); }

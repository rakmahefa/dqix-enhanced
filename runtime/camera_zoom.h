/* Camera zoom (Game > Camera zoom, settings.ini's camera_zoom, off by
 * default): the scene camera farther from what it looks at, driven by the
 * wheel and the right stick - the port plan's M4 (runtime/camera_zoom.c). */
#ifndef CAMERA_ZOOM_H
#define CAMERA_ZOOM_H

/* the option */
void camera_zoom_set(int on);
int camera_zoom_enabled(void);

/* the distance, in thousandths of the game's own (1000 = untouched, 4000 =
 * four times as far; clamped) - set by the wheel and the stick, saved in
 * settings.ini as camera_distance */
void camera_zoom_set_distance(int permille);
int camera_zoom_target(void);

/* the input: one mouse-wheel notch (up = in, clamped at the game's own
 * distance), and the right stick's Y axis once per frame (up = in, down =
 * out) */
void camera_zoom_wheel(int up);
void camera_zoom_stick(int y);

/* the wraps (wrap.txt's fork block): the scene camera's apply, its
 * projection builder's call, and the fog helper's per-frame call */
struct Cpu;
void wrap_camera_zoom_apply(struct Cpu* c);
void wrap_camera_zoom_near(struct Cpu* c);
void wrap_camera_zoom_fog(struct Cpu* c);

#endif

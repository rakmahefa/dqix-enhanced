/* text_box.h - the UI size port (the port plan's M6): the game's 3D
 * message and choice windows at a fixed size about the screen centre,
 * the GX push/scale/pop wraps. */
#ifndef DQIX_TEXT_BOX_H
#define DQIX_TEXT_BOX_H

/* The option (Graphics > UI size, experimental): 0 = scale with the
 * window (the default, the DS's own behaviour exactly), 2, 3 or 4 =
 * the windows as big as on a screen that many times the DS's, so a big
 * window shows more of the scene around them. */
void text_box_size_set(int multiple);
int text_box_size(void);

/* The frontend publishes once per frame: the main screen's height in
 * window points (what the UI size is measured against) and the Enhanced
 * 3D resolution (the sharpness floor; 1 = Classic, the identity). */
void text_box_set_frame(int display_points, int render_scale);

/* The touch mapping state, published by the choice-window wrap: *on is
 * non-zero while a 3D choice window is drawn shrunk and no 2D window is
 * up - the touch feed then maps a tap back through *k (fx32, 0x1000 =
 * 1.0) to where the game hit-tests it: p = a + (p - a) * 0x1000 / k
 * about the screen centre (128, 96). */
void text_box_choice_touch(int* on, int* k);

/* The wrapped entries (wrap.txt): the 3D message window and the choice
 * windows, the push/scale/pop around each (declared for the proof
 * harness; wrap.txt names them). */
void wrap_text_box_window(struct Cpu* c);
void wrap_text_box_choice(struct Cpu* c);

#endif

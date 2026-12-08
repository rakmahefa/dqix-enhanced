/* Fast forward speed (Game > Fast forward speed, settings.ini's
 * fast_forward_speed, 0 = no limit): the cap in 3D scenes - the port
 * plan's M5 (runtime/fast_forward.c). */
#ifndef FAST_FORWARD_H
#define FAST_FORWARD_H

/* the setting: 0 (no limit, the default), 2, 3 or 4; anything else is no
 * limit */
void fast_forward_speed_set(int speed);
int fast_forward_speed(void);

/* what the frame pacing holds to this frame: 0 = uncapped, else the speed
 * to hold (read once per frame by the frontend; the scene it rests on was
 * sampled at the last VBlank) */
int fast_forward_cap(void);

/* the wrap (wrap.txt's fork block): the game's VBlank IRQ handler, where
 * the scene is sampled once per VBlank */
struct Cpu;
void wrap_ff_pace(struct Cpu* c);

#endif

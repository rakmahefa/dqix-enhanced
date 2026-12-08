/* 60 FPS (Game > 60 FPS, settings.ini's fps60, off by default): the game
 * draws on every VBlank instead of every second one - the port plan's M5
 * (runtime/frame_rate.c). */
#ifndef FRAME_RATE_H
#define FRAME_RATE_H

void fps60_set(int on);
int fps60_enabled(void);

/* the wraps (wrap.txt's fork block): the game's VBlank IRQ handler (the
 * count the main loop waits on) and the float-to-int (the battle's slow
 * motion) */
struct Cpu;
void wrap_fps60_vblank(struct Cpu* c);
void wrap_fps60_ffix(struct Cpu* c);

#endif

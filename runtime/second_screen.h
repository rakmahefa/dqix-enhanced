/* second_screen.h - the 2nd-screen overlay port's exact half (the port
 * plan's M6): the battle's panels and windows read from the game's own
 * records at the swap, published for the widescreen battle HUD. */
#ifndef DQIX_SECOND_SCREEN_H
#define DQIX_SECOND_SCREEN_H

/* The battle HUD as the game's own battle object holds it (one snapshot
 * per presented frame; valid only while a battle runs). The panels are
 * in the party's order, their pixel x/y/height read straight from the
 * records; a window is "across" when it is not inside one panel (a
 * spells or items list); the results (experience, level up) are the
 * windows starting left of the commands. */
typedef struct {
    int valid;                      /* the records were read this frame */
    int panels;                     /* 0..4, the party's order on screen */
    int panel_x[4], panel_y[4], panel_h[4];
    int panel_tall[4];              /* the one choosing commands */
    int windows;                    /* any window open on the commands screen */
    int win_x0, win_y0, win_x1, win_y1;    /* their bounds */
    int across;                     /* a window across the panels */
    int results;                    /* the results over the panels */
    int res_x0, res_y0, res_x1, res_y1;
} SecondScreenHud;

/* The option (Graphics > Battle HUD: the game's own records,
 * experimental): 0 = the HUD keeps finding the panels in the picture
 * (frontend_sdl.c hud_update's own analysis), the swap wrap reads
 * nothing. */
void second_screen_exact_set(int on);
int second_screen_exact_enabled(void);

/* The last swap's read, or NULL when none: consumed by hud_update, which
 * prefers it to its own picture analysis while the option is on. The
 * pointer is stable until the next swap. */
const SecondScreenHud* second_screen_hud(void);

/* func_020d86d0 (main, wrap.txt second_screen): G3_SwapBuffers, where
 * the battle records are read once per presented frame (declared for the
 * proof harness; wrap.txt names the entry). */
void wrap_second_screen(struct Cpu* c);

#endif

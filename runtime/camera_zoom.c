/* Camera zoom (Game > Camera zoom, settings.ini's camera_zoom, off by
 * default): the scene camera sits farther from what it looks at, so a
 * bigger window shows more around the party. The port plan's M4, after
 * DQ9Recompiled's camera distance (src/hooks/camera_zoom.cpp; birabittoh,
 * MIT) - the wave's question was whether the camera hooks can drive the
 * game's own matrices from this fork's own controls, and they can: three
 * wraps, no code path invented.
 *
 * Their hooks sit mid-function (the dolly at the publish, the near plane at
 * the projection call, the fog at the lighting tail); this fork's seams:
 *  - the projection builder (Mat4x4_MaybeWriteFrustum, main 0x020c28a0)
 *    has exactly one caller, the scene camera's apply (func_0202e0a4) - the
 *    wrap runs once per camera build, at the apply's start, which is the
 *    moment their first hook takes. r3 carries the near plane (cam+0x68),
 *    r4 the camera, whose position (+0x120) and target (+0x12C) are final
 *    by then (their own comment). The wrap dollies the camera's own
 *    position out from its target along their line - integer-exact, their
 *    formula - and moves the near plane out with it (depth precision goes
 *    as near/distance^2, so at 2x the near plane must move out or decals
 *    start hiding behind what they sit on: their MovedNear, half the
 *    dolly at most, so nothing that was drawn gets cut).
 *  - the apply wrap (camera_zoom_apply) restores the camera's own position
 *    once the apply's copies are done: the view matrix, the published
 *    camera and everything derived saw the moved one; the game's own
 *    camera control keeps its own numbers - their sp-copy dolly leaves the
 *    object alone, and so does this, one frame later.
 *  - the fog: a camera moved back pushes every pixel deeper, so the map's
 *    fixed hardware fog curve would thicken over the whole scene. Their
 *    hook reshapes the curve at the lighting tail; this fork's seam is the
 *    fog helper (G3X_SetFog, main 0x020c54a4: r0 enable, r1 mode, r2
 *    shift, r3 offset, r7 the block, live to the density load), gated on
 *    the per-frame caller (LightingManager::RecomputeAdvancedLighting,
 *    0x02051d28) so the zone-change call and every other caller pass
 *    through. The resample is their exact math: the density table is
 *    resampled over the old curve's range as it lands in depth now, at
 *    the finest slope that still covers it.
 *
 * The scene gates are their TargetCameraDistancePermille translated onto
 * the bus (their dq9_scene.h): the zoom applies while walking around -
 * battles, field cutscenes, full-screen pages, the title and the boot keep
 * the game's own distance (a page's 3D model is framed beside its 2D
 * layout; moving the camera back would shrink it toward the centre, away
 * from the place the page keeps for it). Battles and pages switch at once;
 * everything else glides (their 0.2 s time constant, a fixed factor per
 * frame here, so replays are identical). The distance itself (1000 =
 * untouched, 4000 = four times as far) is set by the mouse wheel and the
 * right stick, like their runner's controls; it is saved in settings.ini
 * as camera_distance.
 *
 * The three deviations from their port, recorded in REVIEW.md: the dolly
 * lands on the struct before the apply's own adds (so the shake keeps its
 * own amplitude instead of scaling with the distance); the fog reads the
 * distance from this frame's wrap state instead of the published camera;
 * and maps with fixed fog (their redirect is a mid-function branch jump,
 * 0x02051D64 -> 0x02052208, no wrap can take it) keep the map's own fog -
 * zoomed out, the fog is thicker there, their own trade-off named in the
 * comment their redirect answers. Off by default: with the option off, or
 * at the untouched distance 1000, the wraps read and write nothing.
 *
 * Unverified on a real ROM here (the GPC2 rule): the seams are this fork's
 * own map (the projection builder's one caller; the fog helper's two), but
 * the register and offset meanings are DQ9Recompiled's documented reverse
 * engineering. Experimental while it is. Deterministic: it scales words
 * the game itself wrote, by the permille it holds, and resamples the fog
 * table the game itself filled. */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "nds.h"

#include "camera_zoom.h"

#define APPLY_FUNC        0x0202e0a4u /* func_0202e0a4: the scene camera's apply */
#define LIGHTING_FRAME    0x02051d28u /* LightingManager::RecomputeAdvancedLighting */
/* the gate covers the whole function body on both regions: the European
 * ROM shifts main-module code +0x10 above 0x0200FB20 (tools/region.py),
 * so the EU body rides at [0x02051d38, 0x02051d38+0x514); the size below
 * spans both from the USA start, the M5 dive's named follow-up fix (the
 * next main-module function is 8 bytes and makes no calls) */
#define LIGHTING_FRAME_SZ 0x52Cu

#define CAM_POSITION 0x120u  /* the camera's own position, three fx32 */
#define CAM_TARGET   0x12Cu  /* and what it looks at */

#define PROJECTION   0x0210A018u /* the applied projection (MtxFx44, row-major) */

#define FOG_SHIFT   0x54u  /* the fog block (r7 at the tail): shift, */
#define FOG_OFFSET  0x58u  /* offset, colour +0x5C, alpha +0x60, */
#define FOG_TABLE   0x64u  /* 32 densities */
#define FOG_ENTRIES 32
#define FOG_MAX_SHIFT 10

/* how far the near plane may move out: this share of the dolly (their
 * constant - whatever was in front of the original camera is at least the
 * dolly farther from the moved one, so half the dolly cuts nothing) */
#define NEAR_SHARE_OF_DOLLY 0.5

/* ---- the option's state -------------------------------------------------- */

static int g_camera_zoom;            /* the option, off by default */
static int g_distance = 1000;        /* the target, in thousandths (1000..4000) */
static double g_permille = 1000;     /* the eased distance the camera sits at */

/* this frame's apply, for the restore and the fog */
static int g_restore;
static uint32_t g_restore_cam;
static int32_t g_restore_pos[3];

/* this frame's fog facts (the fog wrap runs later in the frame) */
static int g_fog_active;
static double g_fog_k, g_fog_d_orig, g_fog_near_orig;

/* the distance follows its target smoothly (their 0.2 s time constant at
 * 60 FPS; a fixed factor per frame, not a wall-clock one, so a replay is
 * identical). Battles and full-screen pages switch at once: their scenes
 * start on a camera of their own, which must not open zoomed out. */
#define EASE_PER_FRAME (1.0 - exp(-1.0 / 12.0))

static double clamp_distance(int p) {
    if (p < 1000) p = 1000;
    if (p > 4000) p = 4000;
    return p;
}

void camera_zoom_set(int on) { g_camera_zoom = on != 0; }
int camera_zoom_enabled(void) { return g_camera_zoom; }

void camera_zoom_set_distance(int permille) { g_distance = (int)clamp_distance(permille); }
int camera_zoom_target(void) { return g_distance; }

/* the mouse wheel: one notch out (or in, clamped at the game's own) */
void camera_zoom_wheel(int up) {
    if (!g_camera_zoom) return;
    g_distance = (int)clamp_distance(g_distance + (up ? -100 : 100));
}

/* the right stick's Y axis, once per frame: up pulls the camera in
 * (clamped at the game's own distance), down moves it out */
#define STICK_DEAD 9000
void camera_zoom_stick(int y) {
    if (!g_camera_zoom || (y < STICK_DEAD && y > -STICK_DEAD)) return;
    const int m = y < 0 ? -y : y;
    const int step = (m - STICK_DEAD) * 120 / (32767 - STICK_DEAD);
    g_distance = (int)clamp_distance(g_distance + (y > 0 ? step : -step));
}

/* ---- the scene, from the guest's own state (their dq9_scene.h) ---------- */

#define CTX           0x020F33D8u /* the main loop's context */
#define OVERLAY_BANK  0x01FFD348u /* the overlay loader's slot table (ITCM) */
#define OVERLAY_SLOTS 0x01FFD364u

static int loaded_overlay(int slot) {
    const uint32_t bank = mem_read32(OVERLAY_BANK);
    return (int8_t)mem_read8(OVERLAY_SLOTS + 6 * bank + slot);
}

/* the game proper: modes 0, 4, 5 and 9, and a new game once its 2D
 * prologue is past the byte at ctx+25556; the boot and title run in 6 */
static int game_mode_running(void) {
    switch (mem_read8(CTX + 4)) {
    case 0: case 4: case 5: case 9: return 1;
    case 2: return mem_read8(CTX + 25556) != 0;
    default: return 0;
    }
}

/* a battle routes engine A to the top LCD (POWCNT1 bit 15) for as long as
 * it runs; the field keeps it on the bottom one */
static int in_battle(void) {
    return (mem_read16(0x04000304u) & 0x8000u) != 0;
}

/* the field (walking, towns, dungeons) runs from overlay 17 in slot 2 */
static int field_loaded(void) { return loaded_overlay(2) == 17; }

/* a field cutscene: the camera stops following the hero (the follow word
 * at camera+568 clear), or a story event sits at the field task queue's
 * head (type 4, the title's opening 0x2D) */
static int field_cutscene(void) {
    if (!field_loaded()) return 0;
    {
        const uint32_t camera = mem_read32(CTX + 0x3B0);
        if (camera >= 0x027E0000u && camera + 572u <= 0x027E4000u &&
            mem_read32(camera + 568) == 0)
            return 1;
    }
    {
        const uint32_t field = mem_read32(0x021D82E0u + 4);
        if (field < 0x02000000u || field + 0x4400u > 0x02400000u) return 0;
        const uint32_t queue = mem_read32(field + 14076);
        if (queue < 0x02000000u || queue + 4u > 0x02400000u) return 0;
        const uint32_t head = mem_read32(queue);
        if (head < 0x02000000u || head + 1u > 0x02400000u) return 0;
        const uint8_t type = mem_read8(head);
        return type == 4 || type == 0x2D;
    }
}

/* ---- full-screen pages, left as on the DS by the camera distance -------
 * their dq9_scene.h, translated. Engine A's BG1CNT (0x0400000A) is the
 * page tell: the field keeps 0x0004 there, the camp menu 0x1D02, and each
 * page its own screen base, which the overlays left loaded do not blur. */

static int records_list_page(void) {
    if (loaded_overlay(0) != 4) return 0;
    const uint16_t bg1 = mem_read16(0x0400000Au);
    const uint16_t bg2 = mem_read16(0x0400000Cu);
    return (bg1 == 0x1C08 && bg2 == 0x1D09) || (bg1 == 0x0E00 && bg2 == 0x0F01);
}

static int records_page(void) {
    if (records_list_page()) return 1;
    const int menu = loaded_overlay(1);
    if (menu != 8 && menu != 14) return 0;
    const uint16_t bg1 = mem_read16(0x0400000Au);
    if (menu == 8 && bg1 == 0x1D00 && loaded_overlay(0) == 6) return 1;  /* the Alchenomicon */
    const int screen_base = (bg1 >> 8) & 0x1F;
    if (screen_base != 30 && screen_base != 31) return 0;
    const uint16_t blend = mem_read16(0x04000050u);   /* the accolade popup dims: 0x00D7 */
    return blend == 0x0241 || blend == 0x00D7;
}

static int character_page(void) {
    const uint16_t bg1 = mem_read16(0x0400000Au);
    if (bg1 == 0x1D00) return loaded_overlay(0) == 4;          /* Attributes */
    if (bg1 != 0x1D03) return 0;                               /* equipment / creation */
    return loaded_overlay(0) == 5 || loaded_overlay(1) == 9;
}

static int inn_page(void) {
    const uint16_t bg1 = mem_read16(0x0400000Au);
    const uint16_t bg0 = mem_read16(0x04000008u);
    if (bg1 == 0x1D00) return loaded_overlay(0) == 6;          /* the Krak Pot */
    if (bg1 == 0x1D01 && bg0 == 0 && mem_read16(0x0400000Cu) == 0x1E02)
        return loaded_overlay(0) == 6;                         /* its try-your-luck screen */
    if (bg1 == 0x0F01) return bg0 == 0;                        /* canvass for guests */
    const uint16_t bg3 = mem_read16(0x0400000Eu);
    return (bg1 == 0x0D09 && bg3 == 0x0F03) || (bg1 == 0x0D08 && bg3 == 0x0F02);  /* the guestbook */
}

static int treasure_map_page(void) {
    return mem_read16(0x0400000Au) == 0x1D01 &&
           mem_read16(0x0400000Cu) == 0x1E02 &&
           mem_read16(0x04000008u) == 0 &&
           loaded_overlay(0) == 4;
}

static int full_screen_page(void) {
    return records_page() || character_page() || inn_page() || treasure_map_page();
}

/* ---- the eased distance, once per camera build -------------------------- */

static void update_distance(void) {
    double target = 1000;
    int instant = 0;
    if (g_distance > 1000) {
        /* their gates, cheapest read first: the title and boot (the mode
         * byte) and battles (POWCNT1) keep the game's own distance at
         * once; cutscenes glide in and out; the pages switch at once */
        if (!game_mode_running()) { target = 1000; instant = 1; }
        else if (in_battle()) { target = 1000; instant = 1; }
        else if (full_screen_page()) { target = 1000; instant = 1; }
        else if (field_cutscene()) { target = 1000; instant = 0; }
        else { target = g_distance; instant = 0; }
    }
    if (instant)
        g_permille = target;
    else {
        g_permille += (target - g_permille) * EASE_PER_FRAME;
        if (fabs(target - g_permille) < 1.0) g_permille = target;
    }
}

/* ---- wrap: the projection builder's call --------------------------------
 * Mat4x4_MaybeWriteFrustum (main 0x020c28a0), whose only caller is the
 * scene camera's apply - so this is the apply's own moment: the camera
 * (r4) is final, the near plane rides r3, and every copy the apply makes
 * of the position still lies ahead of it. */
void wrap_camera_zoom_near_orig(Cpu* c);
void wrap_camera_zoom_near(Cpu* c) {
    if (g_camera_zoom) {
        update_distance();
        g_fog_active = 0;
        if (g_permille > 1000.5) {
            const int permille = (int)(g_permille + 0.5);
            const double k = permille / 1000.0;
            const uint32_t cam = c->r[4];
            int32_t pos[3], tgt[3];
            double d2 = 0;
            for (int axis = 0; axis < 3; axis++) {
                pos[axis] = (int32_t)mem_read32(cam + CAM_POSITION + 4u * axis);
                tgt[axis] = (int32_t)mem_read32(cam + CAM_TARGET + 4u * axis);
                const double d = (double)(pos[axis] - tgt[axis]);
                d2 += d * d;
            }
            const double target = sqrt(d2) / 4096.0;   /* fx32 -> world units */
            const double near = (int32_t)c->r[3] / 4096.0;
            if (target > 0) {
                /* the dolly: the position moves out along its own line from
                 * the target, exactly (integer arithmetic, their formula) */
                for (int axis = 0; axis < 3; axis++) {
                    const int64_t offset =
                        (int64_t)(pos[axis] - tgt[axis]) * permille / 1000;
                    mem_write32(cam + CAM_POSITION + 4u * axis,
                                (uint32_t)(tgt[axis] + offset));
                }
                g_restore = 1;
                g_restore_cam = cam;
                memcpy(g_restore_pos, pos, sizeof pos);
                g_fog_active = 1;
                g_fog_k = k;
                g_fog_d_orig = target;
                g_fog_near_orig = near;
                /* the near plane out with the camera, at most half the
                 * dolly (their MovedNear), so depth precision at the
                 * target keeps what it had at 100% and nothing that was
                 * drawn gets cut */
                if (near > 0) {
                    double moved = near * k * k;
                    const double cap = near + NEAR_SHARE_OF_DOLLY * (k - 1.0) * target;
                    if (moved > cap) moved = cap;
                    c->r[3] = (uint32_t)(int32_t)lround(moved * 4096.0);
                }
            }
        }
    }
    wrap_camera_zoom_near_orig(c);
}

/* ---- wrap: the scene camera's apply ---------------------------------------
 * func_0202e0a4 (main). The dolly happened at its projection call; by the
 * time the apply returns, the view matrix is built and the camera
 * published, all from the moved position - and the camera's own state goes
 * back to the game's, as their sp-copy dolly leaves it. */
void wrap_camera_zoom_apply_orig(Cpu* c);
void wrap_camera_zoom_apply(Cpu* c) {
    wrap_camera_zoom_apply_orig(c);
    if (g_restore) {
        for (int axis = 0; axis < 3; axis++)
            mem_write32(g_restore_cam + CAM_POSITION + 4u * axis,
                        (uint32_t)g_restore_pos[axis]);
        g_restore = 0;
    }
}

/* ---- the fog reshape (their Dq9CameraDistanceFog, their math) -------------
 * Z-buffer depth of a point at view distance d, for a projection with
 * z_ndc = a - b / d: the hardware stores (z/w) * 0x4000 + 0x3FFF. */

typedef struct { double a, b; } DepthMap;

static double depth_of(const DepthMap* m, double dist) {
    if (!(dist > 0) || dist > 1e30) return 0x4000 * m->a + 0x3FFF;
    return 0x4000 * (m->a - m->b / dist) + 0x3FFF;
}
static double distance_of(const DepthMap* m, double depth) {
    const double denom = m->a - (depth - 0x3FFF) / 0x4000;
    return denom > 0 ? m->b / denom : 1e30;
}

/* the hardware's density at `depth`: entry k sits at offset + (k+1) steps,
 * linear in between, the first entry before and the last after */
static double fog_density(const uint8_t* table, double offset, int shift,
                          double depth) {
    double t = (depth - offset) * (double)(1 << shift) / 0x400;
    if (t <= 1) return table[0];
    if (t >= FOG_ENTRIES) return table[FOG_ENTRIES - 1];
    const int k = (int)t;
    const double frac = t - k;
    return table[k - 1] * (1 - frac) + table[k] * frac;
}

/* ---- wrap: the fog helper's per-frame call --------------------------------
 * G3X_SetFog (main 0x020c54a4: r0 enable, r1 mode, r2 shift, r3 offset; r7
 * the fog block, callee-saved and live through the density load that
 * follows). Gated on the per-frame caller (LightingManager::
 * RecomputeAdvancedLighting), so the zone-change setup and the helper's
 * other callers pass through. The block's densities are loaded from r7
 * after this call, and the shift and offset were read from it before - the
 * reshape rewrites the block and both arguments, and the game's own loads
 * send it all to the hardware. */
void wrap_camera_zoom_fog_orig(Cpu* c);
void wrap_camera_zoom_fog(Cpu* c) {
    if (g_camera_zoom && g_fog_active && g_fog_near_orig > 0 && g_fog_k > 1.0005 &&
        c->r[14] - LIGHTING_FRAME < LIGHTING_FRAME_SZ) {
        const uint32_t block = c->r[7];

        /* the applied projection (moved near plane, the game's far one);
         * perspective only: m[2][3] = -scaleW, m[3][3] = 0 */
        const int32_t m23 = (int32_t)mem_read32(PROJECTION + 11 * 4u);
        if (m23 != 0 && (int32_t)mem_read32(PROJECTION + 15 * 4u) == 0) {
            const DepthMap map = {
                (double)(int32_t)mem_read32(PROJECTION + 10 * 4u) / m23,
                (double)(int32_t)mem_read32(PROJECTION + 14 * 4u) / m23 };
            /* the game's own projection: the far plane is the applied
             * one's, the near plane the one the near wrap saw before it
             * moved it out */
            const double far = map.b / (map.a - 1);
            const double near = g_fog_near_orig;
            if (map.b > 0 && map.a > 1 && near > 0 && near < far) {
                const DepthMap old_map = { (far + near) / (far - near),
                                           2 * far * near / (far - near) };
                /* the dolly: every view depth grew by this much */
                const double dolly = g_fog_d_orig * (g_fog_k - 1.0);

                const int shift = (int32_t)mem_read32(block + FOG_SHIFT) & 0xF;
                const double offset = (int32_t)mem_read32(block + FOG_OFFSET) & 0x7FFF;
                uint8_t table[FOG_ENTRIES];
                for (int k = 0; k < FOG_ENTRIES; k++)
                    table[k] = mem_read8(block + FOG_TABLE + (uint32_t)k) & 0x7F;

                /* the old curve only changes between entry 0 and entry 31:
                 * its range, landed in depth now */
                const double step = (double)(0x400 >> shift);
                const double lo = depth_of(&map, distance_of(&old_map, offset + step) + dolly);
                const double hi = depth_of(&map, distance_of(&old_map, offset + FOG_ENTRIES * step) + dolly);
                int new_shift = 0;
                while (new_shift < FOG_MAX_SHIFT &&
                       (FOG_ENTRIES - 1) * (double)(0x400 >> (new_shift + 1)) >= hi - lo)
                    ++new_shift;
                const int new_step = 0x400 >> new_shift;
                long new_offset = lround(lo) - new_step;
                if (new_offset < 0) new_offset = 0;
                if (new_offset > 0x7FFF) new_offset = 0x7FFF;

                for (int k = 0; k < FOG_ENTRIES; k++) {
                    double dist = distance_of(&map, (double)new_offset + (double)(k + 1) * new_step) - dolly;
                    const double old_depth = dist > 0 ? depth_of(&old_map, dist) : -1e30;
                    double density = fog_density(table, offset, shift, old_depth);
                    if (density < 0) density = 0;
                    if (density > 127) density = 127;
                    mem_write8(block + FOG_TABLE + (uint32_t)k, (uint8_t)lround(density));
                }
                mem_write32(block + FOG_SHIFT, (uint32_t)new_shift);
                mem_write32(block + FOG_OFFSET, (uint32_t)new_offset);
                c->r[2] = (uint32_t)new_shift;   /* the call's own args, */
                c->r[3] = (uint32_t)new_offset;  /* loaded from the block */
            }
        }
    }
    wrap_camera_zoom_fog_orig(c);
}

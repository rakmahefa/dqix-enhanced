/* Billboard quads (Game > Billboard quads, settings.ini's
 * billboard_quads, off by default): upright sprites that face the
 * camera - the standing torches in churches, and a few other models -
 * draw slanted on a DS, one side higher and farther away than the
 * other, because their quad is turned about its vertical axis in the
 * model data itself (about 22 degrees for the torches). The wrap turns
 * such a quad into the model's XY plane before it is sent, so it faces
 * the camera like the other sprites. The port plan's M3, after
 * DQ9Recompiled's billboard quads (src/hooks/billboard_quads.cpp and
 * its sites in config/hooks/dq9_arm9.toml; birabittoh, MIT).
 *
 * Their hooks sit at the entries of NNS G3D's BBY node command and the
 * shape command that follows it (EU 0x020B5404 / 0x020B4BFC - in this
 * fork's USA map the same two entries are RenderCommand_8 at 0x020B53F4
 * and RenderCommand_5 at 0x020B4BEC, exactly the -0x10 the region shift
 * gives for that range; the command table at 0x020F1E28 reaches them
 * the same way). Both are clean function entries, so the marks pass to
 * the runtime as wraps: the node marks the next shape, and the shape
 * command - the game's own tests first: drawn, with a material, not
 * skipped - looks its shape up in the dictionary and straightens the
 * one quad it draws. The display-list walker and the rotation are
 * theirs, ported line for line (GBATEK's parameter counts; a shape with
 * matrices, relative vertices or more than one quad is left alone).
 *
 * Off by default: with the option off the wraps only pass through and
 * the sprites stand as on the DS. Unverified on a real ROM here (the
 * GPC2 rule): the entries are this fork's own SDK-named map, the render
 * state and shape dictionary layout is DQ9Recompiled's documented
 * reverse engineering. Experimental while it is. Deterministic: it only
 * rewrites coordinates the game itself is about to send, in place,
 * inside the model data it loaded. */
#include <math.h>

#include "nds.h"

#include "billboard_quads.h"

/* set by the BBY node command, used by the shape command that follows */
static int g_billboard_pending;

/* Parameter words of each geometry command (GBATEK); -1 for the ones a
 * shape's display list should not hold. Their table, kept exactly. */
static int param_count(uint8_t op) {
    switch (op) {
        case 0x00: case 0x11: case 0x15: case 0x41: return 0;
        case 0x10: case 0x12: case 0x13: case 0x14: return 1;
        case 0x16: case 0x18: return 16;
        case 0x17: case 0x19: return 12;
        case 0x1A: return 9;
        case 0x1B: case 0x1C: return 3;
        case 0x20: case 0x21: case 0x22: case 0x24: case 0x25: case 0x26:
        case 0x27: case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x30:
        case 0x31: case 0x32: case 0x33: case 0x40: return 1;
        case 0x23: return 2;
        case 0x34: return 32;
        default: return -1;
    }
}

static int32_t low16(uint32_t w) { return (int16_t)(w & 0xFFFFu); }
static int32_t high16(uint32_t w) { return (int16_t)(w >> 16); }
static uint32_t pack16(int32_t lo, int32_t hi) {
    return ((uint32_t)hi << 16) | ((uint32_t)lo & 0xFFFFu);
}

typedef struct { uint8_t op; uint32_t param; int32_t x, y, z; } QuadVertex;

/* The display list's one quad, if that is all it draws and its first
 * vertex is absolute (VTX_16), so every coordinate is known. */
static int read_quad(uint32_t dl, uint32_t size, QuadVertex quad[4]) {
    if (size == 0u || size > 0x400u || (dl & 3u) != 0u ||
        dl - 0x02000000u >= 0x00400000u)
        return 0;
    const uint32_t end = dl + size;
    int begins = 0, count = 0, known = 0;
    int32_t x = 0, y = 0, z = 0;
    uint32_t p = dl;
    while (p < end) {
        const uint32_t ops = mem_read32(p);
        p += 4u;
        for (int k = 0; k < 4; ++k) {
            const uint8_t op = (uint8_t)(ops >> (8 * k));
            const int n = param_count(op);
            if (n < 0 || (op >= 0x10 && op <= 0x1C)) return 0;   /* unknown, or matrices */
            if (p + 4u * (uint32_t)n > end) return 0;
            const uint32_t w = n > 0 ? mem_read32(p) : 0u;
            switch (op) {
                case 0x40:
                    if ((w & 3u) != 1u || ++begins > 1) return 0; /* quads only, one begin */
                    break;
                case 0x24: case 0x28: return 0;                  /* VTX_10, VTX_DIFF */
                case 0x23:
                    x = low16(w); y = high16(w);
                    z = low16(mem_read32(p + 4u));
                    known = 1;
                    break;
                case 0x25: x = low16(w); y = high16(w); break;
                case 0x26: x = low16(w); z = high16(w); break;
                case 0x27: y = low16(w); z = high16(w); break;
                default: break;
            }
            if (op >= 0x23 && op <= 0x27) {
                if (!known || begins != 1 || count >= 4) return 0;
                quad[count].op = op; quad[count].param = p;
                quad[count].x = x; quad[count].y = y; quad[count].z = z;
                count++;
            }
            p += 4u * (uint32_t)n;
        }
    }
    return count == 4;
}

/* Turned less than this, or more (a quad seen from the side), it is
 * left alone. Their bounds, kept. */
#define DEGREE (3.14159265358979323846 / 180.0)
#define MIN_TURN (0.5 * DEGREE)
#define MAX_TURN (60.0 * DEGREE)

static void straighten_quad(uint32_t dl, uint32_t size) {
    QuadVertex quad[4];
    if (!read_quad(dl, size, quad)) return;

    /* an upright quad: two vertical edges, each two vertices at one (x, z) */
    const QuadVertex a = quad[0];
    int other = -1, same = 0;
    for (int i = 1; i < 4; ++i) {
        if (quad[i].x == a.x && quad[i].z == a.z) ++same;
        else if (other < 0) other = i;
        else if (quad[i].x != quad[other].x || quad[i].z != quad[other].z) return;
    }
    if (same != 1 || other < 0) return;
    const QuadVertex b = quad[other];
    const double dx = (double)b.x - a.x, dz = (double)b.z - a.z;
    if (dz == 0 || dx == 0) return;
    const double turn = atan(dz / dx);
    if (fabs(turn) < MIN_TURN || fabs(turn) > MAX_TURN) return;

    /* turn both edges about the quad's middle, into the plane z = middle */
    const double cx = ((double)a.x + b.x) / 2, cz = ((double)a.z + b.z) / 2;
    const double c = cos(-turn), s = sin(-turn);
    int32_t new_x[2], new_z = (int32_t)lround(cz);
    const double ex[2] = { (double)a.x - cx, (double)b.x - cx };
    const double ez[2] = { (double)a.z - cz, (double)b.z - cz };
    for (int e = 0; e < 2; ++e) {
        /* rotation about Y as the geometry engine applies it to (x, z) */
        new_x[e] = (int32_t)lround(cx + ex[e] * c - ez[e] * s);
        if (new_x[e] < -32768 || new_x[e] > 32767) return;
    }
    if (new_z < -32768 || new_z > 32767) return;

    for (int i = 0; i < 4; ++i) {
        QuadVertex* v = &quad[i];
        const int32_t x = new_x[(v->x == a.x && v->z == a.z) ? 0 : 1];
        switch (v->op) {
            case 0x23:
                mem_write32(v->param, pack16(x, v->y));
                mem_write32(v->param + 4u,
                            (mem_read32(v->param + 4u) & 0xFFFF0000u) |
                                ((uint32_t)new_z & 0xFFFFu));
                break;
            case 0x25: mem_write32(v->param, pack16(x, v->y)); break;
            case 0x26: mem_write32(v->param, pack16(x, new_z)); break;
            case 0x27: mem_write32(v->param, pack16(v->y, new_z)); break;
            default: break;
        }
    }
}

/* RenderCommand_8 (main 020b53f4, wrap.txt): NNS G3D's BBY node
 * command. The shape command that follows is its billboard. */
void wrap_billboard_node_orig(Cpu* c);
void wrap_billboard_node(Cpu* c) {
    g_billboard_pending = billboard_quads_enabled();
    wrap_billboard_node_orig(c);
}

/* RenderCommand_5 (main 020b4bec, wrap.txt): the shape command (r0 =
 * render state). The shape after a BBY node is its billboard: straighten
 * its quad before the command draws it. */
void wrap_billboard_shape_orig(Cpu* c);
void wrap_billboard_shape(Cpu* c) {
    if (g_billboard_pending) {
        g_billboard_pending = 0;
        const uint32_t rs = c->r[0];
        /* the command's own tests: drawn, with a material, not skipped */
        const uint32_t flag = mem_read32(rs + 8u);
        if ((flag & 0x200u) == 0u && (flag & 1u) != 0u && (flag & 2u) == 0u) {
            /* the shape dictionary (rs + 0xDC) and the command's shape index */
            const uint32_t dict = mem_read32(rs + 0xDCu);
            if (dict - 0x02000000u < 0x00400000u) {
                const uint32_t index = mem_read8(mem_read32(rs) + 1u);
                if (index < mem_read8(dict + 1u)) {
                    const uint32_t data = dict + mem_read16(dict + 6u);
                    const uint32_t entry = data + 4u + (uint32_t)mem_read16(data) * index;
                    const uint32_t shape = dict + mem_read32(entry);
                    /* NNSG3dResShp: the display list's offset and size */
                    straighten_quad(shape + mem_read32(shape + 8u),
                                    mem_read32(shape + 12u));
                }
            }
        }
    }
    wrap_billboard_shape_orig(c);
}

static int g_billboard_quads;

void billboard_quads_set(int on) { g_billboard_quads = on != 0; }
int billboard_quads_enabled(void) { return g_billboard_quads; }

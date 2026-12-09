/* Native dispatch entries for Nitro SDK thread/context routines.
 *
 * Full ROM builds normally get wrappers for these addresses in their
 * generated dispatch tables (hle.txt / hle7.txt). The Android launcher,
 * however, ships the runtime with empty game tables. Keep the same HLE
 * replacements available there, without making the launcher carry generated
 * game code.
 *
 * hle.txt contains USA addresses. tools/region.py applies the European main
 * module's +0x10 insertion to OS_SaveContext and OS_LoadContext; the ITCM
 * handler is outside that module and does not move. ARM7 addresses are the
 * same for both supported regions.
 */
#include "nds.h"
#include "threads_hle.h"

void hle_OS_SaveContext(Cpu* c);
void hle_OS_LoadContext(Cpu* c);
void hle_OS_IrqHandler_ThreadSwitch(Cpu* c);
void fn_a7w_037fca58(Cpu* c);
void fn_a7w_037fca8c(Cpu* c);
void fn_a7w_037fb528(Cpu* c);

#define HLE_ENTRY(address, function, label) \
    { -1, (address), 4, (function), (label) }

static const RecompFunc g_arm9_usa[] = {
    HLE_ENTRY(0x020C7D34u, hle_OS_SaveContext, "OS_SaveContext (HLE)"),
    HLE_ENTRY(0x020C7D80u, hle_OS_LoadContext, "OS_LoadContext (HLE)"),
    HLE_ENTRY(0x01FF8068u, hle_OS_IrqHandler_ThreadSwitch, "OS_IrqHandler_ThreadSwitch (HLE)"),
};

static const RecompFunc g_arm9_eur[] = {
    HLE_ENTRY(0x020C7D44u, hle_OS_SaveContext, "OS_SaveContext (HLE, EU)"),
    HLE_ENTRY(0x020C7D90u, hle_OS_LoadContext, "OS_LoadContext (HLE, EU)"),
    HLE_ENTRY(0x01FF8068u, hle_OS_IrqHandler_ThreadSwitch, "OS_IrqHandler_ThreadSwitch (HLE)"),
};

static const RecompFunc g_hle_arm7[] = {
    HLE_ENTRY(0x037FCA58u, fn_a7w_037fca58, "ARM7 OS_SaveContext (HLE)"),
    HLE_ENTRY(0x037FCA8Cu, fn_a7w_037fca8c, "ARM7 OS_LoadContext (HLE)"),
    HLE_ENTRY(0x037FB528u, fn_a7w_037fb528, "ARM7 OS_IrqHandler_ThreadSwitch (HLE)"),
};

#undef HLE_ENTRY

static const RecompFunc* find_entry(const RecompFunc* entries, unsigned count,
                                    uint32_t addr) {
    uint32_t key = addr & ~1u;
    for (unsigned i = 0; i < count; i++)
        if ((entries[i].addr & ~1u) == key) return &entries[i];
    return NULL;
}

const RecompFunc* threads_hle_find(Core* k, uint32_t addr) {
    if (!k) return NULL;

    if (k->id == 0) {
        if (rom_is_eur())
            return find_entry(g_arm9_eur,
                              (unsigned)(sizeof g_arm9_eur / sizeof g_arm9_eur[0]),
                              addr);
        return find_entry(g_arm9_usa,
                          (unsigned)(sizeof g_arm9_usa / sizeof g_arm9_usa[0]),
                          addr);
    }
    if (k->id == 1)
        return find_entry(g_hle_arm7,
                          (unsigned)(sizeof g_hle_arm7 / sizeof g_hle_arm7[0]),
                          addr);
    return NULL;
}

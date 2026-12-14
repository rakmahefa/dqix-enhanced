/* The APK template's empty game surface (the port plan's M7).
 *
 * CI links the payload with no ROM in reach - the fork's first
 * non-negotiable - and the runtime imports a fixed surface from the
 * game's own generated code:
 *
 *   - both CPUs' function tables and their counts (runtime/dispatch.c;
 *     the game itself is entered by address through them, main.c's
 *     dispatch_call on the ROM's entry word), and
 *   - every hook chain's advance function: the runtime's wrap_X calls
 *     wrap_X_orig, and the generated code is what defines it (the
 *     chain hops the runtime's own wraps down to the game's code -
 *     recomp/build.py's wrap emission).
 *
 * Without this file the template's libdqix.so is dlopen-dead on a
 * device: a shared library with undefined symbols links fine but
 * cannot load, and the loader dies on g_recomp_func_count, the first
 * of the surface in relocation order, before a line of the app runs -
 * the owner's first device install caught exactly that (install, tap,
 * "cannot locate symbol").
 *
 * With the empty surface riding along, the template starts like any
 * payload would: no data/dqix.nds in the app's folder, so exe_main.c
 * shows its own USB-instructions message - the app explains itself on
 * an empty launch, the promise the product makes, instead of dying
 * inside its own load. No one is left thinking the template alone
 * could run the game either: only a payload built from the player's
 * own ROM ever can, and that build replaces this whole library.
 * None of the stubs below can run in the template (the game never
 * boots in it), so each is an empty landing; their only job is to
 * exist at load time.
 *
 * The list is the runtime's own, and the link keeps it honest:
 * android-ci.yml links the template payload strict (--no-undefined),
 * so a runtime hook without its stub entry fails CI naming the
 * symbol - the day the list is stale is the day CI says so.
 *
 * android-ci.yml's own file list lets this one in (stub_runtime and
 * frontend_none are the filtered ones); every other build filters it
 * out instead (build.mk's RT) - a ROM build links the real generated
 * tables and the real chain, and the two together would define the
 * same symbols twice.
 */
#include "cpu.h"
#include "dispatch.h"

const RecompFunc g_recomp_funcs[1];
const unsigned g_recomp_func_count = 0;
const RecompFunc g_recomp7_funcs[1];
const unsigned g_recomp7_func_count = 0;

/* the hook chains' advance: never called in the template (the game
 * never boots in it), defined so the load resolves */
#define STUB_WRAP(name) void name(Cpu* c) { (void)c; }
STUB_WRAP(wrap_actrecalc_orig)
STUB_WRAP(wrap_animdelta_orig)
STUB_WRAP(wrap_battle_mult_chance_orig)
STUB_WRAP(wrap_battle_mult_damage_orig)
STUB_WRAP(wrap_battle_mult_gold_orig)
STUB_WRAP(wrap_battle_mult_odds_orig)
STUB_WRAP(wrap_battle_mult_rewards_orig)
STUB_WRAP(wrap_battle_setup_orig)
STUB_WRAP(wrap_billboard_node_orig)
STUB_WRAP(wrap_billboard_shape_orig)
STUB_WRAP(wrap_btlmgr_orig)
STUB_WRAP(wrap_camera_zoom_apply_orig)
STUB_WRAP(wrap_camera_zoom_fog_orig)
STUB_WRAP(wrap_camera_zoom_near_orig)
STUB_WRAP(wrap_canvass_exchange_orig)
STUB_WRAP(wrap_crit_roll_orig)
STUB_WRAP(wrap_damage_orig)
STUB_WRAP(wrap_drops_orig)
STUB_WRAP(wrap_enccheck_orig)
STUB_WRAP(wrap_eye_orig)
STUB_WRAP(wrap_ff_pace_orig)
STUB_WRAP(wrap_fill_items_orig)
STUB_WRAP(wrap_first_strike_orig)
STUB_WRAP(wrap_firststrike_orig)
STUB_WRAP(wrap_forcebgm_orig)
STUB_WRAP(wrap_forcebtl_orig)
STUB_WRAP(wrap_fps60_ffix_orig)
STUB_WRAP(wrap_fps60_vblank_orig)
STUB_WRAP(wrap_gathering_spots_orig)
STUB_WRAP(wrap_glyph_plain_orig)
STUB_WRAP(wrap_glyph_tiled_orig)
STUB_WRAP(wrap_language_session_orig)
STUB_WRAP(wrap_language_swap_orig)
STUB_WRAP(wrap_legacylevel_orig)
STUB_WRAP(wrap_legacystats_orig)
STUB_WRAP(wrap_look_items_orig)
STUB_WRAP(wrap_lowexp_orig)
STUB_WRAP(wrap_lowlvl_orig)
STUB_WRAP(wrap_memcpy_orig)
STUB_WRAP(wrap_model_check_orig)
STUB_WRAP(wrap_model_parts_orig)
STUB_WRAP(wrap_net_frame_orig)
STUB_WRAP(wrap_net_leave_orig)
STUB_WRAP(wrap_net_linked_orig)
STUB_WRAP(wrap_noflee_orig)
STUB_WRAP(wrap_part_name_orig)
STUB_WRAP(wrap_party_frame_orig)
STUB_WRAP(wrap_res_blunt_orig)
STUB_WRAP(wrap_res_dazzle_orig)
STUB_WRAP(wrap_res_factor_orig)
STUB_WRAP(wrap_res_fuddle_orig)
STUB_WRAP(wrap_res_paralysis_orig)
STUB_WRAP(wrap_res_poison_orig)
STUB_WRAP(wrap_res_sap_orig)
STUB_WRAP(wrap_res_snooze_orig)
STUB_WRAP(wrap_res_spooky_orig)
STUB_WRAP(wrap_res_stun_orig)
STUB_WRAP(wrap_res_whack_orig)
STUB_WRAP(wrap_res_whack2_orig)
STUB_WRAP(wrap_second_screen_orig)
STUB_WRAP(wrap_self_action_orig)
STUB_WRAP(wrap_skip_intros_orig)
STUB_WRAP(wrap_skip_text_orig)
STUB_WRAP(wrap_text_box_choice_orig)
STUB_WRAP(wrap_text_box_window_orig)
STUB_WRAP(wrap_toughdmg_orig)
STUB_WRAP(wrap_weapon_orig)
STUB_WRAP(wrap_zoom_indoors_orig)

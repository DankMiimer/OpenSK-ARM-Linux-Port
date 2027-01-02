#!/usr/bin/env python3
"""The Vita's screen is 16 : 9 and the engine knows no other shape. This writes copies of the few files where that shows, for a picture
of any size (data/quality.txt: res=720x480): the renderer's table of sizes, the camera, what is measured in screens, and the interface,
which keeps its proportions and moves to the edges (kes_screen.h). A few lines suit the engine to the graphics chips of these
handhelds instead (kes_hooks.h); they are marked. Every line it changes has to be there exactly as often as said."""
import argparse
import pathlib

RATIO = "(960.f / 544.f)"
END = None  # in place of a text to change: at the end of the file
# one picture more on its way than the engine has (gxm_gles.c, ahead): what is written anew for each is there once more
AHEAD = '#include "gfx_internal.h"\n#undef GFX_FRAMES_IN_FLIGHT\n#define GFX_FRAMES_IN_FLIGHT 4\n'
FILES = {
    "app/data_check.c": [ # what it says when the data does not fit: here it is made on the handheld itself, or on a PC (README.md)
        ("The game files on this Vita were made by an older version of OpenSK-Vita. Parts of the game will not work.\\n\\n\"\n"
         "                           \"On your computer, start this version's installer, choose Convert, then Copy to the Vita.\"",
         "The game's data was made for an older version of this port. Parts of the game may not work.\\n\\n\"\n"
         "                           \"Please make it anew: README.md says how.\"", 1),
        ("The game files on this Vita are for a newer version of OpenSK-Vita.\\n\\nPlease update the game as well.",
         "The game's data is for a newer version of this port.\\n\\nPlease update the port as well.", 1),
        ("The game files on this Vita are not finished.\\n\\nOn your computer, start the installer, choose Convert, then Copy to the Vita.",
         "The game's data is not complete.\\n\\nPlease make it anew: README.md says how.", 1),
        ("%u game files on this Vita are missing or are not the newest ones (%s%s).\\n\\nOn your computer, start the installer and choose Copy to the Vita again.",
         "%u files of the game's data are missing or not whole (%s%s).\\n\\nPlease copy them again, or make them anew: README.md says how.", 1),
    ],
    "gfx/vita/gfx_bench.c": [ # pictures of test runs: as the player sees them, of the next picture that is handed in
        ("    u32 last = g_gfx.frame - 1;\n    osk_gfx_wait_frame(last);\n",
         "    extern int kes_shot_next(const char *path);\n    return kes_shot_next(path);\n    u32 last = g_gfx.frame - 1;\n    osk_gfx_wait_frame(last);\n", 1),
    ],
    "app/app_script.c": [ # ... and a script's of the one that is being made, not of the one behind it, which may have gone on to the next step
        ("SC.shot = 7000u + SC.shots++, printf(\"script: picture %u = %s\\n\", SC.shot, a); return 0; }",
         "extern int gfx_bench_screenshot(const char *path); char to[120]; snprintf(to, sizeof to, \"ux0:data/opensk/shot_%s.bmp\", a); gfx_bench_screenshot(to), printf(\"script: picture %u = %s\\n\", 7000u + SC.shots++, a); return 0; }", 1),
    ],
    "app/route.c": [ # the recorder: what this layer knows of a picture (kes_prof.c), in microseconds
        ("C_SHADOW_US, C_UNSEEN,", "C_SHADOW_US, C_UNSEEN, C_KES, C_KES_END = C_KES + 8,", 1),
        ("\"shadow_us\", \"unseen\"};", "\"shadow_us\", \"unseen\", \"kes_game_us\", \"kes_draw_us\", \"kes_all_us\", \"kes_busy_us\", \"kes_chip_us\", \"kes_size\", \"kes_edges\", \"kes_fps\", \"kes_pic\"};", 1),
        ("    row[C_FRAME_MS] = osk_prof_last_frame_ms();\n",
         "    row[C_FRAME_MS] = osk_prof_last_frame_ms();\n    { extern void kes_times(float out[5]), kes_look_now(float out[4]); kes_times(row + C_KES), kes_look_now(row + C_KES + 5); }\n", 1),
    ],
    "app/quality.c": [
        ("void osk_quality_snap_res(u32 *w, u32 *h) {\n", "void osk_quality_snap_res(u32 *w, u32 *h) {\n    if (kes_size_take(*w, *h)) return;\n", 1),
        ("        q->pacing = OSK_QUALITY_PACING_VBLANK;\n        q->vblank_interval = 1;\n        q->frame_budget_ms = 16.7f;\n        q->frame_dt = 1.f / 60.f;\n", # KES_FPS
         "        q->pacing = kes_fps_own() < 60 ? OSK_QUALITY_PACING_40 : OSK_QUALITY_PACING_VBLANK;\n        q->vblank_interval = 1;\n"
         "        q->frame_budget_ms = 1000.f / (f32)kes_fps_own();\n        q->frame_dt = 1.f / (f32)kes_fps_own();\n", 1),
        ("        q->grass_radius = 864.f;", "        q->grass_radius = 2600.f;\n        q->grass_far_density = 0.45f;", 1), # three times as far; 3600, and the like for things, was too much: the governor then left out all it may (Helgen, RG DS)
        ("    q->grass_full = 384.f;\n", "    q->grass_full = 1100.f;\n", 1),
        ("        q->nm_lod_px = 336.f;", "        q->nm_lod_px = 20.f;", 1), # crisp outdoor normal maps far out on rocks & house details
        ("        q->gov_auto_ms = 25.f;", "        q->gov_auto_ms = 25.f;\n        q->shadows_live = 1;", 1),
        ("        snprintf(q->name, sizeof q->name, id == OSK_QUALITY_VISUALS ? \"visuals\" : \"battery\");\n",
         "        snprintf(q->name, sizeof q->name, id == OSK_QUALITY_VISUALS ? \"visuals\" : \"battery\");\n        q->pacing = OSK_QUALITY_PACING_VBLANK;\n", 1),
    ],
    "platform/host/thread_host.c": [ # who a picture waits for, and who can wait (kes_thread_rank, kes_kernel.c)
        ("struct OskThread {\n", "extern void kes_thread_rank(int rank) __attribute__((weak));\nstruct OskThread {\n    int rank;\n", 1),
        ("    OskThread *t = p;\n    t->result", "    OskThread *t = p;\n    if (kes_thread_rank) kes_thread_rank(t->rank);\n    t->result", 1),
        ("    t->result = 0;\n    t->stack",
         "    t->result = 0;\n    t->rank = !name ? 0 : !strcmp(name, \"osk_render\") ? 1 : !strcmp(name, \"osk_io\") || !strcmp(name, \"osk_shapes\") ||"
         " !strcmp(name, \"osk_read_ahead\") || !strcmp(name, \"osk_save_io\") ? -1 : 0;\n    t->stack", 1),
        ("#include <stdio.h>\n", "#include <stdio.h>\n#include <string.h>\n", 1),
    ],
    "app/app.c": [
        # arrows that stick in something, lie about or are dropped: the model of the record is a full quiver (Weapons/Iron/IronArrow.nif), the original shows
        # the one its projectile flies with. 468 placed ones, targets and straw men all over the land
        ("/* The arrows an archer has on its back and on the string. */\n",
         """u64 kes_lies_mesh(u32 form, u64 own);
u64 kes_lies_mesh(u32 form, u64 own) {
    OskRecAmmo a;
    OskRecProj p;
    return form && osk_rec_lookup_row(&CB.ammo, form, &a, sizeof a) && osk_rec_lookup_row(&CB.proj, a.projectile, &p, sizeof p) && p.model_key &&
                   osk_assets_find(p.model_key, NULL) ? p.model_key : own;
}
int kes_arrow_model(u64 key);
int kes_arrow_model(u64 key) { /* does an arrow fly with this one? */
    static u64 k[64];
    static u32 n;
    OskRecAmmo a;
    OskRecProj p;
    for (u32 i = 0; !n && i < 1000u && osk_rec_lookup_row_at(&CB.ammo, i, &a, sizeof a); i++)
        if (n < OSK_ARRAY_COUNT(k) && osk_rec_lookup_row(&CB.proj, a.projectile, &p, sizeof p) && p.model_key) k[n++] = p.model_key;
    for (u32 i = 0; i < n; i++) if (k[i] == key) return 1;
    return 0;
}
/* The arrows an archer has on its back and on the string. */
""", 1),
        ("            key = items_mesh_exists(it.model_key) ? it.model_key : 0;\n", "            key = items_mesh_exists(it.model_key) ? kes_lies_mesh(d->form, it.model_key) : 0;\n", 1),
        # the console's coc: BleakFallsBarrow01 is "Bleak Falls Barrow", WhiterunBanneredMare "The Bannered Mare"
        ("    con_plain(name, want, sizeof want);\n", "    con_plain(name, want, sizeof want);\n    for (u32 e = (u32)strlen(want); e > 1 && want[e - 1] >= '0' && want[e - 1] <= '9';) want[--e] = 0;\n", 1),
        ("        con_plain(text, plain, sizeof plain);\n        const u32 n = (u32)strlen(plain), w = (u32)strlen(want);\n",
         "        con_plain(text, plain, sizeof plain);\n        if (!strncmp(plain, \"the\", 3)) memmove(plain, plain + 3, strlen(plain + 3) + 1);\n        const u32 n = (u32)strlen(plain), w = (u32)strlen(want);\n", 1),
        # who cannot die is down for 5 seconds and gets up with a hundredth of his health, as measured in the original (docs/audit/SIDE_BY_SIDE.md
        # there; fBleedoutMin is 5): was 10 s and a third. Not 1 or less, which would send him down again at once.
        ("    if (bc) bc->av.essential_down = 1;\n",
         "    if (bc) bc->av.essential_down = 1, bc->av.cur[0] = fmaxf(2.f, bc->av.base[0] * 0.01f);\n", 1),
        ("            osk_dialogue_bark(ref, c->flees ? CB_SAYS('F', 'L', 'E', 'E') : CB_SAYS('T', 'A', 'U', 'T'), 0);\n            c->chat_at = CB.clock + 3.f + 7.f * cb_rand();\n",
         "            osk_dialogue_bark(ref, c->flees ? CB_SAYS('F', 'L', 'E', 'E') : CB_SAYS('T', 'A', 'U', 'T'), 0);\n            c->chat_at = CB.clock + 10.f + 20.f * cb_rand(); /* (fCombatDialogueTauntMinElapsedTime, .._Max) */\n", 1),
        ('            c->chat_at = CB.clock + 5.f + 10.f * cb_rand();\n',
         '            c->chat_at = CB.clock + 10.f + 15.f * cb_rand(); /* (fCombatDetectionDialogueIdleMinElapsedTime, .._Max) */\n', 1),
        ('        c->chat_at = CB.clock + (fights ? 3.f + 7.f * cb_rand() : 5.f + 25.f * cb_rand());\n',
         '        c->chat_at = CB.clock + (fights ? 10.f + 20.f * cb_rand() : state != PEACE ? 10.f + 15.f * cb_rand() : 10.f + 10.f * cb_rand());\n', 1),
        # the player is as wide as everybody with his skeleton (its BSBound: 22 to each side; 24 was a guess, game/settings.c)
        ("f.reach = osk_pcombat_reach(&CB.pc, &CB.gmst), f.radius = 24.f;", "f.reach = osk_pcombat_reach(&CB.pc, &CB.gmst), f.radius = 22.f;", 1),
        ("CB.caps[i].radius + (at >= 0 ? CB.caps[at].radius : 24.f)", "CB.caps[i].radius + (at >= 0 ? CB.caps[at].radius : 22.f)", 1),
        ("(CB.cap_dragon[i] ? 60.f : 24.f)", "(CB.cap_dragon[i] ? 60.f : 22.f)", 1),
        ("CB_DRAGON_WIDE) : 24.f", "CB_DRAGON_WIDE) : 22.f", 1),
        ("static const OskCapsule body = {24.f, 110.f};", "static const OskCapsule body = {22.f, 110.f};", 1),
        # rain and snow fall through a roof, as they do in the original (it only stops them indoors): a ray upwards kept them out here
        ('F->weather_roof = weather_roof(F->view.cam_pos, !DR.interior && A.env_ok && A.env_state.precip > 0.01f, dt);',
         'extern int kes_env(const char *name, int def);\n        static int roofs = -1; /* through roofs, as in the game of 2011 (KES_ROOFS=1: not) */\n'
         '        if (roofs < 0) roofs = kes_env("KES_ROOFS", 0);\n'
         '        F->weather_roof = weather_roof(F->view.cam_pos, roofs && !DR.interior && A.env_ok && A.env_state.precip > 0.01f, dt);', 1),
        # floating 3D quest markers: project into true UI screen height (0..kes_ui_height()) instead of 544
        ("        out[n].y = (0.5f - y / w * 0.5f) * OSK_HUD_H;\n",
         "        out[n].y = (0.5f - y / w * 0.5f) * kes_ui_height();\n", 1),
        # higher shadow caster cap so dense towns/forests never drop static shadows on box recenter,
        # and faster/farther progressive texture mip upgrades so rocks & house details stay crisp at distance
        ("const u32 sh_cap = (wsh & OSK_WORLD_SH_STATIC) ? 3072u : 512u;",
         "const u32 sh_cap = (wsh & OSK_WORLD_SH_STATIC) ? 6144u : 512u;", 1),
        ("static u32 tex_upgrades(void) { return A.quality.vblank_interval > 1u ? 8u : 4u; }",
         "static u32 tex_upgrades(void) { return 10u; }", 1),
        ("    rc.tail_upgrade_priority = 0.50f;\n    rc.tex_dim_per_priority = 24.0f;\n    rc.tex_upgrade_priority = 3.5f;\n    rc.max_upgrades_in_flight = tex_upgrades();\n    rc.max_upgrades_idle = 16;\n",
         "    rc.tail_upgrade_priority = 0.25f;\n    rc.tex_dim_per_priority = 96.0f;\n    rc.tex_upgrade_priority = 1.0f;\n    rc.max_upgrades_in_flight = tex_upgrades();\n    rc.max_upgrades_idle = 24;\n", 1),
        # cart ride: clamp head yaw/pitch so the player cannot turn 360 degrees while seated in the cart
        ("    if (QG.ride_look[1] > 1.2f) QG.ride_look[1] = 1.2f;\n    if (QG.ride_look[1] < -1.2f) QG.ride_look[1] = -1.2f;\n",
         "    if (QG.ride_look[0] > 1.35f) QG.ride_look[0] = 1.35f;\n    if (QG.ride_look[0] < -1.35f) QG.ride_look[0] = -1.35f;\n"
         "    if (QG.ride_look[1] > 0.95f) QG.ride_look[1] = 0.95f;\n    if (QG.ride_look[1] < -0.85f) QG.ride_look[1] = -0.85f;\n", 1),
        # third-person aim_ray wall clamp (matching game/camera.c:osk_camera_activate_ray) so standing near a wall/door never pierces or misses it
        ("    const f32 rel[3] = {eye[0] - v->cam_pos[0], eye[1] - v->cam_pos[1], eye[2] - v->cam_pos[2]};\n"
         "    const f32 along = fmaxf(0.f, rel[0] * fwd[0] + rel[1] * fwd[1] + rel[2] * fwd[2]);\n"
         "    for (int i = 0; i < 3; i++) eye[i] = v->cam_pos[i] + fwd[i] * along;\n",
         "    const f32 rel[3] = {eye[0] - v->cam_pos[0], eye[1] - v->cam_pos[1], eye[2] - v->cam_pos[2]};\n"
         "    const f32 along = fmaxf(0.f, rel[0] * fwd[0] + rel[1] * fwd[1] + rel[2] * fwd[2]);\n"
         "    f32 start[3];\n"
         "    for (int i = 0; i < 3; i++) start[i] = v->cam_pos[i] + fwd[i] * along;\n"
         "    OskRayHit wall;\n"
         "    if (A.col && along > 1e-3f && osk_collision_raycast(A.col, v->cam_pos, fwd, along, &wall)) {\n"
         "        const f32 safe = fmaxf(0.f, wall.distance - 0.5f);\n"
         "        for (int i = 0; i < 3; i++) start[i] = v->cam_pos[i] + fwd[i] * safe;\n"
         "    } else if (A.col) {\n"
         "        const f32 side[3] = {start[0] - eye[0], start[1] - eye[1], start[2] - eye[2]};\n"
         "        const f32 slen = sqrtf(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);\n"
         "        if (slen > 1e-3f) {\n"
         "            const f32 sdir[3] = {side[0] / slen, side[1] / slen, side[2] / slen};\n"
         "            if (osk_collision_raycast(A.col, eye, sdir, slen, &wall)) {\n"
         "                const f32 safe = fmaxf(0.f, wall.distance - 0.5f);\n"
         "                for (int i = 0; i < 3; i++) start[i] = eye[i] + sdir[i] * safe;\n"
         "            }\n"
         "        }\n"
         "    }\n"
         "    memcpy(eye, start, 12);\n", 1),
        # hands-bound intro (Helgen Tower door behind Ralof/Ulfric): swing doors cannot be opened/closed while Activate is disabled
        ("static void door_find_target(const OskFrameView *v) {\n",
         "static int activation_off(void);\nstatic u32 talk_pick(const f32 eye[3], const f32 fwd[3], OskActorPick *out);\nstatic f32 kes_before(const f32 eye[3], const f32 fwd[3]);\nstatic void door_find_target(const OskFrameView *v) {\n", 1),
        ('            if (swing_for_hand(&SW.d[sw - 1u]) && !(gate_of_bars(',
         '            if (!activation_off() && swing_for_hand(&SW.d[sw - 1u]) && !(gate_of_bars(', 1),
        ("    if (sw && swing_for_hand(&SW.d[sw - 1u])) {\n        swing_target(sw);\n        return;\n    }\n",
         "    if (sw && !activation_off() && swing_for_hand(&SW.d[sw - 1u])) {\n        swing_target(sw);\n        return;\n    }\n", 1),
        ("    if ((QG.controls & OSK_QCTL_ACTIVATE) && !osk_dialogue_active() && (!DR.target || (QG.controls & OSK_QCTL_MOVEMENT)))\n",
         "    if ((QG.controls & OSK_QCTL_ACTIVATE) && !osk_dialogue_active() && (!DR.target || DR.swing || (QG.controls & OSK_QCTL_MOVEMENT)))\n", 1),
        # tighter interaction hitboxes: exact collision hit wins for items/containers, tighter sphere fallback for open/load doors,
        # exact capsule aim (no 25-degree pitchless cone) & third-person crosshair alignment for NPC talk/mount/pickpocket,
        # and living NPCs standing in front of a door take priority over the door behind them
        ("        if (t < 0.f || t >= best || t - c[3] > wall || perp2 > 0.36f * c[3] * c[3]) continue;\n",
         "        if (t < 0.f || t >= best || t - c[3] > wall || perp2 > 0.20f * c[3] * c[3]) continue;\n", 1),
        ("    f32 rad = ref->sphere[3] < 192.f ? ref->sphere[3] : 192.f;\n    if (got && hit.distance < t - rad) return;\n",
         "    f32 rad = ref->sphere[3] < 40.f ? ref->sphere[3] : 40.f;\n    if (got && hit.distance < t - rad) return;\n", 1),
        ("    if (got && hit.owner != OSK_COL_OWNER_NONE && hit.distance <= reach) {\n",
         "    const f32 kes_npc_d = !activation_off() ? kes_before(eye, fwd) : 1e9f;\n"
         "    if (got && hit.owner != OSK_COL_OWNER_NONE && hit.distance <= reach) {\n"
         "        if (kes_npc_d < hit.distance - 4.f) return;\n", 1),
        ("    const u32 sw = swing_pick(NULL, eye, fwd, reach, got ? hit.distance : 1e9f);\n",
         "    const u32 sw = swing_pick(NULL, eye, fwd, reach, fminf(got ? hit.distance : 1e9f, kes_npc_d));\n", 1),
        ("    if (!l || !osk_world_ref_enabled(cell, l->ref_index) || parent_only(l->ref_form_id)) return;\n",
         "    if (!l || !osk_world_ref_enabled(cell, l->ref_index) || parent_only(l->ref_form_id) || kes_npc_d < t - 4.f) return;\n", 1),
        ("    const u32 ref = osk_actors_pick(eye, fwd, 200.f, OSK_ACTOR_PICK_CONE, &pk);\n",
         "    const u32 ref = osk_actors_pick(eye, fwd, 200.f, 0, &pk);\n", 1),
        ("    if (!s_mount.active && !osk_dialogue_active() && (pr & OSK_BTN_CROSS) && !DR.target && DR.phase == OSK_APP_TRANSITION_NONE) {\n"
         "        f32 fwd[3], eye[3];\n"
         "        osk_camera_basis(&A.camera, fwd, NULL, NULL);\n"
         "        memcpy(eye, A.player.pos, sizeof eye);\n"
         "        eye[2] += osk_player_eye_height(&A.player);\n",
         "    if (!s_mount.active && !osk_dialogue_active() && (pr & OSK_BTN_CROSS) && !DR.target && DR.phase == OSK_APP_TRANSITION_NONE) {\n"
         "        f32 fwd[3], eye[3];\n"
         "        aim_ray(&A.frame.view, fwd, eye);\n", 1),
        ("static int talk_prompt(char *out, u32 cap) {\n"
         "    if (s_mount.active || osk_dialogue_active() || DR.target || orders_on() || A.camera.mode == OSK_CAMERA_FREE) return 0;\n"
         "    f32 fwd[3], eye[3];\n"
         "    osk_camera_basis(&A.camera, fwd, NULL, NULL);\n"
         "    memcpy(eye, A.player.pos, sizeof eye);\n"
         "    eye[2] += osk_player_eye_height(&A.player);\n",
         "static int talk_prompt(char *out, u32 cap) {\n"
         "    if (s_mount.active || osk_dialogue_active() || DR.target || orders_on() || A.camera.mode == OSK_CAMERA_FREE) return 0;\n"
         "    f32 fwd[3], eye[3];\n"
         "    aim_ray(&A.frame.view, fwd, eye);\n", 1),
        ("    f32 occluder = osk_collision_raycast(A.col, eye, fwd, reach + 64.f, &hit) ? hit.distance : 1e9f;\n    osk_witems_pick(eye, fwd, reach, occluder, &IT.target);\n",
         "    const int got_hit = osk_collision_raycast(A.col, eye, fwd, reach + 64.f, &hit);\n"
         "    f32 occluder = got_hit ? hit.distance : 1e9f;\n"
         "    void kes_witems_hit(u32 ref);\n"
         "    kes_witems_hit(got_hit && hit.distance <= reach ? hit_ref(&hit, NULL) : 0u);\n"
         "    osk_witems_pick(eye, fwd, reach, occluder, &IT.target);\n", 1),
        # whom the line meets on its way, and where: with the body's own width, 22, not the reach of the arms that people are picked with
        # (Camilla at the player's side kept a bucket before his feet from being taken)
        ("/* The one alive the crosshair is right on, whom the player could talk to, or talks to. */\n", """static f32 kes_before(const f32 eye[3], const f32 fwd[3]) {
    OskActorPick pk;
    OskActorState as;
    const u32 ref = talk_pick(eye, fwd, &pk);
    if (!ref) return 1e9f;
    if (!osk_actors_get(ref, &as) || as.dragon || is_mountable_horse(ref, as.npc_id)) return pk.dist;
    const f32 hl2 = fwd[0] * fwd[0] + fwd[1] * fwd[1], rad = as.cap_radius > 0.f && as.cap_radius < 22.f ? as.cap_radius : 22.f;
    if (hl2 < 1e-4f) return pk.dist;
    const f32 x = as.pos[0] - eye[0], y = as.pos[1] - eye[1], t = (x * fwd[0] + y * fwd[1]) / hl2;
    const f32 cx = fwd[0] * t - x, cy = fwd[1] * t - y, z = eye[2] + fwd[2] * t - as.pos[2], m = cx * cx + cy * cy;
    if (t <= 0.f || m > rad * rad || z < 0.f || z > (as.cap_height > 0.f ? as.cap_height : 128.f)) return 1e9f;
    return fmaxf(0.f, t - sqrtf((rad * rad - m) / hl2));
}
/* The one alive the crosshair is right on, whom the player could talk to, or talks to. */
""", 1),
        # suppress item/lever/seat targeting while hands are bound (activation_off), let living talkable NPCs win over items behind them,
        # and remove the 25-degree pitchless cone dead-zone in use_frame
        ("    if (DR.target || DR.phase != OSK_APP_TRANSITION_NONE || A.camera.mode == OSK_CAMERA_FREE || osk_dialogue_active() ||\n"
         "        (CB.ok && CB.pc.dead))\n        return;\n",
         "    if (DR.target || activation_off() || DR.phase != OSK_APP_TRANSITION_NONE || A.camera.mode == OSK_CAMERA_FREE || osk_dialogue_active() ||\n"
         "        (CB.ok && CB.pc.dead))\n        return;\n", 1),
        ("    if (IT.target.type != OSK_WTARGET_NONE && beast_barred(IT.target.ref)) memset(&IT.target, 0, sizeof IT.target);\n",
         "    if (IT.target.type != OSK_WTARGET_NONE && kes_before(eye, fwd) < IT.target.dist - 4.f) memset(&IT.target, 0, sizeof IT.target);\n"
         "    if (IT.target.type != OSK_WTARGET_NONE && beast_barred(IT.target.ref)) memset(&IT.target, 0, sizeof IT.target);\n", 1),
        ("    if (!qs || DR.target || DR.phase != OSK_APP_TRANSITION_NONE || A.camera.mode == OSK_CAMERA_FREE || app_paused() ||\n"
         "        osk_dialogue_active() || (CB.ok && CB.pc.dead))\n        return;\n",
         "    if (!qs || DR.target || activation_off() || DR.phase != OSK_APP_TRANSITION_NONE || A.camera.mode == OSK_CAMERA_FREE || app_paused() ||\n"
         "        osk_dialogue_active() || (CB.ok && CB.pc.dead))\n        return;\n", 1),
        ("    if (osk_actors_pick(r.eye, r.fwd, 200.f, OSK_ACTOR_PICK_CONE, &pk) && pk.dist < u.dist + 16.f) return; /* somebody in front */\n",
         "    if (kes_before(r.eye, r.fwd) < u.dist + 16.f) return; /* somebody in front */\n", 1),
        # what hangs on hinges is solid, and swings (kes_hang.inc.h)
        ("static void phys_frame(f32 dt) {\n", "#include \"kes_hang.h\"\nstatic void phys_frame(f32 dt) {\n", 1),
        ("    app_phys_frame(A.col, paused ? 0.f : dt, A.player.pos);\n",
         "    app_phys_frame(A.col, paused ? 0.f : dt, A.player.pos);\n    if (!paused && A.camera.mode != OSK_CAMERA_FREE) kes_hang_shoves(A.player.pos, A.player.vel);\n", 1),
        ("static int cb_arrow_thing(const f32 from[3], const f32 dir[3], f32 len, OskRayHit *out) {\n", """static int cb_arrow_thing(const f32 from[3], const f32 dir[3], f32 len, OskRayHit *out) {
    if (kes_hang_ray(from, dir, len, &out->owner, &out->distance, out->point, out->normal)) {
        out->terrain = 0, out->shape = NULL, out->tri = OSK_COL_TRI_NONE;
        return 1;
    }
""", 1),
        ("    u16 m = osk_strike_mat_of(A.col, h);\n    if (m == OSK_CSND_NONE) m = osk_strike_plain(h->terrain);\n    osk_strike_hit(set, m, h->point, 1.f);\n", """    u16 m = osk_strike_mat_of(A.col, h);
    const u32 hangs = m == OSK_CSND_NONE ? kes_hang_material(h->owner) : 0u;
    u16 kes_strike_mat(u32 crc);
    if (hangs) m = kes_strike_mat(hangs);
    if (m == OSK_CSND_NONE) m = osk_strike_plain(h->terrain);
    osk_strike_hit(set, m, h->point, 1.f);
""", 1),
        ("    if (k) fxe_impact(k, h->point, h->normal, dir, 1);\n}\n/* A spell strikes somebody", "    if (k) fxe_impact(k, h->point, h->normal, dir, !hangs);\n}\n/* A spell strikes somebody", 1),
        ("            CB.swing_n = 0, CB.swing_power = power, CB.swing_blow = CB.pc.blow_i;\n", """            CB.swing_n = 0, CB.swing_power = power, CB.swing_blow = CB.pc.blow_i;
            {
                f32 to[3], right[3], up[3];
                const f32 head[3] = {A.player.pos[0], A.player.pos[1], A.player.pos[2] + 115.f};
                osk_camera_basis(&A.camera, to, right, up);
                kes_hang_knock(bf.first_person ? F->view.cam_pos : head, to, osk_pcombat_reach(&CB.pc, &CB.gmst), power ? 420.f : 260.f);
            }
""", 1),
        # SetScale, racks, feeding, the ride on Odahviing, gas and oil (kes_rules.inc.h, kes_rules_app.inc.h)
        ("static void looks_reset(void) {\n", "static void kes_scenes_reset(void); /* kes_rules_app.inc.h */\nstatic int kes_mount_begin(u32 dragon);\nstatic void looks_reset(void) {\n", 1),
        ("    worn_reset();\n    visual_reset();\n", "    kes_scenes_reset();\n    worn_reset();\n    visual_reset();\n", 1),
        ("        const int two = ps_begin(ref, a, b);\n", "        const int two = a == 0x000EC6F9u && b == 0x14u ? kes_mount_begin(ref) : ps_begin(ref, a, b);\n", 1),
        (END, '#include "kes_rules_app.inc.h"\n', 1),
        # a dragon's weight on the ground: dust, snow, grass (its script asks for it as its clips say when)
        ("    case OSK_QDO_FIRE_WEAPON: return script_fire_weapon(ref, a, b);\n", "    case OSK_QDO_ACTOR_CAUSE: kes_cause(ref, a); return 1;\n    case OSK_QDO_FIRE_WEAPON: return script_fire_weapon(ref, a, b);\n", 1),
        ("static int app_cell_travel(const char *name);\nstatic int script_do_world(", "static int app_cell_travel(const char *name);\nstatic void kes_feeds(u32 on, int vampire); /* kes_rules_app.inc.h */\nstatic void kes_cause(u32 thing, u32 who);\nstatic int script_do_world(", 1),
        ("    case OSK_QDO_VAMPIRE_FEED:\n        if (pc) {\n            return 1; /* (PlayerVampireQuest.VampireFeed does the rest) */\n", "    case OSK_QDO_CANNIBAL: if (pc) kes_feeds(a, 0); return pc;\n    case OSK_QDO_VAMPIRE_FEED:\n        if (pc) {\n            kes_feeds(a, 1);\n            return 1; /* (PlayerVampireQuest.VampireFeed does the rest) */\n", 1),
        ("            if (!strcmp(e, \"End_Tower_Smash\")) {\n",
         "            if (!strcmp(e, \"DragonTakeoffEffect\") || !strcmp(e, \"DragonForcefulLandEffect\") || (!strncmp(e, \"Dragon\", 6) && strstr(e, \"AttackEffect\"))) {\n"
         "                if (osk_quest_app_sys()) osk_quest_anim_event(osk_quest_app_sys(), ref, e);\n                return;\n            }\n"
         "            if (!strcmp(e, \"End_Tower_Smash\")) {\n", 1),
        ("    case OSK_DRAGON_EV_TAKEOFF: anim = \"DragonTakeoffEffect\"; if (qs) osk_quest_dragon_grounded(qs, ref, 0); break;\n",
         "    case OSK_DRAGON_EV_TAKEOFF: OSK_LOGI(\"combat: dragon %08x takes off\", (unsigned)ref); if (qs) osk_quest_dragon_grounded(qs, ref, 0); return;\n"
         "    case OSK_DRAGON_EV_CRASH_LAND: anim = \"DragonLandEffect\"; break;\n", 1),
        # gas that somebody lit: it is their fire
        ("static void app_on_explosion(u32 expl, const f32 pos[3], u32 by);\n", "static void app_on_explosion(u32 expl, const f32 pos[3], u32 by);\nstatic u32 kes_caused(u32 thing, u32 but); /* kes_rules_app.inc.h */\nstatic void kes_blast(u32 expl, const OskRecExpl *e, const f32 pos[3], u32 by);\n", 1),
        ("    app_phys_blast(pos, e.radius, e.force);\n    if (e.placed_object) hazard_made(0,", "    app_phys_blast(pos, e.radius, e.force);\n    kes_blast(expl, &e, pos, by);\n    if (e.placed_object) hazard_made(0,", 1),
        ("        if (e.enchantment) s_script_caster = by, app_magic_enchant_strike(by, e.enchantment, hit[i], script_spell_hit);\n",
         "        if (e.enchantment) s_script_caster = kes_caused(by, hit[i]), app_magic_enchant_strike(s_script_caster, e.enchantment, hit[i], script_spell_hit);\n", 1),
        # up on Odahviing
        ("            if (km_frame(pdt) || sit_frame(in, pdt)) {\n", "            if (km_frame(pdt) || kes_mount_frame(pdt) || sit_frame(in, pdt)) {\n", 1),
        ("    km_body(&bf);\n", "    km_body(&bf);\n    kes_mount_body(&bf);\n", 1),
        ("        km_camera(s_clock.real), ak_camera(", "        kes_mount_camera(), km_camera(s_clock.real), ak_camera(", 1),
        ("static void km_body(OskBodyFrame *bf);\n", "static void km_body(OskBodyFrame *bf);\nstatic int kes_mount_frame(f32 dt); /* kes_rules_app.inc.h */\nstatic void kes_mount_body(OskBodyFrame *bf);\nstatic void kes_mount_camera(void);\nstatic int cb_quiet(void);\n", 1),
        # no arrest while a scene has the player
        ('    if (!frozen && !free_cam && !CB.pc.dead && !osk_dialogue_active() && !osk_ui_active()) {\n        u32 owes',
         '    if (!frozen && !free_cam && !CB.pc.dead && !osk_dialogue_active() && !osk_ui_active() && !cb_quiet()) {\n        u32 owes', 1),
        ("    bf.grounded = A.player.grounded || A.player.wedged;\n", "    bf.grounded = A.player.grounded || A.player.wedged || kes_placed;\n", 1),
        ("static int snap_to_ground(f32 pos[3]) {\n", "extern int kes_placed;\nstatic int snap_to_ground(f32 pos[3]) {\n", 1),
        ("    const f32 height = width * 9.f / 16.f, up = 8000.f,", "    const f32 height = width / kes_aspect(), up = 8000.f,", 1),
        # every core is the game's here: what is hidden behind walls and hills is found out on one of them, and not drawn
        ("            const int open = osk_core3_probe(why, sizeof why);\n", "            const int open = 1;\n            snprintf(why, sizeof why, \"any of the processor's\");\n", 1),
        ("            if (open) cores = OSK_CORE_3;\n", "            if (open) cores = OSK_CORE_2;\n", 1),
        # who stands with his weapon away can be looked at from all around (kes_body.inc.h)
        ("    osk_body_update(&bf, pdt);\n", "    extern void kes_body_look(int around);\n    kes_body_look(!osk_dialogue_active());\n    osk_body_update(&bf, pdt);\n", 1),
        # people talk with each other (kes_talk.c)
        ("static void cb_voices(f32 dt, int quiet) {\n", "extern void kes_talk(u32 ref, f32 clock, f32 chance, f32 when);\nstatic void cb_voices(f32 dt, int quiet) {\n", 1),
        ("static void actors_frame(OskAppFrame *F, f32 dt) {\n", "static void kes_rules_frame(f32 dt);\nstatic void actors_frame(OskAppFrame *F, f32 dt) {\n", 1),
        ("    osk_actors_set_solid(solid_about(about) ? about : NULL);\n", "    osk_actors_set_solid(solid_about(about) ? about : NULL);\n    kes_rules_frame(dt);\n", 1),
        # more people at a time may be dressed by scripts
        ('static struct { u32 ref; u8 rearms; } s_dress[16];\n', 'static struct { u32 ref; u8 rearms; } s_dress[32];\n', 1),
        # whom a stray spell strikes: it strikes back like one struck by a stray blade, unless they are friends (kes_rules.inc.h)
        ("    if (e->hostile && by && by->foe == c->ref_id && !c->foe) c->foe = e->caster,",
         "    int kes_takes_ill(OskQuestSys *qs, u32 struck, u32 by);\n"
         "    if (e->hostile && by && !c->foe && (by->foe == c->ref_id || (by->foe && e->damage > 0.f && kes_takes_ill(qs, c->ref_id, e->caster)))) c->foe = e->caster,", 1),
        # on the alert is weapon in hand (Actor.SetAlert)
        ("        ad.drawn = d[i].drawn && !ad.unarmed;\n", "        ad.drawn = (d[i].drawn || osk_quest_actor_state(qs, d[i].ref) & OSK_QAS_ALERT) && !ad.unarmed;\n", 1),
        ("    f32 near = 150.f + CB.caps[i].radius;\n", "    kes_talk(ref, CB.clock, cb_rand(), cb_rand());\n    f32 near = 150.f + CB.caps[i].radius;\n", 1),
        # what people say to what goes on, the player's voice, the law among friends, houses that are shut, guards (kes_say.inc.h)
        ('static void perk_choice_frame(void);\nstatic int perk_choice_now(u32 ref);\nstatic int unlock(u32 ref, u32 level) {\n',
         'static void perk_choice_frame(void);\nstatic int perk_choice_now(u32 ref);\n/* kes_say.inc.h */\nstatic int kes_lets_be(u32 ref);\nstatic u32 kes_idle_word(u32 i);\nstatic void kes_spares(OskCombatant *c);\nstatic void kes_falls(u32 victim);\nstatic void kes_crime_words(OskCrimeKind kind, u32 victim);\nstatic int kes_picked_friend(u32 ref);\nstatic void kes_at_lock(u32 ref);\nstatic void kes_shouted(void);\nstatic int kes_free_here(const OskWorldItemTarget *t);\nstatic int kes_bed_free(u32 ref);\nstatic void kes_bumped(u32 i, int small);\nstatic int kes_busy(u32 ref);\nstatic int kes_told_to_go(void);\nstatic void kes_say_frame(f32 dt);\nstatic int unlock(u32 ref, u32 level) {\n', 1),
        ("    else s_lock_ref = ref, s_lock_level = level;\n", "    else s_lock_ref = ref, s_lock_level = level, kes_at_lock(ref);\n", 1),
        ("continue; /* (not the horse that is stolen) */\n", "continue; /* (not the horse that is stolen) */\n        if (wref != victim_ref && kes_lets_be(wref)) continue;\n", 1),
        ('    if (laws && victim && !wronged) return -1;\n', '    if (laws && victim && !wronged) return -1;\n    kes_crime_words(kind, victim);\n', 1),
        ("    if (!c || CB.clock < c->shout_at) return;\n", "    if (!c || (CB.clock < c->shout_at && what != OSK_FOURCC('P', 'O', 'A', 'T'))) return;\n", 1),
        ("            cb_calm(c->ref_id);\n            if (was) quest_on_combat(c->ref_id, 0);\n            OSK_LOGI(\"combat: %08x lets it go",
         "            if (was && !CB.pc.weapon_drawn && c->last_hit_t <= 60.f) kes_spares(c);\n            cb_calm(c->ref_id);\n            if (was) quest_on_combat(c->ref_id, 0);\n            OSK_LOGI(\"combat: %08x lets it go", 1),
        ("    if (!frozen && !free_cam) app_jail_frame(), app_trespass_frame(dt);\n", "    if (!frozen && !free_cam) app_jail_frame(), kes_say_frame(dt);\n", 1),
        ('    const OskHold hold = app_current_hold();\n    app_crime_report_witnessed(OSK_CRIME_PICKPOCKET, 0, target_ref, 1);\n', '    if (kes_picked_friend(target_ref)) return;\n    const OskHold hold = app_current_hold();\n    app_crime_report_witnessed(OSK_CRIME_PICKPOCKET, 0, target_ref, 1);\n', 1),
        ("        IT.target.owned = (u8)is_owned(IT.target.ref, IT.target.cell);\n", "        IT.target.owned = (u8)(is_owned(IT.target.ref, IT.target.cell) && !kes_free_here(&IT.target));\n", 1),
        ("} else if (!bed_barred(u.ref, u.base, is_owned(u.ref, DR.interior ? DR.interior_cell : 0))) {", "} else if (!bed_barred(u.ref, u.base, is_owned(u.ref, DR.interior ? DR.interior_cell : 0) && !kes_bed_free(u.ref))) {", 1),
        ("remainderf(atan2f(-dx, -dy) - facing, 6.28318531f) * 57.29578f);\n", "remainderf(atan2f(-dx, -dy) - facing, 6.28318531f) * 57.29578f);\n        kes_bumped(i, pv < 250.f);\n", 1),
        ("    u32 li = level - 1u, n = 0;\n", "    u32 li = level - 1u, n = 0;\n    kes_shouted();\n", 1),
        ("        if (!cb_keeps_quiet(ref, 7)) osk_dialogue_bark(ref, CB_SAYS('I', 'D', 'L', 'E'), 0);\n", "        if (!cb_keeps_quiet(ref, 7)) osk_dialogue_bark(ref, kes_idle_word(i), 0);\n", 1),
        ("    if (qs) osk_quest_actor_killed(qs, victim, killer);\n    if (qs) osk_quest_abilities_died", "    if (qs) osk_quest_actor_killed(qs, victim, killer);\n    kes_falls(victim);\n    if (qs) osk_quest_abilities_died", 1),
        ("            ad.heading = d[i].heading;\n        }\n        osk_actors_set_directive(d[i].ref, &ad);\n",
         "            ad.heading = d[i].heading;\n        }\n        if (ad.kind != 1 || !kes_busy(d[i].ref)) osk_actors_set_directive(d[i].ref, &ad);\n", 1),
        ("    if (quiet || CB.pc.dead || (osk_quest_app_sys() && osk_quest_actor_in_scene(", "    if (quiet || CB.pc.dead || kes_told_to_go() || (osk_quest_app_sys() && osk_quest_actor_in_scene(", 1),
        (END, '#include "kes_say.inc.h"\n', 1),
        # water: splashes, rings, the sound of steps in it (kes_water.inc.h)
        ("static void cb_arrow_through(const f32 from[3], const f32 to[3], const f32 vel[3]) {\n",
         "static void kes_arrow_wet(const f32 from[3], const f32 to[3]);\nstatic void kes_water_frame(f32 dt);\nstatic void kes_things_frame(f32 dt);\n"
         "static void cb_arrow_through(const f32 from[3], const f32 to[3], const f32 vel[3]) {\n    kes_arrow_wet(from, to);\n", 1),
        ("    if (!app_paused()) fxe_frame_update(dt, &F->view);\n", "    if (!app_paused()) fxe_frame_update(dt, &F->view), kes_water_frame(dt), kes_things_frame(dt);\n", 1),
        ("o.running, e, osk_strike_ground(A.col, pos), pos, 1.f);", "o.running, e, kes_strike_ground(A.col, pos), pos, 1.f);", 1),
        ("CB.ground_mat = osk_strike_ground(A.col, A.player.pos)", "CB.ground_mat = kes_strike_ground(A.col, A.player.pos)", 1),
        ("    if (A.player.swimming && !swam && fell < -200.f) cb_named_sound(\"FSTPlayerWaterJumpDown\", A.player.pos); /* he fell in */\n", "", 1),
        ("    static u8 swam;\n    static f32 fell;\n", "", 1),
        ("    swam = A.player.swimming, fell = A.player.vel[2];\n", "", 1),
        (END, '#include "kes_water.inc.h"\n', 1),
        (END, '#include "kes_things.inc.h"\n', 1), # what falls on somebody hurts
    ],
    "app/strike_sounds.c": [ # who wades is heard to: the material under his feet is the water's
        (END, "u16 kes_strike_mat(u32 crc);\nu16 kes_strike_mat(u32 crc) { return mat_of_crc(crc); } /* of a Havok material */\n", 1),
        (END, """
u16 kes_strike_ground(const OskCollisionWorld *w, const f32 pos[3]) {
    f32 z;
    const u16 wet = mat_of_crc(1024582599u); /* SKY_HAV_MAT_WATER */
    return wet != OSK_CSND_NONE && w && osk_collision_water_height(w, pos, &z) && z > pos[2] + 3.f ? wet : osk_strike_ground(w, pos);
}
""", 1),
    ],
    "app/app_mount.inc.h": [
        ("event, osk_strike_ground(A.col, s_mount.pos)", "event, kes_strike_ground(A.col, s_mount.pos)", 1),
        # after a journey he sits on his horse again, also when it was put on firm ground a little off before he was (settle, actor.c)
        ("(as.dragon ? 2500.f * 2500.f : 256.f * 256.f) || !osk_mount_resume", "2500.f * 2500.f || !osk_mount_resume", 1),
    ],
    "app/app_beast.inc.h": [("name, osk_strike_ground(A.col, BF.pos)", "name, kes_strike_ground(A.col, BF.pos)", 1)],
    "gfx/vita/gfx_decal.c": [ # rings on water (kes_rings.inc.h)
        ("static Decal s_pool[OSK_GFX_MAX_DECALS];\n", "static Decal s_pool[OSK_GFX_MAX_DECALS];\n"
         "static void kes_rings_clear(void);\nstatic void kes_rings_update(f32 dt);\nstatic u32 kes_ring_add(const OskGfxDecal *d);\n", 1),
        ("    if (!d) return 0;\n    if (d->was) {\n", "    if (!d) return 0;\n    if (d->quarter == KES_RING) return kes_ring_add(d);\n    if (d->was) {\n", 1),
        ("void osk_gfx_decal_clear(void) { memset(s_pool, 0, sizeof s_pool); }", "void osk_gfx_decal_clear(void) { memset(s_pool, 0, sizeof s_pool), kes_rings_clear(); }", 1),
        ("    if (!(dt > 0.f) || dt > 1.f) return;\n", "    if (!(dt > 0.f) || dt > 1.f) return;\n    kes_rings_update(dt);\n", 1),
        (END, '#include "kes_rings.inc.h"\n', 1),
    ],
    "app/app_visual.inc.h": [ # a crypt full of draugr: eyes, and the rest
        ("u32 ref[64], rfct[64], target[64];\n        f32 left[64], at[3];", "static u32 ref[256], rfct[256], target[256];\n        static f32 left[256];\n        f32 at[3];", 1),
        ("osk_quest_visuals(qs, ref, rfct, target, left, 64);", "osk_quest_visuals(qs, ref, rfct, target, left, 256);", 1),
    ],
    "world/world_prop_havok.h": [ # the scaffold that holds a trap's rocks: it never broke, and they lay on it (its parts' ways: tools/patch_oskc.py)
        ("#define PH_ROW(word, axis,", """static const OskPropHavokSeq kPhScaffoldSeq[] = {PH_QUIET("Break", .3333f), PH_QUIET("Reset", 0.f)};
#define PH_ROW(word, axis,""", 1),
        ('    PH_ROW("@hang/mace", 1,', '    PH_ROW("riggedrockfall/", 2, 0.f, 0.f, 0.f, kPhScaffoldSeq),\n    PH_ROW("@hang/mace", 1,', 1),
        ('over[] = {"spinningrailblade/",', 'over[] = {"riggedrockfall/", "spinningrailblade/",', 1),
    ],
    "world/world_prop_pad.h": [ # the rest of the models that are a zone themselves: gas and spilt oil, the beehives of Goldenglow, a forge's fire
        ("static const OskPropPad kOskPropPad[] = {\n", "#define KES_PAD_FIRE 4 /* it catches fire (kes_rules_app.inc.h) */\nstatic const OskPropPad kOskPropPad[] = {\n"
         "    {\"clutter/beehive/beehive01.nif\", {-115.0f, -115.0f, 77.0f}, {115.0f, 115.0f, 307.0f}, KES_PAD_FIRE},\n"
         "    {\"effects/fxgastrap01.nif\", {-128.0f, -128.0f, -128.0f}, {128.0f, 128.0f, 128.0f}, KES_PAD_FIRE},\n"
         "    {\"furniture/blacksmithforgemarker.nif\", {80.4f, 24.3f, -28.0f}, {172.3f, 116.2f, 92.0f}, 0},\n"
         "    {\"furniture/blacksmithforgemarkerwr.nif\", {80.4f, 24.3f, -28.0f}, {172.3f, 116.2f, 92.0f}, 0},\n"
         "    {\"traps/oiltrappuddle01/oiltrappuddle01.nif\", {-64.0f, -64.0f, 0.0f}, {64.0f, 64.0f, 14.0f}, KES_PAD_FIRE},\n", 1),
    ],
    "app/app_props.inc.h": [ # (they have their scripts when something comes to them; the test player walks through oil)
        ("static void prop_clips_open(void) { /* doors.osk is mounted */\n", "#include \"kes_hang.h\"\nstatic void prop_clips_open(void) { /* doors.osk is mounted */\n    kes_hang_open();\n", 1),
        ("static const void *app_prop_clip(void *user, u64 mesh, u32 base, u32 *size) {\n", """static const void *app_prop_clip(void *user, u64 mesh, u32 base, u32 *size) {
    const void *hangs = mesh ? kes_hang_clip(mesh, size) : NULL;
    if (hangs) return hangs;
""", 1),
        ("p->pad->kind == OSK_PROP_PAD_THINGS || p->pad->kind == OSK_PROP_PAD_FLAMES || dx * dx", "p->pad->kind == OSK_PROP_PAD_THINGS || p->pad->kind == OSK_PROP_PAD_FLAMES || p->pad->kind == KES_PAD_FIRE || dx * dx", 1),
        ("!(a.flags & OSK_DOORF_SCRIPTED) : !osk_prop_pad_find(mesh) &&", "!(a.flags & OSK_DOORF_SCRIPTED) : !(osk_prop_pad_find(mesh) && osk_prop_pad_find(mesh)->kind != KES_PAD_FIRE) &&", 1),
        # what lay on a thing that moved away hung on in the air
        ("static int app_prop_place(void *user,", """void kes_phys_ground(const f32 ball[4], int wakes); /* kes_phys.inc.h */
static void kes_ground_moved(u32 cell, u32 ref) {
    const OskWorldCell *c = osk_world_cell(cell);
    OskWorldPropState st;
    if (c && ref < c->ref_count) kes_phys_ground(c->refs[ref].sphere, !osk_world_prop_state(c->refs[ref].form_id, &st) || !st.animating || st.time < 0.1f);
}
static int app_prop_place(void *user,""", 1),
        ("    s->tick = s_solid_tick;\n    s_solid_moving++;\n", "    s->tick = s_solid_tick;\n    s_solid_moving++;\n    kes_ground_moved(cell, ref);\n", 1),
        ("    osk_prop_col_release(user, slot, cell, ref, at_rest, mesh, world);\n", "    osk_prop_col_release(user, slot, cell, ref, at_rest, mesh, world);\n    kes_ground_moved(cell, ref);\n", 1),
    ],
    "app/app_magic.c": [ # what a spell shows on whoever it strikes (kes_hits.inc.h)
        ("static int h_raycast(void *user, const f32 from[3], const f32 dir[3], f32 len, f32 *t) {\n    (void)user;\n    if (!M.col) return 0;\n    OskRayHit hit;\n    if (!osk_collision_raycast(M.col, from, dir, len, &hit)) return 0;\n    *t = hit.distance;\n",
         """#include "kes_hang.h"
static int h_raycast(void *user, const f32 from[3], const f32 dir[3], f32 len, f32 *t) { /* (a sign is in its way, too) */
    (void)user;
    if (!M.col) return 0;
    OskRayHit hit;
    const int wall = osk_collision_raycast(M.col, from, dir, len, &hit);
    if (kes_hang_ray(from, dir, wall ? hit.distance : len, &hit.owner, &hit.distance, hit.point, hit.normal)) return *t = hit.distance, 1;
    if (!wall) return 0;
    *t = hit.distance;
""", 1),
        ('#include "app/fx_art.h"\n', '#include "app/fx_art.h"\n#include "actor/body_clips.h"\n#include "kes_parts.h"\n'
         'static int kes_rite(const OskMagicSpell *s, u32 what, int fired);\nstatic void kes_rite_over(void), kes_hits_frame(f32 dt);\nint kes_hit_shown(u32 target, u64 model);\nvoid kes_hits_reset(void);\nstatic void kes_spells_pass(void);\n'
         'void kes_spell_passes(const f32 p0[3], const f32 p1[3], f32 r, u32 by, const OskMagicSpell *s); /* kes_rules_app.inc.h */\n', 1),
        ('            if (flew[i] || p->live) osk_quest_shot_passes(osk_quest_app_sys(), flew[i] ? was[i] : p->origin, p->pos, p->spell ? p->spell->form_id : 0u);\n        }\n',
         '            if (flew[i] || p->live) osk_quest_shot_passes(osk_quest_app_sys(), flew[i] ? was[i] : p->origin, p->pos, p->spell ? p->spell->form_id : 0u), kes_spell_passes(flew[i] ? was[i] : p->origin, p->pos, 10.f, p->caster, p->spell);\n        }\n    kes_spells_pass();\n', 1),
        ("        if (!h && out && both && s->art_body && osk_body_effects_xform(hw)) art_cast(", "        if (!h && out && both && s->art_body && kes_rite(s, what, fired)) art_release(&MA.body);\n"
         "        else if (!h) kes_rite_over();\n        if (!h && out && both && s->art_body && !kes_art_pieces(s->art_body) && osk_body_effects_xform(hw)) art_cast(", 1),
        ("            m->hand[c->dual ? 0 : h].fired != MA.prev_fired[h] && !(c->dual && h == 1)) {", "            m->hand[c->dual ? 0 : h].fired != MA.prev_fired[h] && !(c->dual && h == 1) && !kes_hit_shown(0, s->art_hit)) {", 1),
        ("    npc_art_frame(M.last_wdt);\n", "    npc_art_frame(M.last_wdt);\n    kes_hits_frame(M.last_wdt);\n", 1),
        ("void app_magic_load(const OskSaveImage *img) {\n    if (!M.ok) return;\n", "void app_magic_load(const OskSaveImage *img) {\n    if (!M.ok) return;\n    kes_hits_reset();\n", 1),
        (END, '#include "kes_hits.inc.h"\n', 1),
    ],
    "magic/magic.c": [ # the glow of an effect that is not to persist plays once, instead of for as long as the effect lasts
        ("static void put_shader(OskMagic *m,", "f32 kes_shader_once(u32 efsh);\nvoid kes_spell_shows(u32 target, const OskMagicSpell *s, const OskMagicEffect *e, u32 caster, f32 lasts, int held);\nstatic void put_shader(OskMagic *m,", 1),
        ("put_shader(m, id, e->hit_shader, !fire_forget ? 0.3f : shown > 1.f ? shown : 1.f);\n            }\n",
         "put_shader(m, id, e->hit_shader, !fire_forget ? 0.3f : e->flags & OSK_MGEF_F_FX_PERSIST ? (shown > 1.f ? shown : 1.f) : kes_shader_once(e->hit_shader));\n            }\n"
         "            kes_spell_shows(id, s, e, caster_id, shown, !fire_forget);\n", 1),
    ],
    "app/app_grab.inc.h": [ # what is lifted stays in the hand when the button is let go, until it is pressed again: a thumb cannot do both
        ("        if (!ref || osk_actors_pick(eye, fwd, 200.f, OSK_ACTOR_PICK_CONE, &(OskActorPick){0})) return; /* (somebody to talk to) */\n",
         "        if (!ref || talk_pick(eye, fwd, NULL)) return; /* (somebody to talk to) */\n", 1),
    ],
    "app/app_sit.inc.h": [ # no phantom Sit prompt while hands are bound, and no 25-degree cone dead-zone near NPCs
        ("    if (SU.state || s_sit.active || s_use.ref || IT.target.type != OSK_WTARGET_NONE || DR.target || DR.phase != OSK_APP_TRANSITION_NONE || A.camera.mode == OSK_CAMERA_FREE ||\n",
         "    if (SU.state || s_sit.active || s_use.ref || IT.target.type != OSK_WTARGET_NONE || DR.target || activation_off() || DR.phase != OSK_APP_TRANSITION_NONE || A.camera.mode == OSK_CAMERA_FREE ||\n", 1),
        ("    if (osk_actors_pick(eye, fwd, 200.f, OSK_ACTOR_PICK_CONE, &pk) && pk.dist < hit.distance + 16.f) return;\n",
         "    if (talk_pick(eye, fwd, &pk) && pk.dist < hit.distance + 16.f) return;\n", 1),
    ],
    "gfx/vita/gfx_gxm.c": [
        # little memory (kes_quality.c): textures and pictures in the first pool, what draws read in the second, and nothing of the one in the other
        ("    const int *order = k_order[prefer == GFX_POOL_MAIN];\n",
         "    static const int k_lean[2][3] = {{GFX_POOL_MAIN, -1, -1}, {GFX_POOL_CDRAM, GFX_POOL_MAIN, -1}};\n"
         "    const int *order = kes_lean() ? k_lean[prefer >= KES_TEX] : k_order[(prefer & ~KES_TEX) == GFX_POOL_MAIN];\n", 1),
        ("gfx_mem_alloc(vdm_size, 4096, GFX_POOL_MAIN, &vdm) || gfx_mem_alloc(vert_size, 4096, GFX_POOL_MAIN, &vring)",
         "gfx_mem_alloc(vdm_size, 4096, GFX_POOL_MAIN | KES_TEX, &vdm) || gfx_mem_alloc(vert_size, 4096, GFX_POOL_MAIN | KES_TEX, &vring)", 1), # (nor are these used here)
        ("gfx_mem_alloc(frag_size, 4096, GFX_POOL_MAIN, &fring)", "gfx_mem_alloc(frag_size, 4096, GFX_POOL_MAIN | KES_TEX, &fring)", 1),
        ("gfx_mem_alloc(fb_size, 256u << 10, GFX_POOL_CDRAM, &g_gfx.disp_mem[i])", "gfx_mem_alloc(fb_size, 256u << 10, GFX_POOL_CDRAM | KES_TEX, &g_gfx.disp_mem[i])", 1),
        ("        memset(g_gfx.disp_mem[i].ptr, 0, fb_size);\n", "        if (!kes_lean()) memset(g_gfx.disp_mem[i].ptr, 0, fb_size);\n", 1),
        ("SCE_GXM_DEPTHSTENCIL_SURFACE_ALIGNMENT, GFX_POOL_MAIN, &g_gfx.depth_mem)", "SCE_GXM_DEPTHSTENCIL_SURFACE_ALIGNMENT, GFX_POOL_MAIN | KES_TEX, &g_gfx.depth_mem)", 1),
        ("gfx_mem_alloc(pbuf_size, 4096, GFX_POOL_MAIN, &pbuf)", "gfx_mem_alloc(pbuf_size, 4096, GFX_POOL_MAIN | KES_TEX, &pbuf)", 1),
        ("diag_file_u32(\"gfx_cdram_mb\", 80, NULL)", "diag_file_u32(\"gfx_cdram_mb\", kes_lean() ? 144 : 80, NULL)", 1), # (pages that are not used are none)
        ("        if (mb > 104) mb = 104;\n", "        if (mb > 144) mb = 144;\n", 1),
        ("    u32 want = cdram2_size(0);\n", "    u32 want = kes_lean() ? 0u : cdram2_size(0);\n", 1),
        ("#include \"gfx_internal.h\"\n", AHEAD, 1),
        # a texture's levels blend into one another: without it the ground has hard lines between sharp and smeared, which walk along with the player
        ("            g_gfx_mip_nearest = diag_file_num(\"tex_mip_nearest.txt\", 1, &ff) != 0;", "            extern int kes_env(const char *name, int def);\n            g_gfx_mip_nearest = !kes_env(\"KES_TRILINEAR\", 1);", 1),
        ("g_gfx.cfg.frame_ring_bytes = 256u << 10;", "g_gfx.cfg.frame_ring_bytes = 640u << 10;", 1), # with room for them
        ("    osk_gfx_set_pacing(cfg->pacing);\n", "    osk_gfx_set_pacing(cfg->pacing);\n    kes_mode((int)cfg->vblank_interval);\n", 1), # settings: Graphics Mode
        ("static const u16 k_res[GFX_RES_COUNT][2]", "static u16 k_res[GFX_RES_COUNT][2]", 1),
        ("static u32 res_index(u32 w, u32 h) {\n", "static u32 res_index(u32 w, u32 h) {\n    if (kes_size_is(w, h)) { k_res[3][0] = (u16)w, k_res[3][1] = (u16)h; return 3; }\n", 1),
        ("{ return atomic_exchange_explicit(&s_flip_late_us, -1, memory_order_relaxed); }", "{ return kes_late(); }", 1), # whether there is time left
        ("    gfx_glow_mix();\n", "    gfx_glow_mix();\n    { extern void kes_bloom_tell(void); kes_bloom_tell(); }\n", 1), # the glow around what is bright
        ("    if (post || gfx_save_picture_wanted()) {\n        sceGxmEndScene(g_gfx.ctx, NULL, NULL);\n",
         "    if (post || gfx_save_picture_wanted()) {\n        kes_world_done();\n        sceGxmEndScene(g_gfx.ctx, NULL, NULL);\n", 1),
        ("    gfx_fade_screen();\n    gfx_text_flush();\n", "    gfx_fade_screen();\n    kes_world_texts();\n    gfx_text_flush();\n", 1), # which can have been drawn smaller
    ],
    "gfx/vita/gfx_shadow.c": [
        ("    return gfx_mem_alloc(bytes, 1024, GFX_POOL_CDRAM, &S.pool_mem)", "    return gfx_mem_alloc(bytes, 1024, GFX_POOL_CDRAM | KES_TEX, &S.pool_mem)", 1),
        ("        if (gfx_mem_alloc(sm_bytes, 64, GFX_POOL_CDRAM, &S.sun_mem[i])", "        if (gfx_mem_alloc(sm_bytes, 64, GFX_POOL_CDRAM | KES_TEX, &S.sun_mem[i])", 1),
        ("#include \"gfx_internal.h\"\n", AHEAD, 1), # people's & dragons' shadows: live every frame across 9 atlas slots (fits in depth_mem at 512/1024/2048)
        ("#define SH_MAX_CASTERS 2560u", "#define SH_MAX_CASTERS 4096u", 1),
        ("#define SH_ST_MAX      2560u", "#define SH_ST_MAX      4096u", 1),
        ("#define SH_ST_AT_MAX   700u ", "#define SH_ST_AT_MAX   1400u ", 1),
        ("S.quality == 1u ? 512u : 1024u;", "S.quality == 1u ? 512u : kes_shadow_res();", 1),
        # where there is little time small things cast none: a tile of the map is drawn in one picture, which takes the longer for it
        ("static u32 hash_u32(u32 h, u32 v) {\n", "static f32 s_kes_least = 1.0f; /* as long as the map that is being drawn is the newest */\nstatic u32 hash_u32(u32 h, u32 v) {\n", 1),
        ("    } else if (r < 42.0f) {\n", "    } else if (r < 42.0f * s_kes_least) {\n", 1),
        ("    return mh < 20.0f || sd->index_count < 16u ? -1 : 0;\n", "    return mh < 20.0f * s_kes_least || sd->index_count < 16u ? -1 : 0;\n", 1),
        ("    make_box(B, view, force_sun);\n    S.st_n = 0;\n", "    make_box(B, view, force_sun);\n    S.st_n = 0;\n    s_kes_least = kes_caster_least();\n", 1),
    ],
    "world/world.c": [ # an arrow in the world is one arrow and no quiver (below, app/app.c)
        ("static void stand_ins(CellSlot *s) {\n",
         """u64 kes_lies_mesh(u32 form, u64 own); /* app/app.c */
static int kes_stands(const OskCellRef *r, const u64 *keys, u32 nkeys, OskWorldStandIn *si) {
    const int is = s_stand.what(s_stand.user, r->form_id, si);
    const u32 base = is ? si->base : r->base_form_id;
    const u64 own = is ? si->mesh : r->mesh_index < nkeys ? keys[r->mesh_index] : 0, m = own ? kes_lies_mesh(base, own) : 0;
    if (!m || m == own) return is;
    si->base = base, si->mesh = m, si->radius = 40.f;
    return 1;
}
static void stand_ins(CellSlot *s) {
""", 1),
        ("        if (!s_stand.what(s_stand.user, refs[i].form_id, &si)) continue;\n        if (si.base && si.mesh) {",
         "        if (!kes_stands(&refs[i], (const u64 *)(const void *)(s->payload + h->mesh_offset), h->mesh_count, &si)) continue;\n        if (si.base && si.mesh) {", 1),
        ("if (!W.scratch[i] || !s_stand.what(s_stand.user, refs[i].form_id, &si) ||", "if (!W.scratch[i] || !kes_stands(&refs[i], key, h->mesh_count, &si) ||", 1),
    ],
    "gfx/gfx_lightset.h": [ # lamps (kes_quality.c)
        ("#define OSK_LSET_PIXEL_PX 48.0f", "float kes_light_px(void);\n#define OSK_LSET_PIXEL_PX kes_light_px()", 1),
    ],
    "gfx/vita/gfx_submit.c": [
        ("            osk_lcap_end(&s_lcap, osk_lcap_max(view->light_set_cap, s_gov.on ? s_gov.pl_px : 0.0f, s_gov.cfg.pl_max_px));",
         "            osk_lcap_end(&s_lcap, kes_light_max(osk_lcap_max(view->light_set_cap, s_gov.on ? s_gov.pl_px : 0.0f, s_gov.cfg.pl_max_px)));", 1),
        # a steady 60 (kes_steady.c): a number of draws that fit, and simpler shapes, in real pixels
        ("        if (g_gfx.cfg.vblank_interval) osk_gov_feedback(&s_gov, (f32)flip_late * 1e-3f);\n", "        if (kes_steady_gov((struct OskGov *)&s_gov)) {}\n        else if (g_gfx.cfg.vblank_interval) osk_gov_feedback(&s_gov, (f32)flip_late * 1e-3f);\n", 1),
        ("    pc.lod_px = osk_gov_lod_px(&s_gov, g_gfx.mesh_lod_px);\n    pc.lod_px_base = g_gfx.mesh_lod_px;\n",
         "    s_kes_coarse = kes_coarse(), s_kes_near = 1.0f - 0.6f * kes_give();\n    pc.lod_px = osk_gov_lod_px(&s_gov, g_gfx.mesh_lod_px * s_kes_coarse);\n    pc.lod_px_base = g_gfx.mesh_lod_px * s_kes_coarse;\n", 1),
        ("pc.lodblk_lod_px = view->world_map ? GFX_MAP_LAND_PX : g_gfx.lodblk_lod_px;", "pc.lodblk_lod_px = view->world_map ? GFX_MAP_LAND_PX : kes_far_land(g_gfx.lodblk_lod_px);", 1),
        ("static PrepItem s_pi[GFX_MAX_DRAWS]", "static f32 s_kes_coarse = 1.0f, s_kes_near = 1.0f; /* (of this picture) */\nstatic PrepItem s_pi[GFX_MAX_DRAWS]", 1),
        ("    osk_gov_add_ex(&s_gov, s_pi[i].rpx >= 0.0f, s_pi[i].rpx, s_pi[i].tris, s_pi[i].plv ? 0u : s_pi[i].pl, s_pi[i].at);\n}\n",
         "    osk_gov_add_ex(&s_gov, s_pi[i].rpx >= 0.0f, s_pi[i].rpx, s_pi[i].tris, s_pi[i].plv ? 0u : s_pi[i].pl, s_pi[i].at);\n"
         "    if (kes_kinds) { /* KES_STATS: what is drawn, by why it is not left out */\n"
         "        const OskDrawItem *it = &c->list->items[i];\n        const u32 pass = (u32)(it->sort_key >> OSK_SORT_PASS_SHIFT);\n"
         "        kes_kinds[s_pi[i].rpx >= 0.0f ? (s_pi[i].rpx < s_gov.cull_px ? 0 : s_pi[i].rpx < 2.0f * s_gov.cull_px ? 1 : 2) : s_pi[i].out ? 9 : it->lod ? 3 : is_skinned_item(it, s_pi[i].mesh_of) ? 4 : "
         "pass == OSK_PASS_TRANSLUCENT ? 5 : pass == OSK_PASS_TERRAIN ? 6 : pass == OSK_PASS_OPAQUE || pass == OSK_PASS_ALPHA_TEST ? 7 : 8]++;\n    }\n}\n", 1),
        ("osk_gov_far(k, c->proj_scale)", "osk_gov_far(k * s_kes_near, c->proj_scale)", 2),
        ("osk_gov_far(s_pi[i].k, c->proj_scale)", "osk_gov_far(s_pi[i].k * s_kes_near, c->proj_scale)", 1),
        ("                        if (eff_lod_px > 7.0f) eff_lod_px = 7.0f;\n                    } else if (rpx > 120.0f && eff_lod_px > 2.2f) {\n                        eff_lod_px = 2.2f;\n",
         "                        if (eff_lod_px > 7.0f * s_kes_coarse) eff_lod_px = 7.0f * s_kes_coarse;\n                    } else if (rpx > 120.0f && eff_lod_px > 2.2f * s_kes_coarse) {\n                        eff_lod_px = 2.2f * s_kes_coarse;\n", 1),
        ("                if (item_lod_px > 7.0f) item_lod_px = 7.0f;\n", "                if (item_lod_px > 7.0f * s_kes_coarse) item_lod_px = 7.0f * s_kes_coarse;\n", 1),
        ("                if (item_lod_px > 2.2f) item_lod_px = 2.2f;\n", "                if (item_lod_px > 2.2f * s_kes_coarse) item_lod_px = 2.2f * s_kes_coarse;\n", 1),
        ("/* Pass B, order-independent part: governor scale, point-light reach, state key (into s_keys[1][i]), block eligibility,\n",
         "/* how far it is for the order of drawing: half way between its middle and its near side */\n"
         "static f32 kes_near_side(const PrepCtx *c, u32 i, const OskDrawItem *it, f32 said) {\n"
         "    const GfxMeshObj *m = s_pi[i].mesh_of;\n"
         "    if (!m) return said;\n"
         "    if (fp_item(it)) return 0.0f;\n"
         "    const f32 *w = it->world, *e = c->view->cam_pos;\n"
         "    f32 q[3] = {m->sphere[0], m->sphere[1], m->sphere[2]}, r = m->sphere[3];\n"
         "    if (w) {\n"
         "        for (int k = 0; k < 3; k++) q[k] = w[4 * k] * m->sphere[0] + w[4 * k + 1] * m->sphere[1] + w[4 * k + 2] * m->sphere[2] + w[4 * k + 3];\n"
         "        r *= sqrtf(w[0] * w[0] + w[4] * w[4] + w[8] * w[8]);\n"
         "    }\n"
         "    return sqrtf((q[0] - e[0]) * (q[0] - e[0]) + (q[1] - e[1]) * (q[1] - e[1]) + (q[2] - e[2]) * (q[2] - e[2])) - 0.5f * r;\n"
         "}\n"
         "/* Pass B, order-independent part: governor scale, point-light reach, state key (into s_keys[1][i]), block eligibility,\n", 1),
        # what stands wholly behind something else is not drawn (kes_behind.c)
        ("static int item_outside(const PrepCtx *c, u32 i, PrepWorldCache *wc) {\n",
         "#include \"kes_behind.h\"\n"
         "static u8 s_behind_mark[GFX_MAX_DRAWS];\n"
         "/* The same for a body: the box around all that its bones move, of every piece of it that is drawn. */\n"
         "static int kes_body_behind(const PrepCtx *c, u32 i) {\n"
         "    const OskDrawItem *items = c->list->items, *it = &items[i];\n"
         "    const OskSkinView *s = s_pi[i].mesh_of->skv;\n"
         "    if (!s) return 0;\n"
         "    const u32 *first = (const u32 *)(s + 1);\n"
         "    const f32(*ball)[4] = (const f32(*)[4])(first + s->submeshes + 1u);\n"
         "    f32 lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};\n"
         "    u32 a = i, b = i + 1u;\n"
         "    while (a && items[a - 1u].world == it->world && items[a - 1u].mesh == it->mesh) a--;\n"
         "    while (b < c->n && items[b].world == it->world && items[b].mesh == it->mesh) b++;\n"
         "    for (; a < b; a++) {\n"
         "        const u32 sub = items[a].submesh;\n"
         "        if (sub >= s->submeshes || !items[a].bones) return 0;\n"
         "        for (u32 j = first[sub]; j < first[sub + 1u]; j++) {\n"
         "            const f32 *q = ball[j], *m = items[a].bones + (j - first[sub]) * 12u;\n"
         "            if (q[3] < 0.0f) continue;\n"
         "            for (int k = 0; k < 3; k++) {\n"
         "                const f32 p = m[k * 4] * q[0] + m[k * 4 + 1] * q[1] + m[k * 4 + 2] * q[2] + m[k * 4 + 3];\n"
         "                const f32 r = (q[3] + OSK_SKIN_VIEW_SPARE) * 1.05f;\n"
         "                lo[k] = fminf(lo[k], p - r), hi[k] = fmaxf(hi[k], p + r);\n"
         "            }\n"
         "        }\n"
         "    }\n"
         "    return lo[0] <= hi[0] && kes_behind_box(it->world, lo, hi, 20.0f); /* (it can have moved on since) */\n"
         "}\n"
         "static int kes_item_behind(const PrepCtx *c, u32 i, PrepWorldCache *wc) {\n"
         "    const OskDrawItem *it = &c->list->items[i];\n"
         "    const GfxMeshObj *m = s_pi[i].mesh_of;\n"
         "    const GfxSubDraw *d = s_pi[i].sub_of;\n"
         "    kes_behind_why = it->bones ? 8 : it->snow == OSK_DRAW_MANY ? 9 : it->particles || it->pass == OSK_PASS_SKY || fp_item(it) ? 10 : 2;\n"
         "    if (!kes_behind_on() || kes_behind_why > 8) return 0;\n"
         "    if (it->bones) {\n"
         "        if (!wc->have_hid) wc->hid = (u8)kes_body_behind(c, i), wc->hid_why = (u8)kes_behind_why, wc->have_hid = 1;\n"
         "        kes_behind_why = wc->hid_why;\n"
         "        return wc->hid;\n"
         "    }\n"
         "    if (d->vb2) { /* a quarter of a cell of land */\n"
         "        f32 ctr[3];\n"
         "        const f32 r = osk_draw_world_sphere(it->world, d->sphere, ctr), hz = sqrtf(fmaxf(r * r - 2.0f * 1024.0f * 1024.0f, 1.0f));\n"
         "        const f32 lo[3] = {ctr[0] - 1024.0f, ctr[1] - 1024.0f, ctr[2] - hz}, hi[3] = {ctr[0] + 1024.0f, ctr[1] + 1024.0f, ctr[2] + hz};\n"
         "        return kes_behind_box(NULL, lo, hi, 0.0f);\n"
         "    }\n"
         "    if (!(m->sphere[3] > 0.0f)) return 0;\n"
         "    if (!wc->have_hid) wc->hid = (u8)kes_behind_box(it->world, m->bmin, m->bmax, 4.0f), wc->hid_why = (u8)kes_behind_why, wc->have_hid = 1;\n"
         "    kes_behind_why = wc->hid_why;\n"
         "    if (wc->hid) return 1;\n"
         "    u32 n = 0;\n"
         "    const OskMeshRun *run = sub_runs(m, it->submesh, 0, &n);\n"
         "    f32 lo[3], hi[3];\n"
         "    if (run && n <= 16u) {\n"
         "        s32 a[3] = {32767, 32767, 32767}, b[3] = {-32768, -32768, -32768};\n"
         "        for (u32 k = 0; k < n; k++)\n"
         "            for (int x = 0; x < 3; x++) a[x] = run[k].lo[x] < a[x] ? run[k].lo[x] : a[x], b[x] = run[k].hi[x] > b[x] ? run[k].hi[x] : b[x];\n"
         "        for (int x = 0; x < 3; x++) {\n"
         "            const f32 p = (f32)a[x] * m->pos_scale[x] + m->pos_bias[x], q = (f32)b[x] * m->pos_scale[x] + m->pos_bias[x];\n"
         "            lo[x] = fminf(p, q), hi[x] = fmaxf(p, q);\n"
         "        }\n"
         "    } else if (d->sphere[3] > 0.0f && m->sub_count > 1u) {\n"
         "        for (int x = 0; x < 3; x++) lo[x] = fmaxf(d->sphere[x] - d->sphere[3], m->bmin[x]), hi[x] = fminf(d->sphere[x] + d->sphere[3], m->bmax[x]);\n"
         "    } else return 0;\n"
         "    if (!(run && n <= 16u && m->sub_count < 2u) && kes_behind_box(it->world, lo, hi, 4.0f)) return 1;\n"
         "    if (!run || n < 2u || n > 96u) return 0;\n"
         "    for (u32 k = 0; k < n; k++) { /* each of its parts behind something else */\n"
         "        for (int x = 0; x < 3; x++) {\n"
         "            const f32 p = (f32)run[k].lo[x] * m->pos_scale[x] + m->pos_bias[x], q = (f32)run[k].hi[x] * m->pos_scale[x] + m->pos_bias[x];\n"
         "            lo[x] = fminf(p, q), hi[x] = fmaxf(p, q);\n"
         "        }\n"
         "        if (!kes_behind_box(it->world, lo, hi, 4.0f)) return 0;\n"
         "    }\n"
         "    return 1;\n"
         "}\n"
         "static int item_outside(const PrepCtx *c, u32 i, PrepWorldCache *wc) {\n", 1),
        ("    u8 two : 1; /* a body's piece", "    u8 behind : 1; /* something stands before all of it */\n    u8 two : 1; /* a body's piece", 1),
        ("have_view, have_in, inside;\n", "have_view, have_in, inside, have_hid, hid, hid_why;\n", 1),
        ("wc->have_view = wc->have_in = 0;\n", "wc->have_view = wc->have_in = wc->have_hid = 0;\n", 1),
        ("    if (item_outside(c, i, wc) || (i - list->through_first",
         "    const int kes_out = item_outside(c, i, wc);\n"
         "    int kes_hid = !kes_out && kes_item_behind(c, i, wc);\n"
         "    if (kes_behind_check()) s_behind_mark[i] = (u8)(kes_behind_check() == 3 ? kes_behind_why : kes_hid), kes_hid = 0;\n"
         "    if (kes_out || kes_hid || (i - list->through_first", 1),
        ("        prep_a_outside(c, i, pass, wc);\n", "        prep_a_outside(c, i, pass, wc);\n        if (kes_hid) s_pi[i].behind = 1;\n", 1),
        ("        g_gfx_extra_building.run_out_draws++;\n", "        g_gfx_extra_building.run_out_draws++;\n        if (s_pi[i].behind) kes_behind_left(s_pi[i].tris);\n", 1),
        ("    unseen_view(view);\n    gfx_dbg_remap_sync();\n",
         "    unseen_view(view);\n"
         "    kes_behind_view(view->view_proj, view->cam_pos, view->z_near, view->z_far, !g_gfx.in_localmap && !view->world_map && !view->local_map);\n"
         "    gfx_dbg_remap_sync();\n", 1),
        ("    pc.inst_max = s_inst_on && pc.blk_cache", "    pc.inst_max = s_inst_on && !kes_behind_check() && pc.blk_cache", 1),
        ("                s_draw_spans = cut > 0 ? (u32)cut : 0u;\n", "                s_draw_spans = cut > 0 ? (u32)cut : 0u;\n                if (kes_behind_check()) kes_behind_mark(s_behind_mark[ii]);\n", 1),
        ("                s_draw_spans = 0;\n                s_draw_fade = 255;\n", "                s_draw_spans = 0;\n                if (kes_behind_check()) kes_behind_mark(0);\n                s_draw_fade = 255;\n", 1),
        # "identical" where there is no sun: no more, since the light from all around shows what is carved (cg2essl.py, relief). Small things only
        ("    if (c->zero_sun && !s_pi[i].snow && (!s_pi[i].pl || s_pi[i].plv) && !d->vb2 && d->program >= 0 &&\n",
         "    if (c->zero_sun && !s_pi[i].snow && (!s_pi[i].pl || s_pi[i].plv) && !d->vb2 && d->program >= 0 && m->sphere[3] * prep_wc_lod_k(wc, it, m, c) < kes_relief_px() &&\n", 1),
        # what a metal mirrors is a draw of its own: small ones go without where there is no time
        ("d2 * SHINE_MIN_PX * SHINE_MIN_PX) return;", "d2 * kes_shine_px() * kes_shine_px()) return;", 1),
        ("    const f32 far_k = (SHINE_FAR - (sqrtf(d2) - r)) * (1.0f / 300.0f); /* its nearest side */\n",
         "    f32 far_k = (SHINE_FAR - (sqrtf(d2) - r)) * (1.0f / 300.0f); /* its nearest side */\n"
         "    const f32 px_k = (r * view->proj[5] * (GFX_H * 0.5f) / (sqrtf(d2) * kes_shine_px()) - 1.0f) * 4.0f;\n"
         "    if (px_k < far_k) far_k = px_k;\n", 1),
        # not the shape either: solid things near ones first (kes_band)
        ("        } else if (c->at_bands && pass == OSK_PASS_ALPHA_TEST) {\n",
         "        } else if (pass == OSK_PASS_OPAQUE && kes_bands()) {\n"
         "            const u32 grp = d->mat_slot != GFX_MAT_SLOT_NONE ? d->mat_slot : (0x100u | (it->mesh & 0xFFu));\n"
         "            const u32 band = kes_band(kes_near_side(c, i, it, c->view->z_near + (f32)(u32)(key & 0xFFFFFFu) * (1.0f / 16777215.0f) * c->z_range));\n"
         "            key = ((u64)pass << 60) | ((u64)(band & 7u) << 57) | ((u64)((u32)sort_prog & 0xFFFu) << 45) |\n"
         "                  ((u64)(d->diffuse & 0xFFFu) << 33) | ((u64)(grp & 0x1FFu) << 24) | (key & 0xFFFFFFu);\n"
         "        } else if (c->at_bands && pass == OSK_PASS_ALPHA_TEST) {\n", 1),
        ("(at_bands && pass == OSK_PASS_ALPHA_TEST) ? ~", "(pass == OSK_PASS_OPAQUE ? kes_bands() : at_bands) ? ~", 1),
        # first person: the upper arm comes nearer to the eye in a swing than the world's near plane (15), which cut it
        # open: one looked into it. The arms have a depth range of their own, so they get a near plane of their own too
        ("static void abi_draw(const OskDrawItem *it, const GfxMeshObj *m, const GfxSubDraw *d, int prog, const OskFrameView *view,\n",
         "#define KES_ARM_NEAR 5.0f\n"
         "static f32 s_arm_z = 1.0f, s_arm_w; /* clip z = far / (far - near) * (w - near): of the nearer plane, from the other's z and w */\n"
         "static struct { const OskShFrame *of; OskShFrame *ub; } s_arm_ub[4];\n"
         "static void kes_arm_begin(const OskFrameView *v) {\n"
         "    const f32 n = v->z_near, f = v->z_far, k = KES_ARM_NEAR / n, b = f / (f - KES_ARM_NEAR);\n"
         "    const int on = n > KES_ARM_NEAR && f > n;\n"
         "    s_arm_z = on ? b * k * (f - n) / f : 1.0f, s_arm_w = on ? b * (1.0f - k) : 0.0f;\n"
         "    memset(s_arm_ub, 0, sizeof s_arm_ub);\n"
         "}\n"
         "static void kes_arm_rows(f32 *rows) { /* four clip rows */\n"
         "    for (int i = 0; i < 4; i++) rows[8 + i] = s_arm_z * rows[8 + i] + s_arm_w * rows[12 + i];\n"
         "}\n"
         "static const OskShFrame *kes_arm_frame(const OskShFrame *of) {\n"
         "    u32 i = 0;\n"
         "    while (i < 4u && s_arm_ub[i].of && s_arm_ub[i].of != of) i++;\n"
         "    if (i == 4u) return of;\n"
         "    if (!s_arm_ub[i].of) {\n"
         "        OskShFrame *f = (OskShFrame *)gfx_frame_alloc(sizeof *f, 16);\n"
         "        if (!f) return of;\n"
         "        memcpy(f, of, sizeof *f);\n"
         "        kes_arm_rows(f->v[OSK_F_VIEWPROJ]);\n"
         "        s_arm_ub[i].of = of, s_arm_ub[i].ub = f;\n"
         "    }\n"
         "    return s_arm_ub[i].ub;\n"
         "}\n\n"
         "static void abi_draw(const OskDrawItem *it, const GfxMeshObj *m, const GfxSubDraw *d, int prog, const OskFrameView *view,\n", 1),
        ("    s_draw_lset_eff = (ls_ub && ls_ub != orig_ub) ? s_draw_lset : 0u;\n",
         "    s_draw_lset_eff = (ls_ub && ls_ub != orig_ub) ? s_draw_lset : 0u;\n"
         "    if (s_fp_vp && frame_ub) frame_ub = kes_arm_frame(frame_ub);\n", 1),
        ("        if (p->model.param) write_model_rows((float *)vb + p->model.offset, it, m, view); /* terrain_pl4_v */\n",
         "        if (s_fp_vp) kes_arm_rows((float *)vb + p->draw.offset);\n"
         "        if (p->model.param) write_model_rows((float *)vb + p->model.offset, it, m, view); /* terrain_pl4_v */\n", 1),
        ("    memset(s_shade_ub, 0, sizeof s_shade_ub);", "    kes_arm_begin(view);\n    memset(s_shade_ub, 0, sizeof s_shade_ub);", 1),
        # rings on water: after it, before what is seen through (kes_rings.inc.h)
        ("/* Effect shaders over bodies (OskMembraneItem)", """int kes_rings_draw(const OskFrameView *v, GfxSubDraw *d);
static void draw_rings(const OskFrameView *view, const OskShFrame *frame_ub) {
    static GfxMeshObj quads;
    static f32 w[12];
    GfxSubDraw d;
    if (g_gfx.dbg || !kes_rings_draw(view, &d)) return;
    fp_viewport_reset();
    memset(w, 0, sizeof w);
    w[0] = w[5] = w[10] = 1.0f, w[3] = view->cam_pos[0], w[7] = view->cam_pos[1], w[11] = view->cam_pos[2];
    OskDrawItem it = {0};
    it.pass = OSK_PASS_TRANSLUCENT, it.world = w;
    for (int a = 0; a < 3; a++) quads.pos_scale[a] = GFX_DECAL_RANGE / 32767.0f;
    s_draw_lset = 0;
    abi_draw(&it, &quads, &d, d.program, view, frame_ub, NULL);
}

/* Effect shaders over bodies (OskMembraneItem)""", 1),
        ("    int decals_done = 0; ", "    int rings_done = 0;\n    int decals_done = 0; ", 1),
        ("{ draw_sky(view, frame_ub); sky_done = 1; }\n", "{ draw_sky(view, frame_ub); sky_done = 1; }\n"
         "                if (!rings_done && frame_ub && (it->sort_key >> OSK_SORT_PASS_SHIFT) > OSK_PASS_WATER && at_phase != 1) { draw_rings(view, frame_ub); rings_done = 1; }\n", 1),
        ("    if (!sky_done && frame_ub) draw_sky(view, frame_ub);\n", "    if (!sky_done && frame_ub) draw_sky(view, frame_ub);\n    if (!rings_done && frame_ub) draw_rings(view, frame_ub);\n", 1),
    ],
    "app/fx_art.c": [ # a glow is not drawn nearer the eye where it can fade out before what is behind it (cg2essl.py, kes_fade)
        ("#define ART_MAX 48\n", "#define ART_MAX 160\n", 1),
        ("#define CASTS 24 ", "#define CASTS 64 ", 1),
        (END, '#include "kes_parts.inc.h"\n', 1),
        ("    if (!(l > 1.f)) return;\n    const f32 p = 0.35f", "    int kes_soft(void);\n    if (!(l > 1.f) || kes_soft()) return;\n    const f32 p = 0.35f", 1),
    ],
    "gfx/vita/gfx_resource.c": [
        ("    *texture_mb = b.texture_mb + (b.terrain_mb - t_mb);\n", "    *texture_mb = b.texture_mb + (b.terrain_mb - t_mb);\n    if (kes_lean() > 1) *mesh_mb = 22, *texture_mb = 34;\n", 1),
        ("gfx_mem_alloc(size, 128, GFX_POOL_CDRAM, &s_pend[i].mem)", "gfx_mem_alloc(size, 128, kind == PEND_TEX ? GFX_POOL_CDRAM | KES_TEX : GFX_POOL_CDRAM, &s_pend[i].mem)", 1),
        ("gfx_mem_alloc(face * 6u, 128, GFX_POOL_CDRAM, out)", "gfx_mem_alloc(face * 6u, 128, GFX_POOL_CDRAM | KES_TEX, out)", 1),
        ("    total_kb -= osk_gfx_spare_mb() << 10;\n", "    total_kb -= osk_gfx_spare_mb() << 10;\n    if (kes_lean() && g_gfx.pool[GFX_POOL_CDRAM].size > 80u << 20) total_kb -= (g_gfx.pool[GFX_POOL_CDRAM].size >> 10) - (80u << 10);\n", 1),
        # nor this: the driver is told which vertices a mesh's indices use (range_of)
        ("int gfx_texture_alpha(OskGpuTexture h, u8 *a, u32 cap, u32 *w, u32 *hh) {\n",
         "int gfx_texture_alpha(OskGpuTexture h, u8 *a, u32 cap, u32 *w, u32 *hh) {\n    if (kes_is_etc2()) return 0; /* ETC2_EAC blocks, not BC3 */\n", 1),
        ("    int plant = h->submesh_count > 0;\n", "    if (!osk_synth_kind(h) && p->size > h->index_offset) kes_still(base + h->index_offset, p->size - h->index_offset);\n    int plant = h->submesh_count > 0;\n", 1),
        ("(m->flags & OSK_MAT_SOFT_EFFECT)) b->v[OSK_M_EXTRA1][1] = 0.35f;", "(m->flags & OSK_MAT_SOFT_EFFECT) && !kes_soft()) b->v[OSK_M_EXTRA1][1] = 0.35f;", 1),
        ("        const OskEffPal *fit;\n        if (effect_fast(m, &fit)) {", # how soft
         "        if (kes_soft() && (m->flags & OSK_MAT_SOFT_EFFECT)) b->v[OSK_M_EXTRA1][2] = 1.0f / fmaxf(half_to_f32(m->param_h[0]), 16.0f);\n"
         "        const OskEffPal *fit;\n        if (effect_fast(m, &fit)) {", 1),
    ],
    "game/physics.c": [ # loose things: this processor has the time to look at all that is near them (with 32 triangles the table itself was at times left out)
        ("#define MAX_TRIS 768", "#define MAX_TRIS 3072", 1),
        ("#define CACHE_TRIS 32 ", "#define CACHE_TRIS 128 ", 1),
        ("#define GATHER_TRIS 320u", "#define GATHER_TRIS 2000u", 1),
        ("#define FIND_MAX 12u ", "#define FIND_MAX 24u ", 1),
        ("#define FIND_US 600u ", "#define FIND_US 3000u ", 1),
        # two that were put into each other (bottles on a shelf) part slowly and gain no speed by it, as with the ground (contacts())
        ("        f32 n[3], depth;\n        if (b->sphere) {\n            for (int k = 0; k < 3; k++) n[k] = p[k] - b->x[k];",
         "        f32 n[3], depth, pre = 0.f;\n        if (b->sphere) {\n            for (int k = 0; k < 3; k++) n[k] = p[k] - b->x[k];", 1),
        ("            mtv(b->rot, on, d); /* object -> inertia frame (rot^T n) */\n",
         "            if (have_lp) {\n                pre = depth + ((l[0] - lp[0]) * on[0] + (l[1] - lp[1]) * on[1] + (l[2] - lp[2]) * on[2]) * b->scale; /* how deep it was a substep ago */\n"
         "                pre = pre < 0.f ? 0.f : pre > depth ? depth : pre;\n            }\n            mtv(b->rot, on, d); /* object -> inertia frame (rot^T n) */\n", 1),
        ("        if (depth > 6.f) depth = 6.f;\n", "        const f32 deep = depth, out = pre > 0.5f ? 0.5f : pre;\n        depth -= pre - out;\n        if (depth > 6.f) depth = 6.f;\n", 1),
        ("            if (!a->awake && !a->keyframed && depth > 1.f) wake_with_contacts(a, dt);\n            if (!b->awake && !b->keyframed && depth > 1.f) wake_with_contacts(b, dt);\n",
         "            if (!a->awake && !a->keyframed && deep > 1.f) wake_with_contacts(a, dt);\n            if (!b->awake && !b->keyframed && deep > 1.f) wake_with_contacts(b, dt);\n", 1),
        ("        if (a_mob) shift(a, Ra, r, n, lam);\n        else if (!a->awake && !a->keyframed && depth > 1.f) wake_with_contacts(a, dt);\n",
         "        if (out > 0.f) {\n            const f32 lp0 = (out < depth ? out : depth) / (wa + wb), m[3] = {-n[0], -n[1], -n[2]};\n"
         "            if (a_mob) shift_prev(a, Ra, r, n, lp0);\n            if (b_mob) shift_prev(b, Rb, rb, m, lp0);\n        }\n"
         "        if (a_mob) shift(a, Ra, r, n, lam);\n        else if (!a->awake && !a->keyframed && deep > 1.f) wake_with_contacts(a, dt);\n", 1),
        ("        } else if (!b->awake && !b->keyframed && depth > 1.f) {\n", "        } else if (!b->awake && !b->keyframed && deep > 1.f) {\n", 1),
        # a round hollow thing has more than eight pieces: a bucket eleven, a kettle seventeen (tools/patch_oskc.py)
        ("static void contacts(Body *b, f32 h, u32 pass) {\n", "#include \"kes_phys.inc.h\"\nstatic void contacts(Body *b, f32 h, u32 pass) {\n", 1),
    ],
    "game/settings.c": [
        ('    s->eye_height = 118.0f;      /* [ASSUMED] */\n',
         '    s->eye_height = 120.5f;      /* where the first-person clips have Camera1st, standing (mt_idle, 1hm_idle ...) */\n', 1),
        ('    s->sneak_eye_height = 80.0f; /* [ASSUMED] */\n',
         '    s->sneak_eye_height = 86.4f; /* and crouched (sneakmtidle, sneakwalk_forward ...) */\n', 1),
("s->radius = 24.0f;           /* [ASSUMED] */", "s->radius = 22.0f;           /* the skeleton's BSBound, as everybody else */", 1),
        # measured in the original, 20 times slower, by its own clock: he runs at full speed (350 in iron) within 5 ms of the key, and stands as soon after it
        ("    s->ground_accel = 2200.0f;   /* [ASSUMED] */\n    s->ground_decel = 2800.0f;   /* [ASSUMED] */\n", "    s->ground_accel = s->ground_decel = 1e6f;\n", 1)],
    "game/player.c": [ # who is put somewhere stands there, and does not fall out of the loading screen
        ("    f32 rate = p->swimming ? s->ground_accel\n", "    f32 rate = p->swimming ? 2200.0f\n", 1),
        ("void osk_player_place(", "int kes_placed; /* 1: put here (a load, a door), 2: and no ground below him; he stands until he really falls */\nvoid osk_player_place(", 1),
        ('    p->in_jump = p->falling = p->flung = 0;\n    p->last_land_vz = 0.f;\n', '    p->in_jump = p->falling = p->flung = 0;\n    kes_placed = 1;\n    p->last_land_vz = 0.f;\n', 1),
        ('    p->grounded = 1;\n    p->in_jump = p->falling = p->flung = 0;\n', '    p->grounded = 1;\n    kes_placed = 0;\n    p->in_jump = p->falling = p->flung = 0;\n', 1),
        ("        if (p->grounded) {\n            f32 move[3] = { p->vel[0] * dt, p->vel[1] * dt, 0 };\n",
         "        if (kes_placed == 1) {\n            OskSweepHit h;\n            kes_placed = 2;\n"
         "            if (!p->grounded && !p->in_jump && osk_collision_ground_probe(w, &cap, p->pos, 48.f, s->skin, &h) && ground_hit(w, &h, walk_cos)) {\n"
         "                p->pos[2] -= 48.f * h.t;\n                p->prev_pos[2] = p->pos[2];\n                set_grounded(p);\n            }\n        }\n"
         "        if (p->grounded) {\n            f32 move[3] = { p->vel[0] * dt, p->vel[1] * dt, 0 };\n", 1),
        ("    if (!p->grounded) p->ground_owner = OSK_COL_OWNER_NONE;\n", "    if (!p->grounded) p->ground_owner = OSK_COL_OWNER_NONE;\n    if (p->in_jump || p->vel[2] < -400.f) kes_placed = 0;\n", 1),
    ],
    "game/player_body.c": [
        ('    const int r1_drawn = f->first_person && !f->hidden && fp_drawn;\n    if (B.r1.ok && f->first_person && !f->hidden && (fp_drawn || !B.r1.model_valid)) {\n',
         '    const int r1_drawn = f->first_person && !f->hidden && fp_drawn;\n    /* running with empty hands: nothing of him is drawn, but the clip (mt_runforward) lifts the eyes by two units at each step all the same */\n    const int kes_bob = f->first_person && !f->hidden && !fp_drawn && !f->sneaking && !f->swimming && (B.run_w > 0.f || B.sprint_w > 0.f);\n    if (B.r1.ok && f->first_person && !f->hidden && (fp_drawn || kes_bob || !B.r1.model_valid)) {\n', 1),
        ('        if (B.r1.cam_bone >= 0 && r1_drawn) {\n',
         '        if (B.r1.cam_bone >= 0 && (r1_drawn || kes_bob)) {\n', 1),
        ('B.head_on = (u8)r1_drawn;',
         'B.head_on = (u8)(r1_drawn || kes_bob);', 1),
        ('    if (!r1_drawn) B.head_on = 0;\n',
         '    if (!r1_drawn && !kes_bob) B.head_on = 0;\n', 1),
       
        ("swings && swung ? (now == OSK_BODY_ACT_POWER ? 0.05f", "swings && swung ? (now == OSK_BODY_ACT_POWER ? 0.09f", 1),
        ("    B.act_w = approach(B.act_w, want_act, 8.f, dt);\n", "    if (!kes_act_step(f, dt)) B.act_w = approach(B.act_w, want_act, 8.f, dt);\n", 1),
        ("            rig_pose(&B.r3, f, armed, dt);\n", "            rig_pose(&B.r3, kes_act_frame(f), armed, dt);\n", 1),
        ("        rig_pose(&B.r1, f, fp_armed || !B.torch.ok, dt);\n", "        rig_pose(&B.r1, kes_act_frame(f), fp_armed || !B.torch.ok, dt);\n", 1),
        ("    B.swim_w = approach(B.swim_w, f->swimming ? 1.f : 0.f, 4.f, dt);\n", "    B.swim_w = approach(B.swim_w, f->swimming ? 1.f : 0.f, 5.f, dt); /* SwimStart, SwimStop */\n", 1),
        ("        B.swim_go = approach(B.swim_go, go ? 1.f : 0.f, 4.f, dt);\n", "        B.swim_go = approach(B.swim_go, go ? 1.f : 0.f, 2.f, dt); /* Swim_Behavior: 0.5secondBlend */\n", 1),
        ("    B.walk_w = approach(B.walk_w, want_walk, 8.f, dt);\n", "    B.walk_w = approach(B.walk_w, want_walk, kes_walk_rate(f, want_walk), dt);\n", 1),
        ("    B.sprint_w = approach(B.sprint_w, want_sprint, 6.f, dt);\n", "    B.sprint_w = approach(B.sprint_w, want_sprint, 5.f, dt); /* SprintSyncBlendTransition */\n", 1), # nor this: a blow struck while walking turns the hips too (kes_body.inc.h)
        ("    int spine, spines[3];\n", "    int spine, spines[3], hips, thigh[2];\n", 1),
        ("    r->spine = r->spines[0] = spine;\n",
         "    r->spine = r->spines[0] = spine;\n    r->hips = find_bone(&r->skel, \"NPC Pelvis [Pelv]\");\n"
         "    r->thigh[0] = find_bone(&r->skel, \"NPC L Thigh [LThg]\"), r->thigh[1] = find_bone(&r->skel, \"NPC R Thigh [RThg]\");\n", 1),
        ("/* The sway's own clock: its speed", "#include \"kes_body.inc.h\"\n\n/* The sway's own clock: its speed", 1),
        ("                spine_keep(r, B.pa, B.pb);\n", "                kes_strike(r, B.pa, B.pb, B.act_w);\n", 1),
        # and jumps, falls and landings go as in the game's own graph
        ("    B.st.clips3 = (u32)rig_load(&B.r3, \"meshes/actors/character/character assets/skeleton.hkx\", kClips3);\n",
         "    B.st.clips3 = (u32)rig_load(&B.r3, \"meshes/actors/character/character assets/skeleton.hkx\", kClips3);\n    kes_air_load();\n", 1),
        ("static void *load_payload(u64 key, u32 *size_out) {", "static void kes_air_load(void);\nstatic void kes_air_free(void);\nstatic void *load_payload(u64 key, u32 *size_out) {", 1),
        ("    rig_free(&B.r3);\n    rig_free(&B.r1);\n", "    kes_air_free();\n    rig_free(&B.r3);\n    rig_free(&B.r1);\n", 1),
        ("""    if (B.air_w > 0.f && (r->have[CL_JUMP] || r->have[CL_FALL])) {
        int c = (B.t_air < (r->have[CL_JUMP] ? r->clip[CL_JUMP].duration : 0.f) || !r->have[CL_FALL]) ? CL_JUMP : CL_FALL;
        f32 t = c == CL_JUMP ? B.t_air : B.t_air - (r->have[CL_JUMP] ? r->clip[CL_JUMP].duration : 0.f);
        sample_into(r, c, t, c == CL_FALL, B.pb);
        osk_anim_blend(B.pa, B.pa, B.pb, B.air_w, n);
    }
    if (B.land_w > 0.f && r->have[CL_LAND]) {
        sample_into(r, CL_LAND, B.t_land, 0, B.pb);
        osk_anim_blend(B.pa, B.pa, B.pb, B.land_w, n);
    }
""", "    kes_air_pose(r, armed, B.pa, B.pb, B.pc, B.pd);\n", 1),
        ("""    if (f->grounded) {
        if (!B.was_grounded && B.air_grace > 0.12f) B.t_land = 0.f, B.land_w = 1.f;
        B.air_grace = 0.f;
    } else {
        if (f->jumped) B.air_grace = 0.25f, B.t_air = 0.f;
        else if (B.was_grounded) B.t_air = 1e3f; /* walked off a ledge: fall loop */
        B.air_grace += dt;
        B.t_air += dt;
    }
    const int eff_ground = f->grounded || f->swimming || (!f->jumped && B.air_grace <= 0.12f);
    if (f->swimming) B.t_land = 1e3f, B.land_w = 0.f, B.air_grace = 0.f;
""", "    const int eff_ground = kes_air_step(f, dt);\n", 1),
        ("        heading_world(B.r3.world, f->heading, f->pos);\n", "        heading_world(B.r3.world, kes_facing(f, dt), f->pos);\n", 1),
        ("""    B.t_land += dt;
    if (B.t_land > 0.35f) B.land_w = approach(B.land_w, 0.f, 4.f, dt);
    B.air_w = approach(B.air_w, eff_ground ? 0.f : 1.f, 8.f, dt);
""", "    B.air_w = approach(B.air_w, eff_ground ? 0.f : 1.f, eff_ground ? 10.f : 5.f, dt);\n", 1),
    ],
    "game/mount.c": [ # nor this: a horse that skips over a kerb or down a bank gallops on; it falls where the ground is gone
        ("        m->grounded = b->grounded, m->swimming = b->swimming;\n",
         "        static f32 off;\n        off = b->grounded || b->swimming ? 0.f : off + dt;\n"
         "        const int hop = off < 0.7f && b->fall_peak_z - b->pos[2] < 100.f * m->scale && !b->in_jump && !b->swimming;\n"
         "        m->grounded = b->grounded || hop, m->swimming = b->swimming;\n", 1),
    ],
    # the game's own numbers (TESV.exe): how much quieter others speak than who is talked to, and how fast one room's echo becomes the next's
    # voices and music as the game has them, decoded while they play (kes_voices.inc.h, kes_wma.c)
    "audio/audio.h": [("#define OSK_AUDIO_MAX_STREAMS 8u", "#define OSK_AUDIO_MAX_STREAMS 12u", 1), ("#define OSK_AUDIO_MAX_PAKS 8u", "#define OSK_AUDIO_MAX_PAKS 12u", 1)],
    "audio/audio_internal.h": [
        ("static inline u64 osk_audio_entry_offset(const OskAudioEntry *e) { return (u64)e->block * OSK_PAK_DATA_ALIGN; }\n", "#include \"kes_wma.h\"\n", 1),
        ("    u32 count;\n} OskAudioPak;\n", "    u32 count;\n    u8 raw, bytes; /* .fuz and .xwm; places in bytes */\n} OskAudioPak;\n"
         "static inline u64 osk_audio_entry_offset(const OskAudioPak *p, const OskAudioEntry *e) { return p->bytes ? e->block : (u64)e->block * OSK_PAK_DATA_ALIGN; }\n", 1),
        ("    OskStreamRing ring;\n    u8 *buf;\n} OskStream;\n", "    OskStreamRing ring;\n    u8 *buf;\n    KesWma *wma;\n} OskStream;\n", 1),
    ],
    "audio/io.c": [
        ("OskResult osk_audio_mount(const char *path)\n", "#include \"kes_voices.inc.h\"\n\nOskResult osk_audio_mount(const char *path)\n", 1),
        ("osk_file_read_at(&p->file, osk_audio_entry_offset(e), bank,", "osk_file_read_at(&p->file, osk_audio_entry_offset(p, e), bank,", 1),
        ("osk_file_read_at(&pak->file, osk_audio_entry_offset(e), mem,", "osk_file_read_at(&pak->file, osk_audio_entry_offset(pak, e), mem,", 1),
        ("    OSK_LOGI(\"audio: mounted %s (%u entries)\", path, (unsigned)p->count);\n", "    OSK_LOGI(\"audio: mounted %s (%u entries)\", path, (unsigned)p->count);\n    kes_voices_mount(a, path, p);\n", 1),
        ("    OskStream *s = user;\n    return osk_file_read_at(&s->pak->file, s->offset + s->hdr", "    OskStream *s = user;\n    const u32 group = (u32)s->hdr.block_bytes * s->hdr.channels;\n"
         "    if (s->wma) return kes_wma_blocks(s->wma, offset / group, bytes / group, dst);\n    return osk_file_read_at(&s->pak->file, s->offset + s->hdr", 1),
        ("    if (s->size < sizeof s->hdr ||\n", "    if (kes_stream_open(s)) {\n    } else if (s->size < sizeof s->hdr ||\n", 1),
        ("        if (atomic_load_explicit(&s->released, memory_order_acquire)) {\n", "        if (atomic_load_explicit(&s->released, memory_order_acquire)) {\n            kes_stream_close(s);\n", 1),
    ],
    "audio/audio.c": [
        ("        c.memory_bytes = 6u * 1024 * 1024;", "        c.memory_bytes = 8u * 1024 * 1024;", 1),
        ("        c.streams = 6;", "        c.streams = OSK_AUDIO_MAX_STREAMS;", 1),
        ("    c->offset = osk_audio_entry_offset(e);", "    c->offset = osk_audio_entry_offset(pak, e);", 1),
        ("        s->offset = osk_audio_entry_offset(e);", "        s->offset = osk_audio_entry_offset(pak, e);", 1),
        ("s->offset == osk_audio_entry_offset(e)", "s->offset == osk_audio_entry_offset(pak, e)", 1),
        ("    if (e->size > a->cfg.stream_threshold)\n        return OSK_OK;", "    if (pak->raw || e->size > a->cfg.stream_threshold)\n        return OSK_OK;", 1),
        ("p.category == OSK_SCAT_MUSIC || e->size > a->cfg.stream_threshold;", "p.category == OSK_SCAT_MUSIC || pak->raw || e->size > a->cfg.stream_threshold;", 1),
        ("            if (p.category == OSK_SCAT_MUSIC || e->size / 4u", "            if (p.category == OSK_SCAT_MUSIC || pak->raw || e->size / 4u", 1),
        ("static f32 clip_duration(u64 key, int allow_io)\n", "f32 kes_seconds(OskAudioPak *pak, const OskAudioEntry *e); /* kes_voices.inc.h */\nstatic f32 clip_duration(u64 key, int allow_io)\n", 1),
        ("        OskSoundHeader sh;\n        if (osk_file_read_at(&pak->file, osk_audio_entry_offset(e), &sh, sizeof sh) != (s64)sizeof sh)\n            return -1.0f;\n        a->dur_reads++;\n        sec = header_seconds(&sh, e->size);\n",
         "        OskSoundHeader sh;\n        if (!pak->raw && osk_file_read_at(&pak->file, osk_audio_entry_offset(pak, e), &sh, sizeof sh) != (s64)sizeof sh)\n            return -1.0f;\n        a->dur_reads++;\n"
         "        sec = pak->raw ? kes_seconds(pak, e) : header_seconds(&sh, e->size);\n", 1),
        ("    a->reverb_transition_sec = 2.0f; ", "    a->reverb_transition_sec = 0.5f; ", 1),
        ("powf(10.0f, -6.0f / 20.0f); /* fNonHighlightSpeechAtten", "powf(10.0f, -12.0f / 20.0f); /* fNonHighlightSpeechAtten", 1),
    ],
    "audio/soundscape.c": [("#define SS_DEFAULT_REVERB_TRANS 2.0f", "#define SS_DEFAULT_REVERB_TRANS 0.5f", 1),
        # (these two from the Skyrim.ini the game comes with)
        ("#define SS_MENU_FADE_IN 0.5f ", "#define SS_MENU_FADE_IN 1.0f ", 1), ("#define SS_MENU_FADE_OUT 0.5f ", "#define SS_MENU_FADE_OUT 3.0f ", 1)],
    "game/camera.c": [("tan_y * s->aspect", "tan_y * kes_aspect()", 1),
        ('void osk_camera_update(OskCamera *c, const OskPlayer *player, const OskCollisionWorld *w, f32 dt) {\n',
         '/* The eyes go down into the crouch and up again in 0.2 s (every SneakStart and SneakStop of the first-person graphs); they jumped. */\nstatic f32 kes_eye_height(const OskPlayer *p, int fresh, f32 dt) {\n    static f32 down;\n    const f32 to = p->sneaking ? 1.f : 0.f, step = dt / 0.2f;\n    down = fresh ? to : down < to ? gm_minf(to, down + step) : gm_maxf(to, down - step);\n    if (p->seat_eye[2] > 0.f) return p->seat_eye[2];\n    const f32 k = down * down * (3.f - 2.f * down);\n    return (p->settings->eye_height + (p->settings->sneak_eye_height - p->settings->eye_height) * k) * p->height_scale;\n}\nvoid osk_camera_update(OskCamera *c, const OskPlayer *player, const OskCollisionWorld *w, f32 dt) {\n', 1),
        ('    osk_player_render_pos(player, feet);\n    /* smooth the vertical jumps',
         '    osk_player_render_pos(player, feet);\n    const f32 kes_eyes = kes_eye_height(player, !c->has_smooth, dt);\n    /* smooth the vertical jumps', 1),
        ('c->smooth_z + osk_player_eye_height(player) };',
         'c->smooth_z + kes_eyes };', 1),
        # with a weapon out it goes behind him, higher and farther off (TESV.exe fOverShoulderCombatPosX 0, PosZ 20, AddY -100, fShoulderDollySpeed 3)
        ],
    "app/mover_shadows.c": [("wd = h * 960.f / 544.f", "wd = h * kes_aspect()", 1)],
    "fx/particles.c": [(RATIO, "kes_aspect()", 3)],
    "gfx/gxmcheck/gxc_programs.c": [("#define PROGRAMS 1024u", "#define PROGRAMS 2048u", 1)], # 1.3.0 has 1041
    "gfx/vita/gfx_program.c": [("static Registered s_reg[1024];", "static Registered s_reg[2048];", 1),
        # where no shadow falls, and so all night, snow on small rocks was drawn by a program that has none (cg2essl.py, snowy)
        ("""vs = "lit_snow_nosh_v"; fs = "lit_nosh_f";""", """vs = "lit_snow_nosh_v"; fs = "lit_snow_nosh_f";""", 1),
        ("""vs = "lit_snow_nosh_v"; fs = "lit_at_nosh_f";""", """vs = "lit_snow_nosh_v"; fs = "lit_snow_at_nosh_f";""", 1)],
    "gfx/vita/gfx_weather.c": [("(f32)GFX_W / (f32)GFX_H", "kes_aspect()", 1)],
    "env/env.c": [ # the place's glow (gxm_gles.c kes_bloom); dawn begins fSunAlphaTransTime before the climate says and dusk ends as much later, as the sun's own way
        # has it (eval_bodies). Measured in the original (SkyrimClear, Riverwood, 60 times as fast): 5:00 to 10:00 and 16:00 to 21:00, where it was 5:30 and 20:30
        ("static f32 ramp(f32 hour, f32 a, f32 b) { return b > a ? clamp01((hour - a) / (b - a)) : (hour >= b ? 1.0f : 0.0f); }\n",
         "static f32 ramp(f32 hour, f32 a, f32 b) { return b > a ? clamp01((hour - a) / (b - a)) : (hour >= b ? 1.0f : 0.0f); }\n"
         "#define SUN_ALPHA_TRANS 0.5f /* GMST fSunAlphaTransTime, hours */\n"
         "static OskEnvClimate sun_window(const OskEnvClimate *c) { OskEnvClimate w = *c; w.sunrise_begin -= SUN_ALPHA_TRANS, w.sunset_end += SUN_ALPHA_TRANS; return w; }\n", 1),
        ("void osk_env_tod_weights(const OskEnvClimate *c, f32 hour, f32 out[OSK_TOD_COUNT])\n{\n",
         "void osk_env_tod_weights(const OskEnvClimate *climate, f32 hour, f32 out[OSK_TOD_COUNT])\n{\n    const OskEnvClimate window = sun_window(climate), *c = &window;\n", 1),
        ("f32 osk_env_day_factor(const OskEnvClimate *c, f32 hour)\n{\n",
         "f32 osk_env_day_factor(const OskEnvClimate *climate, f32 hour)\n{\n    const OskEnvClimate window = sun_window(climate), *c = &window;\n", 1),
        ("#define SUN_ALPHA_TRANS 0.5f /* GMST fSunAlphaTransTime, hours */\nstatic void eval_bodies", "static void eval_bodies", 1),
        # 14_CDLower (27) covers all of the sky, and the original never shows it: in SkyrimStormRain and SkyrimOvercastRain the bright dome is seen through the
        # holes of 8 to 11, straight up and low over the ground (calculated from its own pictures: 128, 172, 220 for the darkest, the middle and the brightest;
        # measured 137, 175, 222; with this layer behind them 118, 149, 186, and in front, as it was, 76, 99, 187). Why it is left out there is not known.
        # And the others the other way round, 28 first: in the storm the dark ones over the horizon are behind the bright ones
        ("    for (u32 layer = 0; layer < 32; layer++) {\n        const OskEnvCloud *a = t < 1.0f ? layer_of(env, prev, layer) : NULL;\n",
         "    for (u32 layer = 0; layer < 32; layer++) {\n        if (layer == 27) continue;\n        const OskEnvCloud *a = t < 1.0f ? layer_of(env, prev, layer) : NULL;\n", 1),
        ("            if (p->layer < c->layer || (p->layer == c->layer && p->incoming <= c->incoming)) break;\n",
         "            if (p->layer > c->layer || (p->layer == c->layer && p->incoming <= c->incoming)) break;\n", 1),
        ("void osk_env_apply_frame_view(const OskEnvState *s, OskFrameView *v)\n{\n",
         "__attribute__((weak)) void kes_bloom_place(const float v[9]);\nvoid osk_env_apply_frame_view(const OskEnvState *s, OskFrameView *v)\n{\n"
         "    if (kes_bloom_place) kes_bloom_place((const float[9]){s->image.bloom_threshold, s->image.bloom_scale, s->image.receive_bloom_threshold, s->image.bloom_blur_radius, s->grade_tone,\n"
         "                                                                                 s->image.brightness, s->grade[0][3], s->grade[1][3], s->grade[2][3]});\n", 1),
    ],
    "gfx/vita/gfx_post.c": [
        ("    if ((cpu || gfx_mem_alloc(size, 256, GFX_POOL_CDRAM, mem) < 0) && gfx_mem_alloc(size, 256, GFX_POOL_MAIN, mem) < 0) return 0;\n",
         "    if ((cpu || gfx_mem_alloc(size, 256, GFX_POOL_CDRAM | KES_TEX, mem) < 0) && gfx_mem_alloc(size, 256, GFX_POOL_MAIN | KES_TEX, mem) < 0) return 0;\n", 1),
        ("void gfx_light_note(const OskFrameView *view) { /* the first view of a frame counts */\n    if (L.frame == g_gfx.frame) return;\n",
         "static f32 s_kes_grade[3][4];\nvoid kes_bloom_tell(void) { if (L.frame && L.frame == g_gfx.frame) kes_bloom((const f32(*)[4])s_kes_grade, g_gfx.overlay, g_gfx.fade, L.note.range); }\n"
         "void gfx_light_note(const OskFrameView *view) { /* the first view of a frame counts */\n    if (L.frame == g_gfx.frame) return;\n    memcpy(s_kes_grade, view->grade, sizeof s_kes_grade);\n", 1),
        ("h * (f32)GFX_H / (f32)GFX_W", "h / kes_aspect()", 1),
        # save screenshots (#216): GL textures have width rw (no stride padding), and live in GL FBOs rather than CPU RAM
        ("    if (!smaller(P.rt, &P.surf, POST_W, POST_H, &t, (f32)g_gfx.rw / (f32)g_gfx.disp_stride[g_gfx.back], idx) ||\n",
         "    if (!smaller(P.rt, &P.surf, POST_W, POST_H, &t, 1.0f, idx) ||\n", 1),
        ("        u32 row[OSK_SAVE_PICTURE_W];\n"
         "        u16 *to = V.px;\n"
         "        for (u32 y = 0; y < OSK_SAVE_PICTURE_H; y++) {\n"
         "            memcpy(row, (const u32 *)V.mem.ptr + y * OSK_SAVE_PICTURE_W, sizeof row); /* (uncached memory: copied out in long reads) */\n"
         "            for (u32 x = 0; x < OSK_SAVE_PICTURE_W; x++) *to++ = (u16)((row[x] & 0xF8u) << 8 | (row[x] >> 5 & 0x7E0u) | (row[x] >> 19 & 0x1Fu));\n"
         "        }\n",
         "        static u32 kes_rgba[OSK_SAVE_PICTURE_W * OSK_SAVE_PICTURE_H];\n"
         "        if (kes_read_image(V.mem.ptr, OSK_SAVE_PICTURE_W, OSK_SAVE_PICTURE_H, kes_rgba)) {\n"
         "            u16 *to = V.px;\n"
         "            for (u32 i = 0; i < OSK_SAVE_PICTURE_W * OSK_SAVE_PICTURE_H; i++) {\n"
         "                const u32 p = kes_rgba[i];\n"
         "                *to++ = (u16)((p & 0xF8u) << 8 | (p >> 5 & 0x7E0u) | (p >> 19 & 0x1Fu));\n"
         "            }\n"
         "        }\n", 1),
    ],
    "swf/swf_lib.c": [ # what a menu sees of its stage
        ("    Val ra[4] = {V_num(0), V_num(0), V_num(w), V_num(h)}, sa[4]",
         "    double seen[4];\n    kes_ui_rect(w, h, seen);\n    Val ra[4] = {V_num(seen[0]), V_num(seen[1]), V_num(seen[2]), V_num(seen[3])}, sa[4]", 1),
    ],
    "swf/swf_text.c": [ # letters as large as they are on the screen, each beginning where a pixel does
        (">= want * 0.94f)", ">= want * kes_ui_dense() * 0.94f)", 1),
        ("osk_letters_get(gp->gi, gp->size, want, &lp)", "osk_letters_get(gp->gi, gp->size, want * kes_ui_dense(), &lp)", 1),
        ("py = floorf(m[3] * by + m[5] + 0.5f), kx = k * sx, ky = k * sy;\n", "py = m[3] * by + m[5], kx = k * sx, ky = k * sy;\n            const float fine = kes_ui_dense();\n            kes_ui_snap(NULL, &py);\n", 1),
        ("if (fabsf(kx - 1.f) < 0.04f && fabsf(ky - 1.f) < 0.04f) kx = ky = 1.f, px = floorf(px * 4.f + 0.5f) * 0.25f;",
         "if (fabsf(kx * fine - 1.f) < 0.04f && fabsf(ky * fine - 1.f) < 0.04f) kx = ky = 1.f / fine, kes_ui_snap(&px, NULL);", 1),
    ],
    "app/vita/main_vita.c": [
        # which menus soften it: looked up in the original. The one with the four ways does, the journal and Favorites do not; a hint leaves it as it is
        ("static int s_backdrop; /* 0 no menu", "static int s_kes_soft;\nstatic int s_backdrop; /* 0 no menu", 1),
        ("    if (!menu) s_backdrop = 0, osk_gfx_backdrop_arm(0);\n", "    if (!menu) s_backdrop = 0, s_kes_soft = 0, osk_gfx_backdrop_arm(0);\n", 1),
        ("    case OSK_UI_TWEEN: case OSK_UI_FAVORITES: case OSK_UI_TUTORIAL: return 0;\n    default: return 1;\n",
         "    case OSK_UI_FAVORITES: return s_kes_soft = 0;\n    case OSK_UI_TUTORIAL: return s_kes_soft;\n    default: return s_kes_soft = 1;\n", 1),
        ("    else if (s_backdrop == 1) s_backdrop = osk_gfx_backdrop_grab(v->z_near, v->z_far) == 0 ? 2 : -1;\n",
         "    else if (s_backdrop == 1) {\n"
         "        const int kes = osk_gfx_backdrop_grab(v->z_near, v->z_far);\n"
         "        if (kes == 1) osk_gfx_backdrop_arm(1), osk_gfx_save_picture_want();\n"
         "        else s_backdrop = kes == 0 ? 2 : -1;\n"
         "    }\n", 1),
        # the film before the title: the player's own file as it is (kes_film.c), which takes no memory from the renderer
        ('"%sintro.mp4"', '"%sintro.bik"', 1),
        ("    gc.boot_cdram_bytes = film;\n", "", 1),
        ("osk_gfx_boot_over(osk_boot_film_free)", "osk_boot_film_free()", 2),
        # several routes in one go (bench/): each one's pictures by its number, or the last one's are all that is left
        ("                snprintf(shot, sizeof shot, \"ux0:data/opensk/shot_%05u.bmp\", 50000u + (unsigned)rf);\n",
         "                static int kes_route, kes_last = -1;\n                if (rf <= kes_last) kes_route++;\n                kes_last = rf;\n"
         "                snprintf(shot, sizeof shot, \"ux0:data/opensk/shot_%d_%05d.bmp\", kes_route + 1, rf);\n", 1),
        # tell kes_place() which HUD quad index is being drawn so every HUD group moves as a unit
        ("                for (u32 i = 0; i < gh->quad_count; i++) hud_quad(&gh->quads[i], s_hud_img, 0, 4); /* T-HUD baked art + Skyrim-font glyphs */\n",
         "                for (u32 i = 0; i < gh->quad_count; i++) kes_hud_quad((int)i), hud_quad(&gh->quads[i], s_hud_img, 0, 4); /* T-HUD baked art + Skyrim-font glyphs */\n                kes_hud_quad(-1);\n", 1),
        # at the highest levels the world fills the 96 MB, and a menu's pictures found no room: more where the handheld has it (kes_quality.c)
        ("    gc.main_gpu_bytes = 96u << 20;", "    gc.main_gpu_bytes = kes_quality_pool() << 20;", 1),
        # the launcher's quality.txt says only how large the screen is: the setting Graphics Mode decides the rest
        # (and that is the slider Graphics Quality now, kes_quality.c)
        ('            s_q_own = qf || df;\n',
         '            s_q_own = (qf && !kes_only_size(qt)) || df;\n            if (!s_q_own) kes_quality(&Q);\n', 1),
        ('    osk_quality_preset(&q, osk_quality_mode(st->mode));\n    osk_quality_mountains(&q, st->fine_mountains);\n',
         '    kes_quality_key(st->mode);\n    osk_quality_preset(&q, OSK_QUALITY_M3);\n    osk_quality_mountains(&q, st->fine_mountains);\n    kes_quality(&q);\n    q.render_w = Q.render_w, q.render_h = Q.render_h;\n', 1),
        # the frame counter: as large as the menus' text
        ('"$EverywhereMediumFont", 16.5f, 830.f + (f32)at[i][0], 6.f + (f32)at[i][1], 120.f, 1,',
         '"$EverywhereMediumFont", 16.5f * kes_ui_size(), 950.f - 120.f * kes_ui_size() + (f32)at[i][0] * kes_ui_size(), 6.f + (f32)at[i][1] * kes_ui_size(), 120.f * kes_ui_size(), 1,', 1),
        # the character creator (kes_creator.c)
        ("static void rm_draw(void) {\n", "static void rm_draw(void) {\n    kes_ui_as_is(kes_creator());\n", 1),
        ("    for (u32 i = 0; i < s_rm_list.quad_count; i++) hud_quad(&s_rm_list.quads[i], s_rm_img, 4, 2);\n", "    for (u32 i = 0; i < s_rm_list.quad_count; i++) hud_quad(&s_rm_list.quads[i], s_rm_img, 4, 2);\n    kes_ui_as_is(0);\n", 1),
        # pictures of twice as many pixels as they say (tools/patch_oskc.py)
        ("        s_rm_img[i] = osk_gfx_ui_image(buf + im[i].data_off, im[i].width, im[i].height, im[i].format == OSK_HUD_IMG_A8,\n                                       im[i].filter);\n",
         "        const int kes_fine = im[i].data_size >= (im[i].format == OSK_HUD_IMG_A8 ? 4u : 16u) * im[i].width * im[i].height;\n"
         "        s_rm_img[i] = osk_gfx_ui_image(buf + im[i].data_off, (u32)im[i].width << kes_fine, (u32)im[i].height << kes_fine, im[i].format == OSK_HUD_IMG_A8,\n"
         "                                       im[i].filter || kes_fine);\n", 1),
        ("        s_hud_img[i] = osk_gfx_ui_image(buf + im[i].data_off, im[i].width, im[i].height, im[i].format == OSK_HUD_IMG_A8,\n",
         "        const int kes_fine = im[i].data_size >= (im[i].format == OSK_HUD_IMG_A8 ? 4u : 16u) * im[i].width * im[i].height;\n"
         "        s_hud_img[i] = osk_gfx_ui_image(buf + im[i].data_off, (u32)im[i].width << kes_fine, (u32)im[i].height << kes_fine, im[i].format == OSK_HUD_IMG_A8,\n", 1),
        ("    RM.art = 1;\n", "    kes_forget(buf + im[0].data_off, n - im[0].data_off);\n    RM.art = 1;\n", 1),
        ("    OSK_LOGI(\"hud: baked HUD ", "    kes_forget(buf + im[0].data_off, n - im[0].data_off);\n    OSK_LOGI(\"hud: baked HUD ", 1),
    ],
    "swf/swf_clip.c": [ # the inventory has the triggers' picture twice, and the later one lacks their frames
        ("    for (u32 i = p->h[7]; i-- > 0;) /* the main movie's own exports come last */\n",
         "    for (u32 i = 0; i < p->h[7] && !strcmp(name, \"360_LTRT\"); i++)\n        if (!strcmp((const char *)PAK(p, e[i * 2]), name)) return e[i * 2 + 1];\n"
         "    for (u32 i = p->h[7]; i-- > 0;) /* the main movie's own exports come last */\n", 1),
    ],
    "ui/ui_swf.c": [
        ("    W.p = swf_open(M.pak, M.size, request, NULL);\n    if (!W.p) return -1;\n    W.menu->open();\n",
         "    kes_ui_movie(k_menus[M.cur].file);\n    W.p = swf_open(M.pak, M.size, request, NULL);\n"
         "    if (!W.p) return kes_ui_movie(NULL), -1;\n    W.menu->open();\n    kes_ui_fit(W.p, k_menus[M.cur].file);\n    kes_ui_movie(NULL);\n", 1),
        ("    if (W.p && W.menu->draw) W.menu->draw();\n", "    if (W.p) kes_ui_movie(k_menus[M.cur].file);\n    if (W.p && W.menu->draw) W.menu->draw();\n", 1),
        ("    snprintf(out, n, \"%s, %d:%02d %s, %u%s%s%s, 4E %u\",", # the line below has room for less where it is large
         "    if (kes_ui_wide() < 900.f) {\n        snprintf(out, n, \"%d:%02d %s, %u%s%s%s\", h % 12 ? h % 12 : 12, mi, ui_say(h < 12 ? \"AM\" : \"PM\"), (unsigned)d, ui_say(suf), ui_say(\" of \"), ui_say(mo[m]));\n"
         "        return;\n    }\n    snprintf(out, n, \"%s, %d:%02d %s, %u%s%s%s, 4E %u\",", 1),
        ("void swfm_call(const char *path, int argc, const SwfVal *argv) { swf_call", # which pictures of buttons it shows
         "void swfm_call(const char *path, int argc, const SwfVal *argv) {\n    const size_t n = strlen(path);\n    SwfVal xbox[2];\n"
         "    if (argc == 2 && kes_xbox() && n >= 11 && !strcmp(path + n - 11, \"SetPlatform\")) xbox[0] = swf_num(2), xbox[1] = argv[1], argv = xbox;\n    swf_call", 1),
        ("    if (W.p) swf_draw(W.p, emit, NULL);\n", "    if (W.p) kes_ui_movie(k_menus[M.cur].file), kes_ui_step(W.p, k_menus[M.cur].file), swf_draw(W.p, emit, NULL), kes_ui_movie(NULL);\n", 2),
    ],
    "ui/ui_swf_talk.c": [ # the engine's larger text stops at the edges that are left
        ("#define LIST_MAX_WIDTH 555.f\n", "#define LIST_MAX_WIDTH fminf(555.f, (0.5f * kes_ui_wide() - 159.f + KES_TALK_X) / 0.8f)\n", 1),
        ("#define LIST_BOTTOM 440.f\n", "#define LIST_BOTTOM (440.f - (kes_ui_cut() - KES_TALK_Y) / 0.8f)\n", 1),
        ("#define SUB_MAX_WIDTH 1180.f\n", "#define SUB_MAX_WIDTH fminf(1180.f, kes_ui_wide() - 40.f)\n", 1),
        ("#define SUB_BOTTOM 355.f\n", "#define SUB_BOTTOM (355.f - kes_ui_cut() + KES_TALK_Y)\n", 1),
        ("#define SUB_MAX_HEIGHT 190.f ", "#define SUB_MAX_HEIGHT (190.f - kes_ui_cut() + 1.15f * KES_TALK_Y) ", 1),
        ("    return scale <= 1.f ? w : fminf(w * scale, fmaxf(w, LIST_MAX_WIDTH));\n", "    return fminf(w * fmaxf(scale, 1.f), LIST_MAX_WIDTH);\n", 1),
        ("    const f32 w = scale <= 1.f ? b->w : fminf(b->w * scale, fmaxf(b->w, SUB_MAX_WIDTH));\n", "    const f32 w = fminf(b->w * fmaxf(scale, 1.f), SUB_MAX_WIDTH);\n", 1),
        ("    swfm_setn(f, \"_x\", b->x + (b->w - w) * 0.5f);\n    swfm_setn(f, \"_y\", fminf(", "    swfm_setn(f, \"_x\", b->x + (b->w - w) * 0.5f + KES_TALK_X);\n    swfm_setn(f, \"_y\", fminf(", 1),
    ],
    "ui/ui_swf_menus.c": [
        ('"[Select] "', 'kes_xbox() ? "[Back] " : "[Select] "', 1),
        ("(ui_inv_container_owned() || V.pickpocket)", "(kes_inv_steals(s->form) || V.pickpocket)", 1), # (ui/ui_inventory.c)
        ('        swfm_setb(e, "bestInClass"', '        extern int kes_inv_steals(u32 form);\n        swfm_setb(e, "bestInClass"', 1),
        ("    char fx[400];\n", "    char fx[2000];\n", 1), # what an item does: four effects did not fit, the last figure was missing
    ],
    # who finds a body says something about it (kes_say.inc.h)
    "quest/quest_scene.c": [
        # A scene whose actor is dead or in a fight is over as soon as it begins; the bards' script then begins
        # the next song at once, which made fifteen songs begin and end every second beside a dead bard.
        ("    if (upset == 2) {\n",
         "    if (upset == 2) {\n        if (r->phase <= 0 && (r->phase_time += dt) < 2.f) return; /* [ASSUMED] two seconds each, not a frame */\n", 1),
    ],
    "quest/quest_live.c": [
        ("static void look_for_bodies(OskQuestSys *qs) {\n", "void (*kes_on_body)(u32 finder, u32 body);\nstatic void look_for_bodies(OskQuestSys *qs) {\n", 1),
        ("        osk_quest_story_dead_body(qs, finder, body.ref);\n", "        osk_quest_story_dead_body(qs, finder, body.ref);\n        if (kes_on_body) kes_on_body(finder, body.ref);\n", 1),
    ],
    # what the player walked into, once it moves (kes_say.inc.h)
    "app/arrows.c": [ # an arrow in a sign swings with it (kes_hang.inc.h)
        ("void osk_arrows_update(const OskArrowWorld *w, f32 dt, OskArrowHitFn fn, void *user) {\n", "#include \"kes_hang.h\"\nvoid osk_arrows_update(const OskArrowWorld *w, f32 dt, OskArrowHitFn fn, void *user) {\n", 1),
        ("        if (a->st == 2) continue;", "        if (a->st == 2 && a->stuck_actor_ref) kes_hang_carries(a->stuck_actor_ref, (u32)a->limb, a->stuck_offset, a->stuck_dir, a->pos, a->dir);\n        if (a->st == 2) continue;", 1),
        ("            a->st = 2;\n            a->stuck_actor_ref = 0;\n", "            a->st = 2;\n            u32 part = 0;\n            a->stuck_actor_ref = kes_hang_holds(a->pos, a->dir, rh.owner, &part, a->stuck_offset, a->stuck_dir);\n            a->limb = part;\n", 1),
    ],
    "world/world_prop_anim.c": [ # a sequence whose parts are where kes_hang.inc.h has them; what one bumps into is there, too
        ("osk_prop_anim_sample(p->clip, ", "kes_prop_sample(p, ", 6),
        ("} Prop;\n", """} Prop;
#include "kes_hang.h"
static int kes_prop_sample(const Prop *p, const OskPropTrack *t, f32 at, f32 m[12]) {
    return t->flags >> 8 ? kes_hang_sample(p->form, (t->flags >> 8) - 1u, m) : osk_prop_anim_sample(p->clip, t, at, m);
}
""", 1),
        ("    if (!H.has_col || !H.col.place) return;\n", "    u32 kes_n;\n    const OskPropTrack *kes_t = prop_tracks(p, &kes_n);\n    if (!H.has_col || !H.col.place || (kes_n && kes_t[0].flags >> 8)) return;\n", 1),
    ],
    "app/app_physics.c": [
        # what hangs on hinges is solid, and swings (kes_hang.inc.h)
        ("static u32 s_impacts;\n", "static u32 s_impacts;\n#include \"kes_hang.inc.h\"\n", 1),
        ("return M.ok && M.nnear > 0; }\n", "return M.ok && (M.nnear > 0 || HG.near > 0); }\n", 1),
        ("    osk_phys_clear();\n    osk_phys_set_table(NULL, 0);\n", "    hang_close();\n    osk_phys_clear();\n    osk_phys_set_table(NULL, 0);\n", 1),
        ("    osk_phys_clear();\n    M.nmv = 0;\n", "    hang_clear();\n    osk_phys_clear();\n    M.nmv = 0;\n", 1),
        ("    if (!M.ok || !c) return;\n", "    if (!M.ok || !c) return;\n    hang_cell(event, c);\n", 1),
        ("    const u64 t1 = osk_time_us();\n    osk_phys_step(", "    hang_frame(dt, player_pos);\n    const u64 t1 = osk_time_us();\n    osk_phys_step(", 1),
        ("    if (!M.ok || force <= 0.f) return 0;\n    u32 hit = 0;\n", "    if (!M.ok || force <= 0.f) return 0;\n    u32 hit = hang_all(hang_blast_to, &(const HangBlast){c, radius, force});\n", 1),
        ("    if (!M.ok || to_d <= from_d || force <= 0.f) return 0;\n    u32 hit = 0;\n",
         "    if (!M.ok || to_d <= from_d || force <= 0.f) return 0;\n    u32 hit = hang_all(hang_wave_to, &(const HangWave){origin, dir, from_d, to_d, half, force});\n", 1),
        ("    const s32 i = force > 0.f ? loose_at(at, reach) : -1;\n", "    if (M.ok && hang_blow(at, dir, force, whole ? reach * 0.5f : reach, whole)) return 1;\n    const s32 i = force > 0.f ? loose_at(at, reach) : -1;\n", 1),
        ("    const s32 best = loose_at(at, reach);\n    if (best < 0) return 0;\n", "    if (M.ok) hang_hit(at, vel, reach);\n    const s32 best = loose_at(at, reach);\n    if (best < 0) return 0;\n", 1),
        ("                if (touched(k, ch)) body_of(M.near[i], 0);\n", "                if (touched(k, ch)) {\n                    body_of(M.near[i], 0);\n                    if (j == 0) s_kes_walked = M.near[i] + 1u;\n                }\n", 1),
        ('void app_phys_char(const f32 feet[3], f32 radius, f32 height, const f32 vel[3], u32 who) {\n', 'static u32 s_kes_walked;\nvoid app_phys_char(const f32 feet[3], f32 radius, f32 height, const f32 vel[3], u32 who) {\n', 1),
        (END, """int kes_knocked(void);
int kes_knocked(void) {
    const Cand *k = s_kes_walked && s_kes_walked <= M.ncand ? &M.cand[s_kes_walked - 1u] : NULL;
    if (!k || k->moved < 0 || !M.mv[k->moved].body) return s_kes_walked = 0, 0;
    if (!osk_phys_awake(M.mv[k->moved].body)) return 0;
    return s_kes_walked = 0, 1;
}
""", 1),
    ],
    # a friend's small things are free, whatever they lie in (kes_say.inc.h)
    "ui/ui_inventory.c": [
        ("static s32 move_stack(OskInventory *src, u32 idx, OskInventory *dst, int to_player, s32 count) {\n",
         "int kes_free_in(u32 container, u32 form);\nint kes_inv_steals(u32 form);\nint kes_inv_steals(u32 form) { return I.owned && !kes_free_in(I.ref, form); }\n"
         "static s32 move_stack(OskInventory *src, u32 idx, OskInventory *dst, int to_player, s32 count) {\n", 1),
        ("    u16 add = (u16)((to_player && I.owned) ? OSK_INVF_STOLEN : 0);\n", "    const int steals = to_player && kes_inv_steals(s.form);\n    u16 add = (u16)(steals ? OSK_INVF_STOLEN : 0);\n", 1),
        ("    if (to_player && I.lis.acquired) I.lis.acquired(I.lis.user, s.form, n, I.ref, I.owned);\n", "    if (to_player && I.lis.acquired) I.lis.acquired(I.lis.user, s.form, n, I.ref, steals);\n", 1),
    ],
    "dialogue/dialogue.c": [ # the game sends this event when two of its people meet, never for the player, who became one of them and said "Stupid dog." to Stump
        ("    OskStoryEvent ev = {OSK_FOURCC('A', 'D', 'I', 'A'), PLAYER_REF, actor, osk_quest_player_location(D.qs), 0, 0, 0, 0};\n"
         "    osk_quest_story_event(D.qs, &ev);\n", "", 2),
        # and who is spoken to stops what he was saying: his greeting went on under his answer, in two voices of his at once
        ('    memset(&D.view, 0, sizeof D.view);\n    D.view.emotion = -1;\n    D.speaker = actor;\n', '    if (speech_of(actor)) speech_cut(speech_of(actor)); /* his greeting went on under his answer */\n    memset(&D.view, 0, sizeof D.view);\n    D.view.emotion = -1;\n    D.speaker = actor;\n', 2),
        # the reactions the game has lines for (kes_say.inc.h): the engine knew four of them by names that are not in the game
        ("                                OSK_FOURCC('L', 'W', 'B', 'S')};\n", '                                OSK_FOURCC(\'L\', \'W\', \'B\', \'S\'),\n#define KES4(a) (u32)(a)[0] | (u32)(a)[1] << 8 | (u32)(a)[2] << 16 | (u32)(a)[3] << 24\n                                KES4("ACAC"), KES4("STEA"), KES4("STFN"), KES4("ASNC"), KES4("MUNC"), KES4("PICC"), KES4("PICN"), KES4("PICT"), KES4("TRAN"), KES4("TITG"),\n                                KES4("OBCO"), KES4("PCSH"), KES4("SWMW"), KES4("FIWE"), KES4("PIRN"), KES4("ZKEY"), KES4("KNOO"), KES4("STOF"), KES4("LOOB"), KES4("PURS"),\n                                KES4("WTCR"), KES4("NOTI"), KES4("DFDA")};\n', 1),
        ("    struct { u32 speaker, sub; u8 now; } ask[8];\n", "    struct { u32 speaker, sub; u8 now; u32 on; } ask[8]; /* on: whom it is about, 0 the player */\n", 1),
        ("static int said_lately(u32 info, f32 within);\nstatic f32 game_hour(void);\n", """static int kes_info_ok(u32 info_form, const OskRecInfo *in, u32 quest, u32 speaker, u32 on) {
    if (!on) return info_ok(info_form, in, quest, speaker);
    if ((in->flags & OSK_INFO_F_SAY_ONCE) && osk_quest_info_said(D.qs, info_form)) return 0;
    OskCondCtx ctx = {quest, speaker, on, NULL, speaker, 1, 0, NULL};
    return osk_quest_cond_eval(D.qs, in->cond, &ctx);
}
static int said_lately(u32 info, f32 within);
static f32 game_hour(void);
""", 1),
        ("(f32)in->reset_hours)) && info_ok(f, in, d->quest, speaker)) {\n                D.look.cand", "(f32)in->reset_hours)) && kes_info_ok(f, in, d->quest, speaker, D.ask[0].on)) {\n                D.look.cand", 1),
        ('            if (!now || (i == 0 && speaker != PLAYER_REF)) return 0;\n            if (i == 0) D.look.on = 0;\n            D.ask[i].sub = subtype, D.ask[i].now = 1;\n', '            if (!now) return 0;\n            if (i == 0 && D.look.on && speaker != PLAYER_REF) continue; /* (a line is being looked for already: this one after it) */\n            if (i == 0) D.look.on = 0;\n            D.ask[i].sub = subtype, D.ask[i].now = 1, D.ask[i].on = s_kes_on;\n', 1),
        ('D.ask[at].now = (u8)now;\n', 'D.ask[at].now = (u8)now, D.ask[at].on = s_kes_on;\n', 1),
        ("int osk_dialogue_bark(u32 speaker, u32 subtype, int now) {\n", "static u32 s_kes_on;\nint osk_dialogue_bark(u32 speaker, u32 subtype, int now) {\n", 1),
        ("static void bark_done(void) {\n", """int kes_bark_on(u32 speaker, u32 subtype, int now, u32 on);
int kes_bark_on(u32 speaker, u32 subtype, int now, u32 on) { /* what it says is about somebody else than the player */
    s_kes_on = on;
    const int asked = osk_dialogue_bark(speaker, subtype, now);
    return s_kes_on = 0, asked;
}
static void bark_done(void) {
""", 1),
    ],
    "ui/ui_swf_magic.c": [("    char fx[700];\n", "    char fx[2000];\n", 1)],
    "ui/ui_craft_magic.c": [("    char fx[400] = \"\", name", "    char fx[2000] = \"\", name", 1), ("    char found[900], fx", "    char found[2000], fx", 1)],
    "ui/racemenu.c": [
        # as large as the other menus (kes_creator.c)
        ("    icon_before(m, o, \"btn_PS3_LB\", \"text_rm_hint_l\");\n", "    const u32 kes_hints = o->quad_count;\n    icon_before(m, o, \"btn_PS3_LB\", \"text_rm_hint_l\");\n", 1),
        ("    icon_before(m, o, \"btn_PS3_RB\", \"text_rm_hint_r\");\n", "    icon_before(m, o, \"btn_PS3_RB\", \"text_rm_hint_r\");\n    kes_creator_tabs(o, kes_hints);\n", 1),
        ("    spr(m, o, \"rm_narrow_bg\", 1.f);\n", "    u32 kes_from = o->quad_count;\n    spr(m, o, \"rm_narrow_bg\", 1.f);\n", 1),
        ("        osk_hud_view_anchor(&m->v, o, tn, 0, 1.f, 0, osk_cg_str(osk_cg_race((u32)r)->name));\n",
         "        const OskHudSprite *kes_at = osk_hud_view_sprite(&m->v, tn);\n        if (kes_at && !kes_creator_row(kes_at->y, kes_at->aux[1])) continue;\n"
         "        osk_hud_view_anchor(&m->v, o, tn, 0, 1.f, 0, osk_cg_str(osk_cg_race((u32)r)->name));\n", 1),
        ("    if (r) osk_hud_view_anchor(&m->v, o, \"text_rm_desc\", 0, 1.f, 1, osk_cg_str(r->desc));\n",
         "    kes_creator_list(o, kes_from);\n    kes_from = o->quad_count;\n    if (r && kes_creator()) spr(m, o, \"rm_bottom_bar\", 1.f);\n"
         "    if (r) osk_hud_view_anchor(&m->v, o, \"text_rm_desc\", 0, 1.f, 1, osk_cg_str(r->desc));\n    kes_creator_about(o, kes_from);\n", 1),
        ("    spr(m, o, \"rm_wide_bg\", 1.f);\n", "    const u32 kes_from = o->quad_count;\n    spr(m, o, \"rm_wide_bg\", 1.f);\n", 1),
        ("        if (a <= 0.01f) continue;\n        spr(m, o, sn, a);\n", "        if (a <= 0.01f || (slot && !kes_creator_row(slot->y, slot->h))) continue;\n        spr(m, o, sn, a);\n", 1),
        ("                                   alpha_rgba(a));\n        }\n    }\n}\n", "                                   alpha_rgba(a));\n        }\n    }\n    kes_creator_list(o, kes_from);\n}\n", 1),
        ("    spr(m, o, \"rm_bottom_bar\", 1.f);\n", "    u32 kes_from = o->quad_count;\n    spr(m, o, \"rm_bottom_bar\", 1.f);\n    kes_creator_foot(o, kes_from, 0);\n    kes_from = o->quad_count;\n", 1),
        ("    osk_hud_view_anchor(&m->v, o, \"text_rm_cap_name\",", "    kes_creator_foot(o, kes_from, 1);\n    kes_from = o->quad_count;\n    osk_hud_view_anchor(&m->v, o, \"text_rm_cap_name\",", 1),
        ("    if (r) osk_hud_view_anchor(&m->v, o, \"text_rm_race\", 0, 1.f, 0, osk_cg_str(r->name));\n",
         "    if (r) osk_hud_view_anchor(&m->v, o, \"text_rm_race\", 0, 1.f, 0, osk_cg_str(r->name));\n    kes_creator_foot(o, kes_from, 2);\n", 1),
        ("    if (m->state == OSK_RM_CONFIRM) layout_confirm(m, o);\n    if (m->state == OSK_RM_NAME) layout_name(m, o);\n",
         "    const u32 kes_from = o->quad_count, kes_rects = o->rect_count;\n    if (m->state == OSK_RM_CONFIRM) layout_confirm(m, o);\n    if (m->state == OSK_RM_NAME) layout_name(m, o);\n"
         "    kes_creator_box(o, kes_from, kes_rects);\n", 1),
        ("static void icon_before(", "#define kes_find(name) osk_hud_view_sprite(&m->v, name)\nstatic void icon_before(", 1),
        ('"btn_PS3_LB"', 'KES_PICS(kes_find, "LT", "LB")', 1), ('"btn_PS3_RB"', 'KES_PICS(kes_find, "RT", "RB")', 1),
        ('"btn_PS3_X"', 'KES_PIC(kes_find, "X")', 1), ('"btn_PS3_B"', 'KES_PIC(kes_find, "B")', 1),
    ],
    "inventory/world_items.c": [
        # prefer the exact collision mesh under the crosshair and tighten oversized fallback spheres / wall bleed-through
        ("int osk_witems_pick(const f32 eye[3], const f32 dir[3], f32 reach, f32 occluder, OskWorldItemTarget *out) {\n",
         "static u32 s_kes_hit_ref;\nvoid kes_witems_hit(u32 ref) { s_kes_hit_ref = ref; }\n"
         "int osk_witems_pick(const f32 eye[3], const f32 dir[3], f32 reach, f32 occluder, OskWorldItemTarget *out) {\n", 1),
        ("        f32 r = e->sphere[3];\n        if (r < 14.f) r = 14.f;\n        if (r > 64.f) r = 64.f;\n",
         "        const int exact = s_kes_hit_ref && e->ref == s_kes_hit_ref;\n"
         "        f32 r = e->sphere[3];\n        if (r < 10.f) r = 10.f;\n        if (r > (exact ? 64.f : 36.f)) r = exact ? 64.f : 36.f;\n", 1),
        ("        f32 slack = r * 1.5f > 40.f ? r * 1.5f : 40.f;\n",
         "        f32 slack = exact ? (r * 1.5f > 40.f ? r * 1.5f : 40.f) : (r < 24.f ? r : 24.f);\n", 1),
        ("        f32 score = t + miss * 24.f; /* prefer what the crosshair is on */\n",
         "        f32 score = exact ? t - 200.f : t + miss * 24.f; /* exact mesh hit wins, else nearest to crosshair */\n", 1),
    ],
    "hud/hud_art.c": [
        # per-quad HUD band tags so no element (subtitles, enemy bar+name, quest notes, location, arrows, markers) ever splits across y=150/400
        ("void hud_art_build(OskHud *h, const OskHudInput *in, OskHudList *o, const f32 bar_alpha[3]) {\n",
         "void hud_art_build(OskHud *h, const OskHudInput *in, OskHudList *o, const f32 bar_alpha[3]) {\n    kes_hud_begin();\n", 1),
        ("    grow(o, i0, cx, bottom, k);\n    return (int)n;\n",
         "    grow(o, i0, cx, bottom, k);\n    kes_hud_band(i0, o->quad_count, KES_BAND_BOT);\n    return (int)n;\n", 1),
        ("    spr_full(o, sprite(\"shout_warning\"), flash_alpha(&h->flash_f[2], kShoutWarning, 26, fr));\n    grow(o, g0, top_x, top_y, hs);\n",
         "    spr_full(o, sprite(\"shout_warning\"), flash_alpha(&h->flash_f[2], kShoutWarning, 26, fr));\n    grow(o, g0, top_x, top_y, hs);\n    kes_hud_band(g0, o->quad_count, KES_BAND_TOP);\n", 1),
        ("    grow(o, g0, top_x, top_y, hs);\n    /* ---- floating quest markers: the tip over the target */\n",
         "    grow(o, g0, top_x, top_y, hs);\n    kes_hud_band(g0, o->quad_count, KES_BAND_TOP);\n    g0 = o->quad_count;\n    /* ---- floating quest markers: the tip over the target */\n", 1),
        ("        spr(o, fm, f->x - fm->x - fm->w * 0.5f, f->y - fm->y - fm->h, 0, fm->w, f->alpha);\n    }\n    g0 = o->quad_count;\n",
         "        spr(o, fm, f->x - fm->x - fm->w * 0.5f, f->y - fm->y - fm->h, 0, fm->w, f->alpha);\n    }\n    kes_hud_band(g0, o->quad_count, KES_BAND_SCREEN);\n    g0 = o->quad_count;\n", 1),
        ("    if (in->crosshair && !in->dead) spr_full(o, sprite(in->back || (in->prompt && in->prompt[0] == '~') ? \"crosshair_target\" : \"crosshair\"), 1.f);\n    grow(o, g0, mid_x, mid_y, hs);\n",
         "    if (in->crosshair && !in->dead) spr_full(o, sprite(in->back || (in->prompt && in->prompt[0] == '~') ? \"crosshair_target\" : \"crosshair\"), 1.f);\n    grow(o, g0, mid_x, mid_y, hs);\n    kes_hud_band(g0, o->quad_count, KES_BAND_MID);\n", 1),
        ("        if (ai) grow(o, g0, ai->x + ai->w, ai->y + ai->h, hs);\n",
         "        if (ai) grow(o, g0, ai->x + ai->w, ai->y + ai->h, hs);\n        kes_hud_band(g0, o->quad_count, KES_BAND_BOT);\n", 1),
        ("    grow(o, g0, mid_x, mid_y, hs);\n    /* ---- quest updates / skill increases (centre top) */\n    g0 = o->quad_count;\n    quest_notes(h, in->dt, o);\n    grow(o, g0, top_x, top_y, hs);\n",
         "    grow(o, g0, mid_x, mid_y, hs);\n    kes_hud_band(g0, o->quad_count, KES_BAND_MID);\n    /* ---- quest updates / skill increases (centre top) */\n    g0 = o->quad_count;\n    quest_notes(h, in->dt, o);\n    grow(o, g0, top_x, top_y, hs);\n    kes_hud_band(g0, o->quad_count, KES_BAND_TOP);\n", 1),
        ("        text_box(o, MEDIUM, 22.f, OSK_HUD_W * 0.08f, OSK_HUD_H * 0.46f, OSK_HUD_W * 0.42f, 0, (a << 24) | 0x00FFFFFFu, in->help);\n",
         "        g0 = o->quad_count;\n        text_box(o, MEDIUM, 22.f, OSK_HUD_W * 0.08f, OSK_HUD_H * 0.46f, OSK_HUD_W * 0.42f, 0, (a << 24) | 0x00FFFFFFu, in->help);\n        kes_hud_band(g0, o->quad_count, KES_BAND_MID);\n", 1),
        ("    if (in->dead) text_box(o, MEDIUM, 24.f, 0.f, OSK_HUD_H / 2 - 20, OSK_HUD_W, 2, 0xFFFFFFFFu, \"You Died\");\n",
         "    if (in->dead) { g0 = o->quad_count; text_box(o, MEDIUM, 24.f, 0.f, OSK_HUD_H / 2 - 20, OSK_HUD_W, 2, 0xFFFFFFFFu, \"You Died\"); kes_hud_band(g0, o->quad_count, KES_BAND_MID); }\n", 1),
        # not over a conversation, whose way out is written where the arrows are counted
        ("        const char *an = in->ammo_shown && in->ammo_name ? in->ammo_name : NULL;\n",
         "        extern int osk_dialogue_active(void);\n        const char *an = in->ammo_shown && in->ammo_name && !osk_dialogue_active() ? in->ammo_name : NULL;\n", 1),
        ('sprite("btn_PS3_A")', 'sprite(KES_PIC(sprite, "A"))', 1), ('sprite("btn_PS3_B")', 'sprite(KES_PIC(sprite, "B"))', 1),
        ("    if (in->back && !in->dead) {\n", "    kes_pad_back(in->back && !in->dead);\n    if (in->back && !in->dead) {\n        g0 = o->quad_count;\n", 1),
        ("            if (b) quad(o, b->image, floorf(right - w - b->w - 6.f), floorf(OSK_HUD_H * 0.941f - b->h * 0.5f), b->w, b->h, b->u, b->v, b->w, b->h, 0xFFFFFFFFu);\n        }\n    }\n",
         "            if (b) quad(o, b->image, floorf(right - w - b->w - 6.f), floorf(OSK_HUD_H * 0.941f - b->h * 0.5f), b->w, b->h, b->u, b->v, b->w, b->h, 0xFFFFFFFFu);\n        }\n        kes_hud_band(g0, o->quad_count, KES_BAND_BOT);\n    }\n", 1),
        ("grow(o, g0, mid_x, ra ? ra->y : mid_y, hs);\n", "grow(o, g0, mid_x, ra ? ra->y : mid_y, hs);\n        kes_hud_band(g0, o->quad_count, KES_BAND_MID);\n", 1),
        # where the compass is large: the texts of the upper corners under it; the meters, which cannot be wider, a little higher (more, and
        # their frames look squashed)
        ("/* top-left messages, grown from the corner they are locked to */\n",
         "static f32 kes_under(f32 y, f32 k) { /* the height to grow from, to end below the compass */\n    const OskHudSprite *c = sprite(\"compass_frame\");\n"
         "    const f32 down = c && k > 1.5f ? c->y + c->h * k + 2.f - y : 0.f;\n    return down > 0.f ? y - down / (k - 1.f) : y;\n}\n"
         "static void kes_higher(OskHudList *o, u32 i0, f32 bottom, f32 k) {\n    k = clampf(k, 1.f, 1.12f);\n"
         "    for (u32 i = i0; i < o->quad_count; i++) o->quads[i].y = bottom + (o->quads[i].y - bottom) * k, o->quads[i].h *= k;\n}\n"
         "/* top-left messages, grown from the corner they are locked to */\n", 1),
        ("    if (a) grow(o, i0, a->x, a->y, s_hud_scale);\n", # over a menu: smaller, above its list
         "    const f32 k = kes_over_menu() ? fmaxf(1.f, 0.7f * s_hud_scale) : s_hud_scale;\n    if (a) grow(o, i0, a->x, kes_over_menu() ? a->y : kes_under(a->y, k), k);\n"
         "    if (!kes_over_menu()) kes_hud_band(i0, o->quad_count, KES_BAND_TOP);\n"
         "    for (u32 i = i0; i < o->quad_count && kes_over_menu(); i++) o->quads[i].y -= 0.5f * (kes_ui_height() - 544.f), kes_notice(o->quads[i].x + o->quads[i].w);\n", 1),
        ("grow(o, g0, la->x + la->aux[0], la->y, hs);", "grow(o, g0, la->x + la->aux[0], kes_under(la->y, hs), hs), kes_hud_band(g0, o->quad_count, KES_BAND_TOP);", 1),
        ("me->x, me->y + me->h, ms);\n", "me->x, me->y + me->h, ms), kes_higher(o, g0, me->y + me->h, hs / ms), kes_hud_band(g0, o->quad_count, KES_BAND_BOT);\n", 1),
        ("he->x + he->w * 0.5f, he->y + he->h, ms);\n", "he->x + he->w * 0.5f, he->y + he->h, ms), kes_higher(o, g0, he->y + he->h, hs / ms), kes_hud_band(g0, o->quad_count, KES_BAND_BOT);\n", 1),
        ("se->x + se->w, se->y + se->h, ms);\n", "se->x + se->w, se->y + se->h, ms), kes_higher(o, g0, se->y + se->h, hs / ms), kes_hud_band(g0, o->quad_count, KES_BAND_BOT);\n", 1),
        ("clampf(hud, 1.f, OSK_HUD_SCALE_MAX)", "clampf(hud * kes_ui_size(), 1.f, fmaxf(OSK_HUD_SCALE_MAX, 1.2f * kes_ui_size()))", 1),
        ("clampf(subtitles, 1.f, OSK_HUD_SUBTITLE_SCALE_MAX)", "clampf(subtitles * kes_ui_size(), 1.f, fmaxf(OSK_HUD_SUBTITLE_SCALE_MAX, 1.2f * kes_ui_size()))", 1),
    ],
    "actor/actor_fight.inc.h": [("a->guard_w = approach(a->guard_w, guard_up(a) ? 1.f : 0.f, dt / FT_GUARD_EASE);", "a->guard_w = approach(a->guard_w, guard_up(a) ? 1.f : 0.f, dt / (guard_up(a) ? 0.25f : FT_GUARD_EASE)); /* BlockStartBlendTransition_NPC; down: blendDefault */", 1),],
    "actor/actor.c": [
        # who was conjured or raised: off once he is farther than fSummonedCreatureMaxFollowDist, on until within ..MinFollowDist (it was 220 for both), and at a run
        # as whoever follows (quest_ai.c, follow_step)
        ("            d.radius = 220.f;\n            d.speed = dd > 900.f ? 2 : dd > 450.f ? 1 : 0; /* run / jog to catch up, walk alongside */\n",
         "            d.radius = 250.f;\n            d.speed = dd > (a->fol_owned && a->q_speed == 2 ? 320.f : 640.f) ? 2 : 0;\n"
         "            if (a->q_dir == 1 && a->fol_owned && !a->q_still && dd <= 400.f && a->walk_w < 0.05f) continue;\n", 1),
        ('            static const f32 kRun[4] = {0.f, 0.45f, 1.f, 0.2f};\n',
         '            static const f32 kRun[4] = {0.f, 0.65f, 1.f, 0.15f}; /* fJogSpeedInterpolation.., fFastWalkInterpolation.. */\n', 1),
        ("    u8 look_sub[MAX_BONES];     /* A1+LookIK:", "    s8 kes_lk;                  /* its row of kKesLooks (kes_look.inc.h), -1 none */\n    s16 kes_lb[6];\n    u8 kes_sub[MAX_BONES];\n    u8 look_sub[MAX_BONES];     /* A1+LookIK:", 1),
        ("    f32 look_cur;                  /* smoothed head yaw */\n",
         "    f32 look_cur;                  /* smoothed head yaw */\n    f32 kes_look[6][3], kes_ld[3]; /* which way each bone of the chain faces, in its own axes; where to, in the body's */\n    u8 kes_look_on, kes_look_is;\n", 1),
        ("static void look_bones(AnimSet *S) {\n",
         "static void kes_look_bones(AnimSet *S), kes_still_open(void), kes_look_pose(Actor *a, const AnimSet *S, OskAnimMat34 *m);\nstatic void look_bones(AnimSet *S) {\n", 1),
        ("    look_bones(S);\n", "    look_bones(S);\n    kes_look_bones(S), kes_still_open();\n", 1),
        ("            const f32 eff_yaw = a->look_cur * a->look_w;\n            const f32 eff_pitch = a->look_pcur * a->look_w + g_nod;\n", "            kes_look_pose(a, S, a->model);\n", 1),
        ("            if (S->head_bone >= 0 && (a->look_w > 0.01f || fabsf(g_nod) > 0.005f) &&\n                fabsf(eff_yaw) + fabsf(eff_pitch) > 0.005f) /* Spine+Neck+Head+Eye LookIK */\n"
         "                look_apply(S, a->model, eff_yaw, eff_pitch, riding_clip(a) ? a->look_base[0] : 0.f);\n",
         "            if (S->head_bone >= 0 && fabsf(g_nod) > 0.005f) look_apply(S, a->model, 0.f, g_nod, riding_clip(a) ? a->look_base[0] : 0.f); /* (he speaks) */\n", 1),
        ("static void head_track(Actor *a,", "#include \"kes_look.inc.h\"\n__attribute__((unused)) static void head_track(Actor *a,", 1),
        ("        head_track(a, player, player_dz, spk, nspk, dt);", "        kes_head_track(a, player, player_dz, spk, nspk, dt);", 1),
        ("                f32 w = a->combat == 2 ? 1.f : a->combat_t < 0.15f ? a->combat_t / 0.15f\n                        : a->combat_t > cend - 0.15f ? (cend - a->combat_t) / 0.15f : 1.f;\n",
         "                const f32 w = 1.f; /* (fade_into leads it in and out) */\n", 1),
        ("            fade_into(a, S, b, of, a->q_once && !a->q_loop ? a->qi_t : 1e9f);\n",
         "            const int kes_fights = c && !(a->q_once && a->qi_slot >= 0) && !(of & 0xffffu);\n            if (kes_fights) of |= kes_blow_of(a);\n"
         "            fade_into(a, S, b, of, kes_fights ? a->combat_t : a->q_once && !a->q_loop ? a->qi_t : 1e9f);\n", 1),
        ("#define FADES 12 ", "#define FADES 24 ", 1),
        ("#define FADE_TIME 0.3f\n", "#define FADE_TIME 0.3f\n#include \"kes_fades.inc.h\"\n", 1),
        ("            f->t = 0.f, f->len = FADE_TIME;\n", "            f->t = 0.f, f->len = kes_fade_s(a, S, a->fade_of, of);\n", 1),
        ("    if (G.fades) G.tracked += sizeof(Fade) * FADES;\n", "    if (G.fades) G.tracked += sizeof(Fade) * FADES;\n    kes_fades_open();\n", 1),
        ("#define BLEED_BLEND_S 0.35f", "#define BLEED_BLEND_S 0.2f", 1), # the people's graphs: blendDefault
        ("#define SNEAK_BLEND_S 0.35f", "#define SNEAK_BLEND_S 0.2f", 1), # the people's graphs: blendDefault
        ("#define SWIM_BLEND_S 0.35f", "#define SWIM_BLEND_S 0.2f", 1), # the people's graphs: blendDefault
        # people blink (kes_lids.inc.h)
        ("    JawEntry *jaw;            /* [JAW_ENTRIES] (heap) when jaw_n */\n",
         "    JawEntry *jaw;            /* [JAW_ENTRIES] (heap) when jaw_n */\n    u32 lid_n;\n    struct KesLid *lid;\n", 1),
        ("static void skin_parse(SkinSlot *s) {\n", "#include \"kes_lids.inc.h\"\nstatic void skin_parse(SkinSlot *s) {\n", 1),
        ("    s->jaw_n = 0;\n", "    s->jaw_n = 0;\n    s->lid_n = 0;\n", 1),
        ("            int k = osk_anim_skeleton_find(&S->skel, osk_anim_name_hash(nm));\n            if (k >= 0) skel = (u16)k;\n",
         "            kes_lid_read(s, (u16)j, nm, nl, n - (name_off[b] - base));\n"
         "            int k = osk_anim_skeleton_find(&S->skel, osk_anim_name_hash(nm));\n            if (k >= 0) skel = (u16)k;\n", 1),
        ("                if (s->jaw) osk_heap_free(G.heap, s->jaw);\n", "                if (s->jaw) osk_heap_free(G.heap, s->jaw);\n                if (s->lid) osk_heap_free(G.heap, s->lid);\n", 1),
        ("a->pal_cache + a->pal_cache_off[m], (size_t)s->entries * sizeof(OskAnimMat34));\n",
         "a->pal_cache + a->pal_cache_off[m], (size_t)s->entries * sizeof(OskAnimMat34));\n"
         "                if (s->lid_n && a->facial.blink > 0.f) kes_lids_close(s, a->pal[m], a->facial.blink);\n", 1),
        ("                a->pal_cache_used = (u16)(off + s->entries);\n            }\n",
         "                a->pal_cache_used = (u16)(off + s->entries);\n            }\n"
         "            if (s->lid_n && a->facial.blink > 0.f) kes_lids_close(s, a->pal[m], a->facial.blink);\n", 1),
        ("a->emo_strength, &a->blink_t, &a->gesture_phase,\n                                   sleeping, dt);\n",
         "a->emo_strength, NULL, &a->gesture_phase,\n                                   sleeping, dt);\n"
         "            a->facial.blink = a->combat_dead ? 0.f : sleeping ? 1.f : kes_blink(&a->blink_t, a->ref_id, dt);\n", 1),
        # a dragon beats with the wing on that side, by its own clips, which upstream did not have (tools/patch_oskc.py)
        # plus Skyrim's real flight clips (climb, dive, flapping/gliding/climbing/diving banks) for authentic Skyrim flight
        ("       CLIP_D_TINHALE, CLIP_D_TFLAME, /*",
         "       CLIP_D_TINHALE, CLIP_D_TFLAME, CLIP_D_WINGL, CLIP_D_WINGR,\n"
         "       CLIP_D_CLIMB, CLIP_D_CLIMBL, CLIP_D_CLIMBR, CLIP_D_DIVE, CLIP_D_DIVEL, CLIP_D_DIVER,\n"
         "       CLIP_D_BANKL, CLIP_D_BANKR, CLIP_D_GLIDEL, CLIP_D_GLIDER, /*", 1),
        ("    OSK_DRAGON_CLIP_TOWER_INHALE, OSK_DRAGON_CLIP_TOWER_FLAME};\n",
         "    OSK_DRAGON_CLIP_TOWER_INHALE, OSK_DRAGON_CLIP_TOWER_FLAME, OSK_AS_P(\"dragon\", \"ground_wingswipeleft.hkx\"), OSK_AS_P(\"dragon\", \"ground_wingswiperight.hkx\"),\n"
         "    OSK_AS_P(\"dragon\", \"mtascend_climb.hkx\"), OSK_AS_P(\"dragon\", \"mtascend_climbbankleft.hkx\"), OSK_AS_P(\"dragon\", \"mtascend_climbbankright.hkx\"),\n"
         "    OSK_AS_P(\"dragon\", \"mtdescend_dive.hkx\"), OSK_AS_P(\"dragon\", \"mtdescend_divebankleft.hkx\"), OSK_AS_P(\"dragon\", \"mtdescend_divebankright.hkx\"),\n"
         "    OSK_AS_P(\"dragon\", \"mtbankleft.hkx\"), OSK_AS_P(\"dragon\", \"mtbankright.hkx\"),\n"
         "    OSK_AS_P(\"dragon\", \"mtforward_glidebankleft.hkx\"), OSK_AS_P(\"dragon\", \"mtforward_glidebankright.hkx\")};\n", 1),
        ("        const int c = tail ? CLIP_D_TAIL : CLIP_D_LAND;\n",
         "        if (!tail && a->d_sub == 0 && S->have[CLIP_D_WINGL] && S->have[CLIP_D_WINGR])\n"
         "            a->d_sub = sinf(a->heading) * (T[1] - a->pos[1]) - cosf(a->heading) * (T[0] - a->pos[0]) > 0.f ? 2 : 3;\n"
         "        const int own = !tail && a->d_sub >= 2, c = tail ? CLIP_D_TAIL : own ? (a->d_sub == 2 ? CLIP_D_WINGL : CLIP_D_WINGR) : CLIP_D_LAND;\n", 1),
        ("        const f32 hit_t = tail ? dur * 0.5f : dur * 0.78f;\n", "        const f32 hit_t = tail ? dur * 0.525f : own ? 0.2333f : dur * 0.78f;\n", 1),
        # nor this: only the middle of a horse was stopped by walls, its hindquarters went through
        ("static u32 actors_separate(const OskCollisionWorld *col, f32 dt) {\n", """/* Head and tail of a long beast: what a wall behind it covers, it steps forward, if there is room, and the other way round. */
static void off_the_wall(Actor *a, const OskCollisionWorld *col, const OskBody *o, f32 dt) {
    const f32 fwd[3] = {sinf(o->heading), cosf(o->heading), 0.f}, back[3] = {-fwd[0], -fwd[1], 0.f}, len = o->half_len + o->radius;
    const f32 from[3] = {o->pos[0], o->pos[1], o->pos[2] + 0.55f * o->height};
    f32 room[2] = {60.f, 60.f};
    for (int k = 0; k < 2; k++) {
        OskRayHit hit;
        if (osk_collision_raycast(col, from, k ? back : fwd, len + 60.f, &hit) && !hit.terrain && fabsf(hit.normal[2]) < 0.5f) room[k] = hit.distance - len;
    }
    const int behind = room[1] < room[0];
    const f32 in = -room[behind], there = room[!behind];
    if (in < 2.f || there < 2.f) return;
    f32 step = in < there ? in : 0.5f * (in + there);
    if (step > 60.f * dt) step = 60.f * dt;
    if (!behind && kes_nosed(a, dt)) return; /* (who walks no faster than that walked on the spot there for good: the bear, the skeever, a cow slowing down) */
    f32 p[3] = {a->pos[0] + (behind ? step : -step) * fwd[0], a->pos[1] + (behind ? step : -step) * fwd[1], a->pos[2]};
    s_sep_of[0] = a;
    if (sep_ground((void *)(uintptr_t)col, 0, p)) memcpy(a->pos, p, sizeof a->pos);
}
static u32 actors_separate(const OskCollisionWorld *col, f32 dt) {
""", 1),
        ("    if (n < 2) return 0;\n    const u32 pairs = osk_bodies_separate(", """    for (u32 i = 0; i < n && col; i++) {
        Actor *a = &G.actors[s_sep_of[i] - G.actors];
        if (!b[i].inv_mass || b[i].half_len < 24.f || a->dist > 1500.f || !G.sets[a->set].quadruped) continue;
        const Actor *first = s_sep_of[0];
        off_the_wall(a, col, &b[i], dt), s_sep_of[0] = first;
        memcpy(b[i].pos, a->pos, sizeof b[i].pos);
    }
    if (n < 2) return 0;
    const u32 pairs = osk_bodies_separate(""", 1),
        # which way somebody gets off a chair (kes_sides.inc.h), and the writing chair that is left to the right
        ("/* Clip set + approach side for a marker. side: 0 front, 1 behind, 2 right, 3 left. */\n", '#include "kes_sides.inc.h"\n/* Clip set + approach side for a marker. side: 0 front, 1 behind, 2 right, 3 left. */\n', 1),
        ("    const u16 e = m->entry;\n", "    const u16 e = kes_side(f, m);\n", 1),
        ("    G.furn_waits = 0;\n", "    G.furn_waits = 0;\n    s_side.a = a, s_side.col = col;\n", 1),
        ("FU_JARL, FU_WRITE_CHAIR, FU_HAMMER,", "FU_JARL, FU_WRITE_CHAIR, FU_WRITE_CHAIR_R, FU_HAMMER,", 1),
        ("    [FU_HAMMER] = {", '    [FU_WRITE_CHAIR_R] = {"chair_rightenter", "idlewritetablechairidle", "chair_rightexit"},\n    [FU_HAMMER] = {', 1),
        ("{0x00105829u, FU_WRITE_CHAIR},", "{0x00105828u, FU_WRITE_CHAIR}, {0x00105829u, FU_WRITE_CHAIR_R},", 1),
        ("use <= FU_WRITE_CHAIR); }", "use <= FU_WRITE_CHAIR_R); }", 1),
        # people walk, unless their package says how fast (PKDT 0x2000: the speed beside it is only then meant; "run" stands there by default)
        # he keeps a seat or his work for a while (kes_sides.inc.h), and the table until he has eaten
        # he strolls to a spot on the mesh, not up to 128 units beside it: that was in the table, in the shelves or in the wall
        # held up by a table he trembled for three seconds (knee and chest looked at by turns, a step in and pushed out): both, while he touches it
        ("    for (int i = 0; i < 2; i++) {\n        if (turns && (G.frame + (a->ref_id >> 1) & 1u) == (u32)i) continue; /* far off: one of the two a frame */\n        const f32 h = i ? h0 + side[k & 3u] : h0, d[3] = {sinf(h), cosf(h), 0.f};\n"
         "        const f32 o[3] = {a->pos[0], a->pos[1], a->pos[2] + (k >> 2 & 1u ? 1.75f * knee : knee)};\n",
         "    const int held = a->wall_t > 0.f;\n"
         "    for (int i = 0; i < (held ? 6 : 2); i++) {\n        if (!held && turns && (G.frame + (a->ref_id >> 1) & 1u) == (u32)i) continue;\n        const f32 h = held ? h0 + (i > 3 ? -0.55f : i > 1 ? 0.55f : 0.f) : i ? h0 + side[k & 3u] : h0, d[3] = {sinf(h), cosf(h), 0.f};\n"
         "        const f32 o[3] = {a->pos[0], a->pos[1], a->pos[2] + ((held ? (u32)i & 1u : k >> 2 & 1u) ? 1.75f * knee : knee)};\n", 1),
        # ... which stops him or turns him aside, but never throws him back (two edges together did, and the next step went forward again)
        ("            const f32 on = (nx - a->pos[0]) * sx + (ny - a->pos[1]) * cy;\n",
         "            f32 on = (nx - a->pos[0]) * sx + (ny - a->pos[1]) * cy;\n            if (on < 0.f) nx -= on * sx, ny -= on * cy, on = 0.f;\n", 1),
        # ... and where he was sent lies in the thing that holds him up: he is there
        ("                a->wall_ghost = 1.5f;\n",
         "                const f32 left = hypotf(a->goal[0] - a->pos[0], a->goal[1] - a->pos[1]);\n"
         "                if (a->mode == MODE_TRAVEL && a->travel == TRAVEL_HOME && a->furn_state == FS_NONE && a->path_i + 1 >= a->path_n && !(a->q_dir && a->q_exact) &&\n"
         "                    left < 128.f && left < (a->home_radius > 56.f ? a->home_radius : 56.f)) {\n"
         "                    a->mode = MODE_IDLE, a->travel = TRAVEL_NONE, a->path_n = 0, a->q_tries = 2, a->timer = 2.f;\n"
         "                    return;\n"
         "                }\n"
         "                a->wall_ghost = 1.5f;\n", 1),
        # a way that ends short of the goal was asked for again and again from its end (Una stood in a doorway all day): no nearer = there
        ("static int path_next(Actor *a) {\n",
         "static int path_next(Actor *a) {\n"
         "    if (a->path_n && a->path_i + 1 >= a->path_n && !(a->mode == MODE_TRAVEL && a->travel == TRAVEL_DOOR) && hypotf(a->goal[0] - a->pos[0], a->goal[1] - a->pos[1]) > 96.f) {\n"
         "        const int again = hypotf(a->kes_from[0] - a->pos[0], a->kes_from[1] - a->pos[1]) < 24.f;\n"
         "        a->kes_from[0] = a->pos[0], a->kes_from[1] = a->pos[1];\n"
         "        if (again) {\n"
         "            if (a->furn_state == FS_GOTO) furn_cancel(a);\n"
         "            if (a->mode == MODE_TRAVEL) a->travel = TRAVEL_NONE, a->q_tries = 2;\n"
         "            a->mode = MODE_IDLE, a->path_n = a->path_i = 0, a->timer = 2.f + 4.f * rng_f(&a->rng);\n"
         "            return 1;\n"
         "        }\n"
         "    }\n", 1),
        # put down where there is no floor (Farengar, on the mark of his place at table) he stood there and never set off: to where his way begins
        ("        if (!can_walk) { a->mode = MODE_IDLE; a->timer = 2.f; break; }\n",
         "        if (!can_walk && travel && col && a->path_n && !a->path_i && a->hover == 0.f && hypotf(a->path[0][0] - a->pos[0], a->path[0][1] - a->pos[1]) < 400.f && fabsf(a->path[0][2] - a->pos[2]) < 200.f) {\n"
         "            int ok = 0;\n"
         "            const f32 gz = ground_any(col, a->path[0][0], a->path[0][1], a->path[0][2], &ok);\n"
         "            memcpy(a->pos, a->path[0], sizeof a->pos);\n"
         "            if (ok) a->pos[2] = gz;\n"
         "            break;\n"
         "        }\n"
         "        if (!can_walk) { a->mode = MODE_IDLE; a->timer = 2.f; break; }\n", 1),
        # who patrols walks his round
        ('    f32 q_ease[4], q_ease_t, q_ease_s;',
         '    f32 kes_from[2]; /* where the way ended the last time */\n    f32 q_ease[4], q_ease_t, q_ease_s;', 1),
        # where a quest has somebody he moves about there, not where his day would have had him, nor to bed because it is night
        # authentic Skyrim dragon flight & Helgen intro fixes:
        # 1) clear stuck ground_combatidle (wings tucked under body!) whenever entering free flight (q_fly == 1)
        # 2) ground landings use mtland45approach during the 3.33s approach (q_fly == 2) and mtlandvertical only at touchdown (q_fly == 3)
        # 3) full Skyrim flight blender: mtfastforward_flap / mtforward_glide / mtidle_hover + climb, dive, and skeletal bank clips,
        #    with AllowFlapExit wingstroke completion so wings never stop mid-flap
        # 4) shout_flightinhale / shout_flightexhaleflame are 7-8 bone head/neck overlays: layer onto live flying pose, not bind pose
        ("    f32 d_beat, q_retry_t;\n",
         "    f32 d_beat, q_retry_t, kes_dbank, kes_dclimb, kes_ddive, kes_dclimb_ph;\n    u8 kes_dflap;\n", 1),
        ("    if (dx * dx + dy * dy > 32.f * 32.f) d_face(a, p[0], p[1], 1.6f, dt);\n"
         "    a->speed = v;\n"
         "    a->walk_w = approach(a->walk_w, v > 120.f ? 1.f : 0.f, dt * 2.f);\n"
         "    if ((a->d_beat += dt) > 9.f) a->d_beat = 0.f; /* wing beats between glides */\n"
         "    a->run_w = approach(a->run_w, (dz > 150.f || v > 0.8f * DRAGON_FLY_V || a->d_beat < 4.f) ? 1.f : 0.f, dt * 1.5f);\n"
         "    a->turn_w = approach(a->turn_w, 0.f, dt * 4.f);\n"
         "    const OskAnimClip *wc = &S->clip[CLIP_WALK];\n"
         "    if (S->have[CLIP_WALK] && wc->duration > 0.f) {\n"
         "        f32 cyc = wc->duration + (S->have[CLIP_RUN] ? (S->clip[CLIP_RUN].duration - wc->duration) * a->run_w : 0.f);\n"
         "        a->phase += cyc > 0.f ? dt / cyc : 0.f;\n"
         "        a->phase -= floorf(a->phase);\n"
         "        a->t_walk = a->phase * wc->duration;\n"
         "    }\n",
         "    const f32 h0 = a->heading;\n"
         "    if (dx * dx + dy * dy > 32.f * 32.f) d_face(a, p[0], p[1], 1.6f, dt);\n"
         "    const f32 dh_c = wrap_pi(a->heading - h0), turn_r = dt > 1e-4f ? dh_c / dt : 0.f;\n"
         "    a->speed = v;\n"
         "    const f32 want_walk = v >= 380.f ? 1.f : v <= 90.f ? 0.f : (v - 90.f) / 290.f;\n"
         "    a->walk_w = approach(a->walk_w, want_walk, dt * 2.2f);\n"
         "    const f32 slope = d > 1e-3f ? dz / d : 0.f;\n"
         "    const f32 wb = a->walk_w > 0.2f ? clampf(turn_r / 0.85f, -1.f, 1.f) : 0.f;\n"
         "    const f32 wcl = (slope > 0.12f && v > 260.f) ? clampf((slope - 0.12f) / 0.22f, 0.f, 1.f) : 0.f;\n"
         "    const f32 wdv = (slope < -0.20f && v > 480.f) ? clampf((-slope - 0.20f) / 0.22f, 0.f, 1.f) : 0.f;\n"
         "    a->kes_dbank += (wb - a->kes_dbank) * (dt * 3.0f < 1.f ? dt * 3.0f : 1.f);\n"
         "    a->kes_dclimb = approach(a->kes_dclimb, wcl, dt * 2.2f);\n"
         "    a->kes_ddive = approach(a->kes_ddive, wdv, dt * 2.0f);\n"
         "    if ((a->d_beat += dt) > 7.0f) a->d_beat = 0.f;\n"
         "    const int want_flap = slope > 0.08f || v < 520.f || a->d_beat < 3.8f;\n"
         "    a->turn_w = approach(a->turn_w, 0.f, dt * 4.f);\n"
         "    const f32 prev_ph = a->phase;\n"
         "    const OskAnimClip *wc = &S->clip[CLIP_WALK];\n"
         "    if (S->have[CLIP_WALK] && wc->duration > 0.f) {\n"
         "        const f32 cyc = wc->duration + (S->have[CLIP_RUN] ? (S->clip[CLIP_RUN].duration - wc->duration) * a->run_w : 0.f);\n"
         "        a->phase += cyc > 0.f ? dt / cyc : 0.f;\n"
         "        a->phase -= floorf(a->phase);\n"
         "        a->t_walk = a->phase * wc->duration;\n"
         "    }\n"
         "    if (S->have[CLIP_D_CLIMB] && S->clip[CLIP_D_CLIMB].duration > 0.f) {\n"
         "        a->kes_dclimb_ph += dt / S->clip[CLIP_D_CLIMB].duration;\n"
         "        a->kes_dclimb_ph -= floorf(a->kes_dclimb_ph);\n"
         "    }\n"
         "    if (want_flap) {\n"
         "        if (!a->kes_dflap && a->run_w < 0.05f) a->phase = 0.f;\n"
         "        a->kes_dflap = 1;\n"
         "    } else if (a->kes_dflap && (a->phase >= 0.85f || a->phase < prev_ph)) {\n"
         "        a->kes_dflap = 0;\n"
         "    }\n"
         "    a->run_w = approach(a->run_w, a->kes_dflap ? 1.f : 0.f, dt * 3.5f);\n", 1),
        ("    if (a->q_fly == 2) {\n"
         "        const int lc = hole ? CLIP_D_HOLELAND : ground ? CLIP_D_LAND : CLIP_D_COMES;\n"
         "        const f32 len = hole ? 1.33f : 3.33f, dur = d_dur(S, lc, len);\n"
         "        d_play(a, lc, 0);\n"
         "        a->d_clip_t = a->q_fly_t * (dur / len);\n"
         "    } else if (a->q_fly == 4) {\n"
         "        const int tc = was == 2 || a->d_clip == CLIP_D_HOLELEAVE ? CLIP_D_HOLELEAVE\n"
         "                     : was == 5 || a->d_clip == CLIP_D_TAKEOFF ? CLIP_D_TAKEOFF\n"
         "                     : was >= 3 ? wpc + 2 : a->d_clip == CLIP_D_RLEAVE || a->d_clip == CLIP_D_WLEAVE ? a->d_clip : CLIP_D_PLEAVE;\n"
         "        const f32 len = tc == CLIP_D_HOLELEAVE ? 1.67f : 4.f, dur = d_dur(S, tc, len);\n"
         "        d_play(a, tc, 0);\n"
         "        a->d_clip_t = a->q_fly_t * (dur / len);\n"
         "    } else if (a->perched && !was && a->q_fly_t < 1.f && !hole && !ground) {\n"
         "        d_play(a, rock ? pc + 1 : CLIP_D_PLAND, 0); /* touches down */\n"
         "    } else if (a->d_clip == CLIP_D_COMES || a->d_clip == CLIP_D_HOLELAND || a->d_clip == CLIP_D_PLEAVE || a->d_clip == CLIP_D_HOLELEAVE ||\n"
         "               a->d_clip == CLIP_D_RLEAVE || a->d_clip == CLIP_D_WLEAVE || a->d_clip == CLIP_D_LAND || a->d_clip == CLIP_D_TAKEOFF) {\n"
         "        if (a->d_on) { if (a->perched) d_play(a, idle, 1); else d_stop(a); }\n"
         "    } else if (a->perched && !a->d_on) d_play(a, idle, 1);\n",
         "    if (a->q_fly == 2) {\n"
         "        const int lc = hole ? CLIP_D_HOLELAND : CLIP_D_COMES;\n"
         "        const f32 len = hole ? 1.33f : 3.33f, dur = d_dur(S, lc, len);\n"
         "        d_play(a, lc, 0);\n"
         "        a->d_clip_t = a->q_fly_t * (dur / len);\n"
         "    } else if (a->q_fly == 4) {\n"
         "        const int tc = was == 2 || a->d_clip == CLIP_D_HOLELEAVE ? CLIP_D_HOLELEAVE\n"
         "                     : was == 5 || a->d_clip == CLIP_D_TAKEOFF ? CLIP_D_TAKEOFF\n"
         "                     : was >= 3 ? wpc + 2 : a->d_clip == CLIP_D_RLEAVE || a->d_clip == CLIP_D_WLEAVE ? a->d_clip : CLIP_D_PLEAVE;\n"
         "        const f32 len = tc == CLIP_D_HOLELEAVE ? 1.67f : 4.f, dur = d_dur(S, tc, len);\n"
         "        d_play(a, tc, 0);\n"
         "        a->d_clip_t = a->q_fly_t * (dur / len);\n"
         "    } else if (a->perched && !was && a->q_fly_t < 1.f && !hole) {\n"
         "        d_play(a, ground ? CLIP_D_LAND : rock ? pc + 1 : CLIP_D_PLAND, 0); /* touches down */\n"
         "    } else if (!a->perched) {\n"
         "        if (a->d_on && a->d_clip != CLIP_D_FLYIN && a->d_clip != CLIP_D_FLYOUT &&\n"
         "            a->d_clip != CLIP_D_HINHALE && a->d_clip != CLIP_D_HBREATH)\n"
         "            d_stop(a);\n"
         "    } else if (a->d_clip == CLIP_D_COMES || a->d_clip == CLIP_D_HOLELAND || a->d_clip == CLIP_D_PLEAVE || a->d_clip == CLIP_D_HOLELEAVE ||\n"
         "               a->d_clip == CLIP_D_RLEAVE || a->d_clip == CLIP_D_WLEAVE || a->d_clip == CLIP_D_TAKEOFF) {\n"
         "        if (a->d_on) d_play(a, idle, 1);\n"
         "    } else if (!a->d_on) d_play(a, idle, 1);\n", 1),
        ("    if (!a->fly_init) {\n"
         "        a->fly_init = 1;\n"
         "        memcpy(a->fly_at, a->q_goal, sizeof a->fly_at);\n"
         "        memset(a->fly_v, 0, sizeof a->fly_v);\n"
         "    }\n",
         "    if (!a->fly_init) {\n"
         "        a->fly_init = 1;\n"
         "        memcpy(a->fly_at, a->q_goal, sizeof a->fly_at);\n"
         "        memset(a->fly_v, 0, sizeof a->fly_v);\n"
         "        if (a->q_fly == 1) a->kes_dflap = 1, a->walk_w = 1.f, a->run_w = 1.f;\n"
         "    }\n", 1),
        ("            if (dt > 0.f) { /* into the turn; up and down with the way it flies */\n"
         "                bank = dh / dt * 0.45f;\n"
         "                if (bank > 0.55f) bank = 0.55f;\n"
         "                if (bank < -0.55f) bank = -0.55f;\n"
         "                pitch = atan2f(vz, vo) * 0.65f;\n"
         "                if (pitch > 0.55f) pitch = 0.55f;\n"
         "                if (pitch < -0.55f) pitch = -0.55f;\n"
         "            }\n"
         "        }\n"
         "        if (vf > fast) fast = vf;\n"
         "    }\n"
         "    a->lean[0] += (pitch - a->lean[0]) * (dt < 0.5f ? dt * 3.f : 1.f);\n"
         "    a->lean[1] += (bank - a->lean[1]) * (dt < 0.5f ? dt * 3.f : 1.f);\n"
         "    a->speed = fast;\n"
         "    a->walk_w = approach(a->walk_w, fast > 80.f ? 1.f : 0.f, dt * 2.0f);\n"
         "    /* it beats its wings when it climbs, and now and then between glides */\n"
         "    if ((a->d_beat += dt) > 8.f) a->d_beat = 0.f;\n"
         "    a->run_w = approach(a->run_w, v[2] > 0.10f * fast || (v[2] > -0.15f * fast && a->d_beat < 4.5f) ? 1.f : 0.f, dt * 2.0f);\n"
         "    a->turn_w = approach(a->turn_w, 0.f, dt * 4.f);\n"
         "    const OskAnimClip *wc = &S->clip[CLIP_WALK];\n"
         "    if (S->have[CLIP_WALK] && wc->duration > 0.f) {\n"
         "        const f32 cyc = wc->duration + (S->have[CLIP_RUN] ? (S->clip[CLIP_RUN].duration - wc->duration) * a->run_w : 0.f);\n"
         "        a->phase += cyc > 0.f ? dt / cyc : 0.f;\n"
         "        a->phase -= floorf(a->phase);\n"
         "        a->t_walk = a->phase * wc->duration;\n"
         "    }\n"
         "    a->t_idle = osk_anim_time(&S->clip[CLIP_IDLE], a->t_idle + dt, 1);\n",
         "            if (dt > 0.f) { /* into the turn; up and down with the way it flies */\n"
         "                bank = dh / dt;\n"
         "                pitch = atan2f(vz, vo) * 0.50f;\n"
         "                if (pitch > 0.42f) pitch = 0.42f;\n"
         "                if (pitch < -0.42f) pitch = -0.42f;\n"
         "            }\n"
         "        }\n"
         "        if (vf > fast) fast = vf;\n"
         "    }\n"
         "    a->speed = fast;\n"
         "    const f32 want_walk = (sits || a->q_fly == 4) ? 0.f : fast >= 380.f ? 1.f : fast <= 90.f ? 0.f : (fast - 90.f) / 290.f;\n"
         "    a->walk_w = approach(a->walk_w, want_walk, dt * 2.2f);\n"
         "    const f32 slope = fast > 120.f ? v[2] / fast : 0.f;\n"
         "    const f32 wb = (!sits && a->q_fly != 4 && a->walk_w > 0.2f) ? clampf(bank / 0.85f, -1.f, 1.f) : 0.f;\n"
         "    const f32 wcl = (!sits && a->q_fly != 4 && slope > 0.12f && fast > 260.f) ? clampf((slope - 0.12f) / 0.22f, 0.f, 1.f) : 0.f;\n"
         "    const f32 wdv = (!sits && a->q_fly != 4 && slope < -0.20f && fast > 480.f) ? clampf((-slope - 0.20f) / 0.22f, 0.f, 1.f) : 0.f;\n"
         "    a->kes_dbank += (wb - a->kes_dbank) * (dt * 3.0f < 1.f ? dt * 3.0f : 1.f);\n"
         "    a->kes_dclimb = approach(a->kes_dclimb, wcl, dt * 2.2f);\n"
         "    a->kes_ddive = approach(a->kes_ddive, wdv, dt * 2.0f);\n"
         "    const f32 world_roll = S->have[CLIP_D_GLIDEL] ? a->kes_dbank * 0.14f : clampf(bank * 0.45f, -0.55f, 0.55f);\n"
         "    a->lean[0] += (pitch - a->lean[0]) * (dt < 0.5f ? dt * 3.f : 1.f);\n"
         "    a->lean[1] += (world_roll - a->lean[1]) * (dt < 0.5f ? dt * 3.f : 1.f);\n"
         "    if ((a->d_beat += dt) > 7.0f) a->d_beat = 0.f;\n"
         "    const int want_flap = slope > 0.08f || fast < 520.f || a->d_beat < 3.8f;\n"
         "    a->turn_w = approach(a->turn_w, 0.f, dt * 4.f);\n"
         "    const f32 prev_ph = a->phase;\n"
         "    const OskAnimClip *wc = &S->clip[CLIP_WALK];\n"
         "    if (S->have[CLIP_WALK] && wc->duration > 0.f) {\n"
         "        const f32 cyc = wc->duration + (S->have[CLIP_RUN] ? (S->clip[CLIP_RUN].duration - wc->duration) * a->run_w : 0.f);\n"
         "        a->phase += cyc > 0.f ? dt / cyc : 0.f;\n"
         "        a->phase -= floorf(a->phase);\n"
         "        a->t_walk = a->phase * wc->duration;\n"
         "    }\n"
         "    if (S->have[CLIP_D_CLIMB] && S->clip[CLIP_D_CLIMB].duration > 0.f) {\n"
         "        a->kes_dclimb_ph += dt / S->clip[CLIP_D_CLIMB].duration;\n"
         "        a->kes_dclimb_ph -= floorf(a->kes_dclimb_ph);\n"
         "    }\n"
         "    if (want_flap) {\n"
         "        if (!a->kes_dflap && a->run_w < 0.05f) a->phase = 0.f;\n"
         "        a->kes_dflap = 1;\n"
         "    } else if (a->kes_dflap && (a->phase >= 0.85f || a->phase < prev_ph)) {\n"
         "        a->kes_dflap = 0;\n"
         "    }\n"
         "    a->run_w = approach(a->run_w, a->kes_dflap ? 1.f : 0.f, dt * 3.5f);\n"
         "    if (a->walk_w > 0.05f && S->have[CLIP_IDLE]) a->t_idle = a->phase * S->clip[CLIP_IDLE].duration;\n"
         "    else a->t_idle = osk_anim_time(&S->clip[CLIP_IDLE], a->t_idle + dt, 1);\n", 1),
        ("    if (!c && S->have[CLIP_WALK] && (a->walk_w > 0.3f || S->flying)) { /* footsteps, wing beats */\n"
         "        c = &S->clip[a->run_w > 0.5f && S->have[CLIP_RUN] ? CLIP_RUN : CLIP_WALK];\n"
         "        t = a->phase * c->duration, loop = 1;\n"
         "    }\n",
         "    if (!c && (S->set_flags & OSK_ASET_DRAGON)) {\n"
         "        if (a->walk_w <= 0.3f && S->have[CLIP_IDLE]) c = &S->clip[CLIP_IDLE], t = a->t_idle, loop = 1;\n"
         "        else if (a->kes_dclimb > 0.5f && S->have[CLIP_D_CLIMB]) c = &S->clip[CLIP_D_CLIMB], t = a->kes_dclimb_ph * c->duration, loop = 1;\n"
         "        else if (S->have[CLIP_WALK]) c = &S->clip[a->run_w > 0.5f && S->have[CLIP_RUN] ? CLIP_RUN : CLIP_WALK], t = a->phase * c->duration, loop = 1;\n"
         "    } else if (!c && S->have[CLIP_WALK] && (a->walk_w > 0.3f || S->flying)) { /* footsteps, wing beats */\n"
         "        c = kes_moving(a, S) ? kes_clip(S, a->kg.m) : &S->clip[a->run_w > 0.5f && S->have[CLIP_RUN] ? CLIP_RUN : CLIP_WALK];\n"
         "        t = a->phase * c->duration, loop = 1;\n"
         "    } else if (!c && kes_turn_clip(a, S)) { /* round on the spot */\n"
         "        c = kes_turn_clip(a, S), t = fminf(a->kg.tt, c->duration);\n"
         "    } else if (!c && a->turn_w > 0.5f && (S->have[CLIP_TURN_L] || S->have[CLIP_TURN_R])) {\n"
         "        c = (a->turn_dir < 0.f ? S->have[CLIP_TURN_L] : !S->have[CLIP_TURN_R]) ? &S->clip[CLIP_TURN_L] : &S->clip[CLIP_TURN_R];\n"
         "        t = a->t_turn, loop = 1;\n"
         "    }\n", 1),
        ("        if (flown && !(a->q_fights && a->combat_reach > 0.f)) {\n"
         "            if (a->dstate != DS_NONE) { d_stop(a); d_state(a, DS_NONE); a->fly_init = 0; }\n",
         "        if (flown && !(a->q_fights && a->combat_reach > 0.f)) {\n"
         "            if (a->dstate != DS_NONE) { d_stop(a); d_state(a, DS_NONE); a->fly_init = 0; }\n"
         "            if (a->q_fly == 1 && a->d_on && a->d_clip == CLIP_D_GIDLE) { d_stop(a); a->d_clip_w = 0.f; }\n", 1),
        ("static void anim_job(void *arg) {\n",
         "static void kes_dragon_sample_bank(const Actor *a, const AnimSet *S, int base, int bl, int br, f32 ph, f32 bank, f32 bank_scale, OskAnimPose *out, OskAnimPose *tmp) {\n"
         "    osk_anim_pose_bind(&S->skel, out);\n"
         "    pose_sample(a, S, &S->clip[base], ph * S->clip[base].duration, out);\n"
         "    const f32 ab = fabsf(bank) * bank_scale;\n"
         "    const int bc = bank < 0.f ? bl : br;\n"
         "    if (ab > 0.02f && S->have[bc]) {\n"
         "        const f32 bph = (base == CLIP_RUN) ? (ph + 0.45f - floorf(ph + 0.45f)) : ph;\n"
         "        osk_anim_pose_bind(&S->skel, tmp);\n"
         "        pose_sample(a, S, &S->clip[bc], bph * S->clip[bc].duration, tmp);\n"
         "        osk_anim_blend(out, out, tmp, ab > 1.f ? 1.f : ab, S->skel.bone_count);\n"
         "    }\n"
         "}\n"
         "static void kes_dragon_fly_pose(const Actor *a, const AnimSet *S, OskAnimPose *pa, OskAnimPose *pb) {\n"
         "    OskAnimPose pc;\n"
         "    const u32 nb = S->skel.bone_count;\n"
         "    const f32 bk = a->kes_dbank;\n"
         "    if (a->run_w >= 0.999f) {\n"
         "        kes_dragon_sample_bank(a, S, CLIP_RUN, CLIP_D_BANKL, CLIP_D_BANKR, a->phase, bk, 0.85f, pa, pb);\n"
         "    } else if (a->run_w <= 0.001f) {\n"
         "        kes_dragon_sample_bank(a, S, CLIP_WALK, CLIP_D_GLIDEL, CLIP_D_GLIDER, a->phase, bk, 1.f, pa, pb);\n"
         "    } else {\n"
         "        kes_dragon_sample_bank(a, S, CLIP_WALK, CLIP_D_GLIDEL, CLIP_D_GLIDER, a->phase, bk, 1.f, pa, pb);\n"
         "        kes_dragon_sample_bank(a, S, CLIP_RUN, CLIP_D_BANKL, CLIP_D_BANKR, a->phase, bk, 0.85f, &pc, pb);\n"
         "        osk_anim_blend(pa, pa, &pc, a->run_w, nb);\n"
         "    }\n"
         "    if (a->kes_dclimb > 0.01f && S->have[CLIP_D_CLIMB]) {\n"
         "        kes_dragon_sample_bank(a, S, CLIP_D_CLIMB, CLIP_D_CLIMBL, CLIP_D_CLIMBR, a->kes_dclimb_ph, bk, 1.f, &pc, pb);\n"
         "        osk_anim_blend(pa, pa, &pc, a->kes_dclimb > 1.f ? 1.f : a->kes_dclimb, nb);\n"
         "    }\n"
         "    if (a->kes_ddive > 0.01f && S->have[CLIP_D_DIVE]) {\n"
         "        kes_dragon_sample_bank(a, S, CLIP_D_DIVE, CLIP_D_DIVEL, CLIP_D_DIVER, a->phase, bk, 1.f, &pc, pb);\n"
         "        osk_anim_blend(pa, pa, &pc, a->kes_ddive > 1.f ? 1.f : a->kes_ddive, nb);\n"
         "    }\n"
         "    if (a->walk_w < 0.999f) {\n"
         "        osk_anim_pose_bind(&S->skel, pb);\n"
         "        pose_sample(a, S, &S->clip[CLIP_IDLE], a->t_idle, pb);\n"
         "        osk_anim_blend(pa, pb, pa, a->walk_w, nb);\n"
         "    }\n"
         "}\n"
         "static void anim_job(void *arg) {\n", 1),
        ("                if (full_run) {\n",
         "                if ((S->set_flags & OSK_ASET_DRAGON) && S->have[CLIP_WALK] && S->have[CLIP_RUN] && a->walk_w > 0.001f) {\n"
         "                    kes_dragon_fly_pose(a, S, b->pa, b->pb);\n"
         "                } else if (kes_moving(a, S) && a->walk_w >= 1.f) {\n"
         "                    kes_walk_pose(a, S, b->pa, b->pb);\n"
         "                } else if (full_run) {\n", 1),
        ("            if (a->d_clip_w > 0.01f && S->have[a->d_clip]) { /* T-CHARS4: dragon fight clip over everything */\n"
         "                const OskAnimClip *dc = &S->clip[a->d_clip];\n"
         "                osk_anim_pose_bind(&S->skel, b->pb);\n"
         "                pose_sample(a, S, dc, osk_anim_time(dc, a->d_clip_t, a->d_loop), b->pb);\n"
         "                osk_anim_blend(b->pa, b->pa, b->pb, a->d_clip_w > 1.f ? 1.f : a->d_clip_w, S->skel.bone_count);\n"
         "            }\n",
         "            if (a->d_clip_w > 0.01f && S->have[a->d_clip]) { /* T-CHARS4: dragon fight clip over everything */\n"
         "                const OskAnimClip *dc = &S->clip[a->d_clip];\n"
         "                if (a->d_clip == CLIP_D_FLYIN || a->d_clip == CLIP_D_FLYOUT) {\n"
         "                    *b->pb = *b->pa;\n"
         "                    osk_anim_sample(dc, osk_anim_time(dc, a->d_clip_t, a->d_loop), b->pb);\n"
         "                } else {\n"
         "                    osk_anim_pose_bind(&S->skel, b->pb);\n"
         "                    pose_sample(a, S, dc, osk_anim_time(dc, a->d_clip_t, a->d_loop), b->pb);\n"
         "                }\n"
         "                osk_anim_blend(b->pa, b->pa, b->pb, a->d_clip_w > 1.f ? 1.f : a->d_clip_w, S->skel.bone_count);\n"
         "            }\n", 1),
        # overall Skyrim animation parity & live overhead dragon shadows:
        # 1) keep drawn weapon stance on arms when armed human NPCs turn in place (instead of dropping arms to unarmed mt_turn sides)
        # 2) extend NPC animation full-rate LOD distances so courtyard/street NPCs animate smoothly at full framerate
        # 3) extend overhead dragon shadow_near reach (4800u), box margin (+750u), and pose offscreen shadow dragons every frame
        ("                    if (a->turn_w > 0.f) {\n"
         "                        int left = a->turn_dir < 0.f;\n"
         "                        const OskAnimClip *tc = (left ? S->have[CLIP_TURN_L] : !S->have[CLIP_TURN_R]) ? &S->clip[CLIP_TURN_L] : &S->clip[CLIP_TURN_R];\n"
         "                        osk_anim_pose_bind(&S->skel, b->pb);\n"
         "                        pose_sample(a, S, tc, a->t_turn, b->pb);\n"
         "                        osk_anim_blend(b->pa, b->pa, b->pb, a->turn_w, S->skel.bone_count);\n"
         "                    }\n",
         "                    if (a->turn_w > 0.f) {\n"
         "                        int left = a->turn_dir < 0.f;\n"
         "                        const OskAnimClip *tc = (left ? S->have[CLIP_TURN_L] : !S->have[CLIP_TURN_R]) ? &S->clip[CLIP_TURN_L] : &S->clip[CLIP_TURN_R];\n"
         "                        osk_anim_pose_bind(&S->skel, b->pb);\n"
         "                        pose_sample(a, S, tc, a->t_turn, b->pb);\n"
         "                        if (armed && a->arm_out && (S->set_flags & OSK_ASET_HUMAN))\n"
         "                            for (u32 bi = 0; bi < S->skel.bone_count && bi < MAX_BONES; bi++)\n"
         "                                if (S->arm_bone[bi])\n"
         "                                    b->pb->qx[bi] = b->pa->qx[bi], b->pb->qy[bi] = b->pa->qy[bi], b->pb->qz[bi] = b->pa->qz[bi], b->pb->qw[bi] = b->pa->qw[bi];\n"
         "                        osk_anim_blend(b->pa, b->pa, b->pb, a->turn_w, S->skel.bone_count);\n"
         "                    }\n", 1),
        # how people and beasts move over the ground: speeds, turning, gathering speed, the clips for each speed, feet in step, and
        # turns with steps of their own, all by the game's own numbers (kes_move.inc.h, kes_gaits.inc.h)
        ("    struct GaitSet *gait;       /* steps to every side", "    struct KesSet *kes;         /* its gaits (kes_move.inc.h), NULL until it goes somewhere */\n    struct GaitSet *gait;       /* steps to every side", 1),
        ("    f32 d_beat, q_retry_t, kes_dbank,",
         "    struct { /* how it moves (kes_move.inc.h) */\n"
         "        f32 v, at, rest, cap, run, dir, cycle, lean, h; /* speed; when; the way left; the most; into the running state; the way; ... */\n"
         "        f32 w[2], side;           /* what is seen: a pair of clips for each of the two rows, and how much of the second row */\n"
         "        s16 c[2][2], m, l[2];     /* (KesKnot.clip); the one that leads; those that lean */\n"
         "        u32 frame, spin, tf;\n"
         "        u8 on, was, sn, back, tc, tp; /* tc: the turn on the spot + 1, tp: it is over */\n"
         "        f32 tt, tx, ty, th, td, ts;\n"
         "        f32 nose, nose_at, nose_by; /* against a wall: for how long, when last, and until when it gets by */\n"
         "    } kg;\n"
         "    f32 d_beat, q_retry_t, kes_dbank,", 1),
        ("struct GaitSet;\nstatic void gait_drop(AnimSet *S);\nstatic int gait_busy(const AnimSet *S);\n", "static void kes_drop(AnimSet *S);\nstatic int kes_busy(const AnimSet *S);\n", 1),
        ("static const OskAnimClip *gait_clip(const Actor *a, const AnimSet *S);\n", "", 1),
        ("    gait_drop(S);\n", "    kes_drop(S);\n", 1),
        ("busy = gait_busy(&G.sets[i])", "busy = kes_busy(&G.sets[i])", 1),
        ("#include \"actor/actor_gait.inc.h\"\n", "", 1),
        ("/* Getting off a cart happens once; every other cart clip goes on. */\n", "#include \"kes_move.inc.h\"\n/* Getting off a cart happens once; every other cart clip goes on. */\n", 1),
        ("    move_type(S);\n", "    move_type(S);\n    kes_type(S);\n", 1),
        # crouched
        ("    if (a->walk_w <= 0.f) return;\n    osk_anim_pose_bind(&S->skel, pb);\n    pose_sample(a, S, &S->sneak[SN_WALK].clip, a->phase * S->sneak[SN_WALK].clip.duration, pb);\n",
         "    if (a->walk_w <= 0.f) return;\n"
         "    if (a->kg.sn && kes_moving(a, S)) {\n"
         "        OskAnimPose pc;\n"
         "        kes_gait_pose(a, S, &pc, pb);\n"
         "        osk_anim_blend(pa, pa, &pc, kes_ease(a->walk_w) * a->sneak_w, n);\n"
         "        return;\n"
         "    }\n"
         "    osk_anim_pose_bind(&S->skel, pb);\n    pose_sample(a, S, &S->sneak[SN_WALK].clip, a->phase * S->sneak[SN_WALK].clip.duration, pb);\n", 1),
        ("static void sneak_step(Actor *a, AnimSet *S, f32 dt) {\n",
         "static int kes_moving(const Actor *a, const AnimSet *S);\nstatic f32 kes_ease(f32 w);\nstatic void kes_gait_pose(const Actor *a, const AnimSet *S, OskAnimPose *out, OskAnimPose *tmp);\n"
         "static void sneak_step(Actor *a, AnimSet *S, f32 dt) {\n", 1),
        # turning: at its rate at once (the game's races have no angular acceleration but for dragons), a twelfth of a second for the eye
        ("    f32 want = dh * 5.f, dv;\n    want = want > rate ? rate : want < -rate ? -rate : want;\n    dv = want - a->turn_v;\n"
         "    a->turn_v += dv > 12.f * dt ? 12.f * dt : dv < -12.f * dt ? -12.f * dt : dv;\n",
         "    const int kes_own = !(G.sets[a->set].set_flags & OSK_ASET_DRAGON);\n"
         "    const f32 most = (kes_own ? 12.f * fmaxf(rate, 1.f) : 12.f) * dt;\n"
         "    f32 want = dh * (kes_own ? 12.f : 5.f), dv;\n    want = want > rate ? rate : want < -rate ? -rate : want;\n    dv = want - a->turn_v;\n"
         "    a->turn_v += dv > most ? most : dv < -most ? -most : dv;\n", 1),
        ("    if (kd_behave(a, col, dt)) return;\n", "    kes_turn_tick(a, dt);\n    if (kd_behave(a, col, dt)) return;\n", 1),
        ("            want_turn = turn_by(a, wrap_pi(a->q_heading - a->heading), S->turn_rate, dt);\n", "            want_turn = kes_turn_to(a, S, wrap_pi(a->q_heading - a->heading), dt);\n", 1),
        ("want_turn = turn_by(a, wrap_pi(a->round_h - a->heading), S->turn_rate, dt);", "want_turn = kes_turn_to(a, S, wrap_pi(a->round_h - a->heading), dt);", 1),
        ("            want_turn = turn_by(a, dh, S->turn_rate, dt);\n    }\n    f32 k = dt * 4.f;\n", "            want_turn = kes_turn_to(a, S, dh, dt);\n    }\n    f32 k = dt * 4.f;\n", 1),
        ("        want_turn = turn_by(a, dh, S->turn_rate, dt);\n        if (fabsf(dh) < 0.3f)", "        want_turn = turn_by(a, dh, kes_turn(a, S), dt);\n        if (fabsf(dh) < 0.3f)", 1),
        ("        want_turn = turn_by(a, dh, S->turn_rate, dt);\n        if (pd > G.cfg.face_player_radius", "        want_turn = kes_turn_to(a, S, dh, dt);\n        if (pd > G.cfg.face_player_radius", 1),
        ("        want_turn = turn_by(a, wrap_pi(want - a->heading), S->turn_rate, dt);\n",
         "        want_turn = a->kg.tc && !a->kg.tp && kes_turn_step(a, S, G.col, dt) ? 0.f : kes_turn_to(a, S, wrap_pi(want - a->heading), dt);\n", 1),
        # the way there
        ('    if (a->fresh_t > 0.f && !(a->fresh_way && G.curtain)) a->fresh_t -= can_walk ? dt : 0.25f * dt; /* (its navmesh may still be on its way) */\n    switch (a->mode) {\n',
         '    if (a->fresh_t > 0.f && !(a->fresh_way && G.curtain)) a->fresh_t -= can_walk ? dt : 0.25f * dt; /* (its navmesh may still be on its way) */\n    if (a->kg.tc && !a->kg.tp && kes_turn_step(a, S, col, dt)) { /* a turn with steps of its own: that first */\n        a->t_idle = osk_anim_time(&S->clip[CLIP_IDLE], a->t_idle + dt, 1);\n        a->turn_w = approach(a->turn_w, 0.f, dt * 6.f);\n        return;\n    }\n    switch (a->mode) {\n', 1),
        ("        if (fabsf(dh) > 1.0f && a->walk_w < 0.2f && (S->have[CLIP_TURN_L]", "        if (a->walk_w < 0.2f && kes_turn_start(a, S, dh, kes_way_left(a, d, arrive) > 128.f ? 1 : 2)) break;\n        if (fabsf(dh) > 1.0f && a->walk_w < 0.2f && (S->have[CLIP_TURN_L]", 1),
        ("        want_turn = turn_by(a, dh, TURN_RATE, dt) * (a->walk_w < 0.4f);\n", "        want_turn = turn_by(a, dh, kes_turn(a, S), dt) * (a->walk_w < 0.4f);\n        if (!(travel && a->travel == TRAVEL_DOOR)) a->kg.rest = kes_way_left(a, d, arrive); /* slows down to it */\n", 1),
        ('        if (travel && S->have[CLIP_RUN]) { /* package speed:',
         '        if (travel && kes_runs(S)) { /* package speed:', 1),
        ("    f32 k = dt * 4.f;\n    a->walk_w = approach(a->walk_w, want_w, k);\n    if (a->walk_w < 0.01f && want_w == 0.f) a->walk_w = 0.f;\n"
         "    a->run_w = approach(a->run_w, want_run, dt * 2.f);\n    if (a->run_w < 0.01f && want_run == 0.f) a->run_w = 0.f;\n",
         "    const int kes_own = !(S->set_flags & OSK_ASET_DRAGON);\n"
         "    if (kes_own) kes_go(a, S, 0.f, want_run, want_w, dt);\n"
         "    else {\n"
         "        a->walk_w = approach(a->walk_w, want_w, dt * 4.f);\n        if (a->walk_w < 0.01f && want_w == 0.f) a->walk_w = 0.f;\n"
         "        a->run_w = approach(a->run_w, want_run, dt * 2.f);\n        if (a->run_w < 0.01f && want_run == 0.f) a->run_w = 0.f;\n"
         "    }\n", 1),
        ("        f32 cycle, v; /* phase-synchronised walk/run */\n        gait(a, S, S->have[CLIP_RUN] ? a->run_w : 0.f, &cycle, &v);\n        f32 dphase = cycle > 0.f ? dt / cycle : 0.f;\n"
         "        a->phase += dphase;\n        a->phase -= floorf(a->phase);\n        a->t_walk = a->phase * S->clip[CLIP_WALK].duration;\n        v *= a->walk_w * a->scale;\n",
         "        f32 cycle, v; /* phase-synchronised walk/run */\n"
         "        if (kes_own) v = a->kg.v * a->scale * speed_k(a);\n"
         "        else {\n"
         "            gait(a, S, S->have[CLIP_RUN] ? a->run_w : 0.f, &cycle, &v);\n            f32 dphase = cycle > 0.f ? dt / cycle : 0.f;\n"
         "            a->phase += dphase;\n            a->phase -= floorf(a->phase);\n            a->t_walk = a->phase * S->clip[CLIP_WALK].duration;\n            v *= a->walk_w * a->scale;\n"
         "        }\n", 1),
        # a horse before its cart
        ("        const f32 ws = S->walk_speed > 1.f ? S->walk_speed * a->scale : 90.f;\n        const f32 rs = S->run_speed > ws + 1.f ? S->run_speed * a->scale : ws * 2.5f;\n"
         "        const f32 want_w = (!a->q_still && a->speed > 4.f) ? (a->speed >= ws ? 1.f : a->speed / ws) : 0.f;\n        const f32 want_r = (!a->q_still && a->speed > ws) ? ((a->speed - ws) / (rs - ws)) : 0.f;\n"
         "        a->walk_w = approach(a->walk_w, want_w > 1.f ? 1.f : want_w, dt * 5.f);\n        if (a->walk_w < 0.01f && want_w == 0.f) a->walk_w = 0.f;\n"
         "        a->run_w = approach(a->run_w, want_r > 1.f ? 1.f : want_r, dt * 3.f);\n        if (a->run_w < 0.01f && want_r == 0.f) a->run_w = 0.f;\n",
         "        kes_follow(a, S, dt);\n", 1),
        ("        if (S->have[CLIP_WALK] && a->walk_w > 0.f) {\n            const OskAnimClip *wc = &S->clip[CLIP_WALK], *rc = S->have[CLIP_RUN] ? &S->clip[CLIP_RUN] : wc;\n"
         "            const f32 rw = S->have[CLIP_RUN] ? a->run_w : 0.f;\n            const f32 cycle = wc->duration + (rc->duration - wc->duration) * rw;\n"
         "            if (cycle > 0.f) {\n                a->phase += dt / cycle;\n                a->phase -= floorf(a->phase);\n                a->t_walk = a->phase * wc->duration;\n            }\n        }\n"
         "        a->mode = a->walk_w > 0.05f ? MODE_TRAVEL : MODE_IDLE;\n", "        a->mode = a->walk_w > 0.05f ? MODE_TRAVEL : MODE_IDLE;\n", 1),
        # the pose
        ("                const OskAnimClip *aside = gait_clip(a, S), *wk = aside ? aside : &S->clip[cw];\n", "                const OskAnimClip *wk = &S->clip[cw];\n", 1),
        ("                    if (S->have[CLIP_WALK] && a->walk_w > 0.f) {\n                        osk_anim_pose_bind(&S->skel, b->pb);\n                        pose_sample(a, S, wk, a->phase * wk->duration, b->pb);\n",
         "                    if (kes_moving(a, S) && a->walk_w > 0.f) {\n"
         "                        OskAnimPose pc;\n"
         "                        kes_walk_pose(a, S, &pc, b->pb);\n"
         "                        osk_anim_blend(b->pa, b->pa, &pc, kes_ease(a->walk_w), S->skel.bone_count);\n"
         "                    } else if (S->have[CLIP_WALK] && a->walk_w > 0.f) {\n                        osk_anim_pose_bind(&S->skel, b->pb);\n                        pose_sample(a, S, wk, a->phase * wk->duration, b->pb);\n", 1),
        ("                axe_pose(a, (AnimSet *)S, b->pa, b->pb);\n", "                kes_turn_pose(a, S, b->pa, b->pb);\n                axe_pose(a, (AnimSet *)S, b->pa, b->pb);\n", 1),
        ("            if (a->gait_on && a->walk_w > 0.3f) of += (u32)a->gait_on << 24;\n", "            if (a->kg.back && a->kg.on && a->walk_w > 0.3f) of += 1u << 24;\n", 1),
        # fighting
        ("    const f32 dh = wrap_pi(atan2f(tx - a->pos[0], ty - a->pos[1]) - a->heading), turn = rate * dt;\n    a->heading = wrap_pi(a->heading + (dh > turn ? turn : dh < -turn ? -turn : dh));\n",
         "    const AnimSet *S = &G.sets[a->set];\n"
         "    const f32 dh = wrap_pi(atan2f(tx - a->pos[0], ty - a->pos[1]) - a->heading), turn = (S->set_flags & OSK_ASET_DRAGON ? rate : kes_turn(a, S)) * dt, by = dh > turn ? turn : dh < -turn ? -turn : dh;\n"
         "    kes_spin(a, by, dt);\n    a->heading = wrap_pi(a->heading + by);\n", 1),
        ("    a->heading = wrap_pi(a->heading + (dh > turn ? turn : dh < -turn ? -turn : dh));\n", "    kes_spin(a, dh > turn ? turn : dh < -turn ? -turn : dh, dt);\n    a->heading = wrap_pi(a->heading + (dh > turn ? turn : dh < -turn ? -turn : dh));\n", 5),
        ("turn = 4.f * dt;\n", "turn = CHASE_TURN * dt;\n", 2),
        ("turn = 3.0f * dt;\n", "turn = kes_turn(a, &G.sets[a->set]) * dt;\n", 1),
        ("#define CHASE_TURN 5.f /* radians a second */\n", "#define CHASE_TURN kes_chase_turn(a) /* radians a second */\n", 1),
        ("    a->walk_w = approach(a->walk_w, 1.f, dt * 4.f);\n    a->run_w = approach(a->run_w, S->have[CLIP_RUN] ? run : 0.f, dt * 3.f);\n"
         "    const OskAnimClip *wc = &S->clip[CLIP_WALK], *rc = S->have[CLIP_RUN] ? &S->clip[CLIP_RUN] : wc;\n    const f32 cycle = wc->duration + (rc->duration - wc->duration) * a->run_w;\n"
         "    a->phase += cycle > 0.f ? dt * speed_k(a) / cycle : 0.f;\n    a->phase -= floorf(a->phase);\n    a->t_walk = a->phase * wc->duration;\n",
         "    kes_go(a, S, 0.f, run, 1.f, dt);\n", 1),
        ("const f32 v = (S->walk_speed + (S->run_speed - S->walk_speed) * a->run_w) * a->walk_w * a->scale;\n", "const f32 v = a->kg.v * a->scale;\n", 3),
        ("(S->walk_speed + (S->run_speed - S->walk_speed) * run) * a->scale, dt);\n", "a->kg.v * a->scale, dt);\n", 1),
        ("cdy / cl, S->run_speed * a->scale, dt);\n", "cdy / cl, a->kg.v * a->scale, dt);\n", 1),
        ("ux, uy, S->walk_speed * a->walk_w * a->scale, dt);\n", "ux, uy, a->kg.v * a->scale, dt);\n", 1),
        ("    a->walk_w = approach(a->walk_w, can ? 1.f : 0.f, dt * 4.f);\n    a->run_w = approach(a->run_w, run, dt * 3.f);\n    a->t_idle = osk_anim_time(&S->clip[CLIP_IDLE], a->t_idle + dt, 1);\n    if (!can) return 1;\n"
         "    const OskAnimClip *wc = &S->clip[CLIP_WALK], *rc = S->have[CLIP_RUN] ? &S->clip[CLIP_RUN] : wc;\n    f32 rw = S->have[CLIP_RUN] ? a->run_w : 0.f;\n"
         "    f32 cycle = wc->duration + (rc->duration - wc->duration) * rw;\n    a->phase += cycle > 0.f ? dt * speed_k(a) / cycle : 0.f;\n    a->phase -= floorf(a->phase);\n"
         "    a->t_walk = a->phase * wc->duration;\n    f32 v = (S->walk_speed + (S->run_speed - S->walk_speed) * rw) * a->walk_w * a->scale * speed_k(a);\n",
         "    a->t_idle = osk_anim_time(&S->clip[CLIP_IDLE], a->t_idle + dt, 1);\n    if (!can) { kes_stand(a, dt); return 1; }\n", 1),
        ("        v = fminf(v, fmaxf(tight, 60.f * a->scale));\n    }\n", "        a->kg.cap = fmaxf(tight, 60.f * a->scale);\n    }\n"
         "    kes_go(a, S, 0.f, run, 1.f, dt);\n    const f32 v = a->kg.v * a->scale * speed_k(a);\n", 1),
        ("a->walk_w = approach(a->walk_w, 0.f, dt * 6.f)", "kes_stand(a, dt)", 11),
        ("a->walk_w = approach(a->walk_w, 0.f, dt * 8.f)", "kes_stand(a, dt)", 2),
        # the head turns by the game's fActor..HeadTrack speeds: 60 degrees a second, 200 with more than ten of them to go
        ("    cfg->lod_dist[0] = 1024.f;\n    cfg->lod_dist[1] = 2048.f;\n    cfg->lod_dist[2] = 4096.f;\n",
         "    cfg->lod_dist[0] = 2200.f;\n    cfg->lod_dist[1] = 4000.f;\n    cfg->lod_dist[2] = 6400.f;\n", 1),
        ("        a->shadow_near = (u8)(!v->interior && !rag_unseen(a) && v->sun_dir[2] > 0.05f && a->dist < 1800.f &&\n",
         "        a->shadow_near = (u8)(!v->interior && !rag_unseen(a) && v->sun_dir[2] > 0.05f &&\n"
         "                              a->dist < ((G.sets[a->set].set_flags & OSK_ASET_DRAGON) ? 4800.f : 1800.f) &&\n", 1),
        ("            /* Offscreen shadow-only actors animate staggered at ~7.5 Hz (matching 10 Hz mover shadow cadence). */\n"
         "            if (((G.frame + i) & 7u) == 0) {\n",
         "            /* Offscreen shadow-only actors: pose dragons every frame for smooth overhead wing shadows; stagger others. */\n"
         "            if ((G.sets[a->set].set_flags & OSK_ASET_DRAGON) || ((G.frame + i) & 7u) == 0) {\n", 1),
        ("        const f32 dx = a->pos[0] - cen[0], dy = a->pos[1] - cen[1], dz = a->pos[2] - cen[2];\n"
         "        const f32 lx = R[0] * dx + R[1] * dy + R[2] * dz;\n"
         "        if (fabsf(lx) > lim) continue;\n"
         "        const f32 ly = U[0] * dx + U[1] * dy + U[2] * dz;\n"
         "        if (fabsf(ly) > lim) continue;\n",
         "        const f32 alim = (G.sets[a->set].set_flags & OSK_ASET_DRAGON) ? radius + 750.f : lim;\n"
         "        const f32 dx = a->pos[0] - cen[0], dy = a->pos[1] - cen[1], dz = a->pos[2] - cen[2];\n"
         "        const f32 lx = R[0] * dx + R[1] * dy + R[2] * dz;\n"
         "        if (fabsf(lx) > alim) continue;\n"
         "        const f32 ly = U[0] * dx + U[1] * dy + U[2] * dz;\n"
         "        if (fabsf(ly) > alim) continue;\n", 1),
        (END, '#include "kes_actor.inc.h"\n', 1),
    ],
    # mannequins wear what they are given
    "app/people.c": [
        ('static void dress(u32 ref, const OskQuestPerson *p,',
         '#define KES_MANNEQUIN_RACE 0x0010760Au /* wears what it is given, as a follower does */\nstatic void dress(u32 ref, const OskQuestPerson *p,', 1),
        ('(u8)left, gift, gifts, (u8)follows(ref), on,',
         '(u8)left, gift, gifts, (u8)(follows(ref) || (b && b->race == KES_MANNEQUIN_RACE)), on,', 1),
    ],
    "combat/combat.c": [ # what an essential one heals faster outside of a fight is not for while he is down
        ("    } else if (i == OSK_AV_HEALTH && (v->essential & 1u)) {\n", "    } else if (i == OSK_AV_HEALTH && (v->essential & 1u) && !v->essential_down) {\n", 1),
    ],
    "quest/quest_ai.c": [
        ("    if (k) *k = (u32)qs->fx_clock + 1u + OSK_Q_BLEED_SECONDS;\n", "    if (k) *k = (u32)qs->fx_clock + 1u + 5u; /* fBleedoutMin */\n", 1),
        ('#define FLEE_FAR 1500.f /* [ASSUMED] "Distance to Flee" 0: as far as that */\n',
         '#define FLEE_FAR(world) ((world) ? 5000.f : 3000.f) /* "Distance to Flee" 0: fFleeDistanceExterior, fFleeDistanceInterior */\n', 1),
        ('    if (*dist <= 0.f) *dist = FLEE_FAR;\n',
         '', 1),
        ('    const f32 d = dist2d(me.pos, them.pos);\n    if (d >= far) { a->kind = OSK_QAI_DIR_HOLD; return 1; }\n',
         '    const f32 d = dist2d(me.pos, them.pos);\n    if (far <= 0.f) far = FLEE_FAR(me.world);\n    if (d >= far) { a->kind = OSK_QAI_DIR_HOLD; return 1; }\n', 1),
        ('        const f32 out = far - d + radius + 128.f, way =',
         '        const f32 out = fminf(far - d, 1500.f) + radius + 128.f, way =', 1),
        ('ax->sub_timer = 6.0f + 8.0f * ai_aux_rng(ax);\n                    break;',
         'ax->sub_timer = 54.f * (0.75f + 0.5f * ai_aux_rng(ax)); /* as furn_stay (actor.c) */\n                    break;', 1),
        # what breaks goes off, when its stage has an explosion: gas, oil, a lamp, a web (gles/kes_rules_app.inc.h)
        ("    if (d->stage[st].flags & OSK_DESTF_DISABLE) osk_q_set_disabled(qs, ref, 1);\n", "    if (&kes_on_break) kes_on_break(ref, osk_q_ref_base(qs, ref), st);\n    if (d->stage[st].flags & OSK_DESTF_DISABLE) osk_q_set_disabled(qs, ref, 1);\n", 1),
        ("static u32 dest_first(const OskRecDest *d) {", "extern void (*const kes_on_break)(u32 ref, u32 base, u32 stage) __attribute__((weak));\nstatic u32 dest_first(const OskRecDest *d) {", 1),
        # people walk, unless their package says how fast (as in actor.c)
        # a round is walked with its stops (gles/kes_rules_ai.inc.h)
        (END, '#include "kes_rules_ai.inc.h"\n', 1),
    ],
    "quest/quest_app.c": [ # the closed sides of seats, the stops of patrols (kes_places.inc.h): read with the tables they stand in
        ("static void *g_small[7]; /*", "void kes_places(const void *fsub);\nstatic void *g_small[7]; /*", 1),
        ("            g_small[6] = keyword_table(t);\n", "            g_small[6] = keyword_table(t);\n            kes_places(t);\n", 1),
        (END, '#include "kes_places.inc.h"\n', 1),
    ],
    "actor/nav.c": [ # the converter takes a seat's sides from its model, where all are open; the game's record closes those at a table
        ("    s->markers = (const OskNavMarker *)(s->data + h->markers_offset);\n", """    s->markers = (const OskNavMarker *)(s->data + h->markers_offset);
    for (u32 i = 0; i < h->furn_count; i++)
        for (u32 m = 0; m < s->furn[i].marker_count && s->furn[i].flags & OSK_FURNF_NIF_MARKERS; m++) {
            OskNavMarker *k = (OskNavMarker *)(void *)(s->data + h->markers_offset) + s->furn[i].marker_first + m;
            const u16 open = (u16)(k->entry & ~kes_side_closed(s->furn[i].base, m));
            if (open & 15u) k->entry = open;
        }
""", 1),
        ("static void slot_bind(Slot *s) {\n", "u32 kes_side_closed(u32 furn, u32 place); /* kes_places.inc.h */\nstatic void slot_bind(Slot *s) {\n", 1),
    ],
    "quest/quest_more.c": [
        (END, '#include "kes_rules.inc.h"\n', 1),
    ],
    "asset/resource.c": [
        # the streak behind a flying arrow is none of one at rest (world/world.c and app/app.c leave out what is marked so; app/arrows.c knows by itself)
        ("        o->scabbard = i < 32u && (scb >> i & 1u);\n",
         "        o->scabbard = i < 32u && (scb >> i & 1u);\n        if (o->shader == OSK_SHADER_EFFECT && o->pass == OSK_PASS_TRANSLUCENT && kes_arrow_model(src_key(s))) o->scabbard = 1;\n", 1),
        ("static u32 (*s_scabbards)(u64 mesh_key);\n", "static u32 (*s_scabbards)(u64 mesh_key);\nint kes_arrow_model(u64 key); /* app/app.c */\n", 1),
        ("            s->io_runs = osk_mesh_runs_build(", "            kes_mesh_order(pl, size, s->io_levels); /* kes_order.c */\n            s->io_runs = osk_mesh_runs_build(", 1),
        ("static void res_io_hook_mesh(", "void kes_mesh_order(void *payload, u32 size, OskMeshLevels *levels);\nstatic void res_io_hook_mesh(", 1),
        ("        if (px && mats[i].normal_key && !(", "        if (px && !(", 1), # nor have the coarsest a normal map: a plain one will do (lodsnowpx_f in cg2essl.py)
        # synthetic menu meshes (e.g. main menu smoke quads) belong in the menu pool so their textures upgrade immediately and draw_state tracks full mip
        ("    if (!ensure_budget(OSK_RES_MESH, size, &ev, priority, 0)) {\n",
         "    if (!ensure_budget(OSK_RES_MESH, size, &ev, priority, priority >= MENU_FROM)) {\n", 1),
        ("    s->pend_bytes = size;\n    hash_insert(idx);\n",
         "    s->pend_bytes = size;\n    hash_insert(idx);\n    if (priority >= MENU_FROM) menu_add(idx);\n", 1),
    ],
    "grass/grass.c": [
        # white cards where grass should be: a tuft takes several pictures to build. When its texture's sharper version came in between, it
        # kept the old handle, and was taken for up to date
        ("    OskGpuMesh gm = G.cfg.gpu->mesh_create(G.cfg.gpu->user, BS.cookie, s_btex);\n",
         "    for (u32 k = 0; k < BS.ngrp && k < G_MAX_SUBS; k++) {\n"
         "        const OskResTexture t = G.gt[c->grp_type[k]].tex[c->grp_mat[k]];\n"
         "        s_btex[k].diffuse = t ? osk_res_texture_gpu(t) : 0;\n"
         "    }\n"
         "    OskGpuMesh gm = G.cfg.gpu->mesh_create(G.cfg.gpu->user, BS.cookie, s_btex);\n", 1),
    ],
    "fx/particles.c": [
        # main menu fog/smoke: request at menu priority and hold drawing until its full-res smoke texture is resident (no blocky 16x16 startup flash)
        ("    return osk_res_mesh_from_memory(key, buf, l.size, 1000.f);\n",
         "    return osk_res_mesh_from_memory(key, buf, l.size, MENU ? OSK_RES_PRIORITY_MENU : 1000.f);\n", 1),
        ("    osk_res_touch(m->res, 1000.f);\n    return osk_res_mesh_gpu(m->res);\n",
         "    osk_res_touch(m->res, MENU ? OSK_RES_PRIORITY_MENU : 1000.f);\n"
         "    if (MENU && osk_res_draw_state(m->res) < OSK_RES_DRAW_FULL) return 0;\n"
         "    return osk_res_mesh_gpu(m->res);\n", 1),
    ],
    "ui/ui_swf_craft.c": [ # a pot, a rack or a smelter needs no skill: the movie's own sample figures stood there
        ("    if (!s || !osk_av_is_skill(craft.f.skill)) return;\n    char name[OSK_NAME_LEN];\n",
         "    if (!osk_av_is_skill(craft.f.skill)) swf_set(W.p, swf_path(W.p, \"Menu.BottomBarInfo.PlayerInfoCard_mc\"), \"_visible\", swf_bool(0));\n"
         "    if (!s || !osk_av_is_skill(craft.f.skill)) return;\n    char name[OSK_NAME_LEN];\n", 1),
    ],
    "ui/ui_model.c": [
        ("    OskUiModelPlace p = magic ? k_magic : k_item;\n", "    OskUiModelPlace p = magic ? k_magic : k_item;\n    kes_ui_item(p.pos, &p.scale, magic);\n", 1),
        ("{ camera(v, CAMERA_TAN); }", "{ camera(v, CAMERA_TAN / kes_ui_size()); }", 1), # the item beside its card
        ("camera(&M.view, BOOK_TAN);", "camera(&M.view, BOOK_TAN / kes_ui_book());", 1),
        ("sy = 1.f / half_tan, sx = sy * (544.f / 960.f)", "sx = 544.f / 960.f / half_tan, sy = sx * kes_aspect()", 1)],
    "ui/ui_swf_map.c": [
        ('return view_y() * (f32)UI_SCREEN_W / (f32)UI_SCREEN_H;',
         'return view_y() * kes_aspect();', 1),
        ("*y = 0.5f - 0.5f * (along * sd + dz * cd) / (z * ty);", "*y = 0.5f - 0.5f * (along * sd + dz * cd) / (z * ty) * kes_ui_over();", 1),
        # the local map: a picture of what is seen of it (kes_local_look)
        ("    ui_fog_picture(C.fog, here(), C.centre, C.width);\n",
         "    kes_local_look(C.centre, C.width);\n    f32 at[2], wide;\n    kes_local_rect(at, &wide);\n    ui_fog_picture(C.fog, here(), at, wide);\n", 1),
        ("    v->width = C.width;\n", "    v->width = C.width;\n    if (C.local) kes_local_rect(v->centre, &v->width);\n", 1),
        ("    C.map = local ? \"WorldMap.LocalMapMenu.IconDisplay\" : \"WorldMap\";\n", # the other map's places shone through
         "    for (u32 i = 0; i < C.n && C.created; i++) swf_set(W.p, C.pin[i].clip, \"_visible\", swf_bool(0));\n    kes_local_open();\n"
         "    C.map = local ? \"WorldMap.LocalMapMenu.IconDisplay\" : \"WorldMap\";\n", 1),
        ("    select_pin(best);\n", "    select_pin(best);\n    kes_map_cross(W.ctx->map_shown, best >= 0);\n", 1),
    ],
    "ui/ui_map_fog.c": [("ty = width * 9.f / 16.f / OSK_LOCAL_MAP_FOG_H;", "ty = width / kes_aspect() / OSK_LOCAL_MAP_FOG_H;", 1)],
    "gfx/vita/gfx_localmap.c": [
        ("        if (gfx_mem_alloc(size, 256, GFX_POOL_CDRAM, m) < 0 &&", "        if (gfx_mem_alloc(size, 256, GFX_POOL_CDRAM | KES_TEX, m) < 0 &&", 1),
        ("#define LM_W 640\n#define LM_H 368\n", "#define LM_W kes_local_size(0)\n#define LM_H kes_local_size(1)\n", 1),
        ("sceGxmSetViewport(g_gfx.ctx, LM_W / 2, LM_W / 2, LM_H / 2, -LM_H / 2, 0.0f, 1.0f);",
         "sceGxmSetViewport(g_gfx.ctx, LM_W * 0.5f, LM_W * 0.5f, LM_H * 0.5f, LM_H * -0.5f, 0.0f, 1.0f);", 1),
        ("    return picture(LOCAL, view, list);\n", "    return picture(LOCAL, view, !L.pic[LOCAL].image || kes_local_fresh() ? list : NULL);\n", 1),
    ],
    # the buttons (kes_pad.h)
    "ui/ui.c": [
        ('void osk_ui_controls_defaults(u32 out_binds[OSK_ACT_ALL]) {\n    if (!out_binds) return;',
         'void kes_controls_vita(u32 out_binds[OSK_ACT_ALL]) {\n    if (!out_binds) return;', 1),
        ('static void default_binds(OskUiSettings *s) {\n',
         'void osk_ui_controls_defaults(u32 out_binds[OSK_ACT_ALL]) {\n    if (!out_binds) return;\n    kes_controls_vita(out_binds);\n    if (kes_xbox()) kes_binds_xbox(out_binds);\n}\nvoid kes_controls_fit(OskUiSettings *s) { /* to the layout there is now */\n    u32 vita[OSK_ACT_ALL], b[OSK_ACT_ALL];\n    kes_controls_vita(vita);\n    for (int i = 0; i < OSK_ACT_ALL; i++) b[i] = *bind_of(s, i);\n    kes_binds_fit(b, vita);\n    for (int i = 0; i < OSK_ACT_ALL; i++) *bind_of(s, i) = b[i];\n}\nstatic void default_binds(OskUiSettings *s) {\n', 1),
        ("const char *osk_ui_controls_button_name(u32 vita_btn) {\n", "const char *osk_ui_controls_button_name(u32 vita_btn) {\n    return kes_button_picture(vita_btn);\n", 1),
        ('    s.swap_sticks = s.swap_sticks != 0;\n    U.settings = s;\n',
         '    s.swap_sticks = s.swap_sticks != 0;\n    kes_controls_fit(&s);\n    U.settings = s;\n', 1),
        ("    bit &= (u32)(-(s32)bit);\n", "    bit &= (u32)(-(s32)bit);\n    bit = kes_bind(bit);\n", 1),
        ('#include "ui/ui.h"\n', '#include "ui/ui.h"\n#include "game/settings.h"\n', 1),
    ],
    "ui/ui_help.c": [
        ('static const char *button_word(u32 b) {\n',
         'void kes_controls_vita(u32 out_binds[OSK_ACT_ALL]);\nstatic const char *button_word(u32 b) {\n    if (kes_xbox()) return kes_button_word(b);\n', 1),
        ('return "X"; /* the menus\' keys', "return kes_button_word(OSK_BTN_CROSS); /* the menus' keys", 1),
        ("    for (u32 i = 0; i < OSK_ARRAY_COUNT(k_fixed); i++)\n        if (strlen(k_fixed[i][0])",
         "    if (kes_control_word(t, n)) return kes_control_word(t, n);\n    for (u32 i = 0; i < OSK_ARRAY_COUNT(k_fixed); i++)\n        if (strlen(k_fixed[i][0])", 1),
        ('    osk_ui_controls_defaults(plain);\n    for (int i = 0; i < OSK_ACT_ALL; i++) all |= plain[i] | osk_ui_controls_button(i);\n    in->buttons &= ~all, in->pressed &= ~all;\n    for (int i = 0; i < OSK_ACT_ALL; i++) {\n',
         '    kes_controls_vita(plain);\n    const int acts = kes_xbox() ? 0 : OSK_ACT_ALL;\n    if (!acts) {\n        u32 own[OSK_ACT_ALL];\n        for (int i = 0; i < OSK_ACT_ALL; i++) {\n            own[i] = osk_ui_controls_button(i);\n            if (i >= OSK_ACT_COUNT) plain[i] = more[i - OSK_ACT_COUNT];\n        }\n        kes_play(&in->buttons, &in->pressed, own, plain);\n    }\n    for (int i = 0; i < acts; i++) all |= plain[i] | osk_ui_controls_button(i);\n    in->buttons &= ~all, in->pressed &= ~all;\n    for (int i = 0; i < acts; i++) {\n', 1),
    ],
    "ui/ui_swf_journal.c": [
        ('    OPT_SHADOWS, OPT_MODE, OPT_FPS, OPT_MOUNTAINS, OPT_CLOUDS\n',
         '    OPT_SHADOWS, OPT_MODE, OPT_FPS, OPT_MOUNTAINS, OPT_CLOUDS, OPT_KES_PAD, OPT_KES_SWAP, OPT_KES_LEVEL, OPT_KES_CAP\n', 1),
        ('    case OPT_SHADOWS: return !s->no_shadows;\n',
         '    case OPT_SHADOWS: return !s->no_shadows;\n    case OPT_KES_PAD: return !kes_xbox();\n    case OPT_KES_SWAP: return kes_swapped();\n    case OPT_KES_LEVEL: return (double)kes_level() / KES_LEVELS;\n    case OPT_KES_CAP: return kes_cap_row();\n', 1),
        ('    case OPT_SHADOWS: s->no_shadows = v == 0; break;\n',
         '    case OPT_SHADOWS: s->no_shadows = v == 0; break;\n    case OPT_KES_SWAP: kes_swapped_set(v != 0); break;\n    case OPT_KES_LEVEL: kes_level_set((int)(f * KES_LEVELS + 0.5f)); break;\n    case OPT_KES_CAP: kes_cap_row_set((int)v); break;\n    case OPT_KES_PAD: {\n        kes_xbox_set(v == 0);\n        kes_controls_fit(s);\n        SwfVal plat[2] = {swf_num(3), swf_bool(0)};\n        swfm_call(J ".SetPlatform", 2, plat);\n        break;\n    }\n', 1),
        ('static f32 clamp01(f32 v)',
         'void kes_controls_fit(OskUiSettings *s); /* ui.c */\nstatic f32 clamp01(f32 v)', 1),
        ("        options(a0);\n", "        options(a0);\n        ensure_opt(a0, \"PlayStation Buttons\", 2, OPT_KES_PAD, 0);\n        ensure_opt(a0, \"Swap A/B and X/Y\", 2, OPT_KES_SWAP, 0);\n", 1),
        # instead of the engine's three modes, two of which are places on the slider
        ('    static const char *const mode[] = {"Visuals", "Performance", "Battery"};\n    ensure_opt(list, "FPS Counter", 2, OPT_FPS, 0);\n    ensure_steps(list, "Graphics Mode", mode, OSK_ARRAY_COUNT(mode), OPT_MODE, 1);\n',
         '    static const char *const cap[] = {"Automatic", "30 FPS", "40 FPS", "Steady 60 FPS", "Unlimited"};\n    ensure_opt(list, "Graphics Quality", 0, OPT_KES_LEVEL, (double)KES_LEVEL / KES_LEVELS);\n    ensure_steps(list, "Frame Rate Limit", cap, OSK_ARRAY_COUNT(cap), OPT_KES_CAP, 0);\n    ensure_opt(list, "FPS Counter", 2, OPT_FPS, 0);\n', 1),
        ('return i == (osk_ui_settings()->swap_sticks != 0) ? "PS3_LS" : "PS3_RS"; }',
         'const int left = i == (osk_ui_settings()->swap_sticks != 0); return kes_xbox() ? (left ? "360_LS" : "360_RS") : left ? "PS3_LS" : "PS3_RS"; }', 1),
        ('osk_ui_controls_remap(J_.remap_action, pressed)',
         'osk_ui_controls_remap(J_.remap_action, kes_pad_pressed(pressed))', 1),
    ],
    "ui/ui_swf_skills.c": [ # its sky, piece by piece
        ('snprintf(req, sizeof req, "Press Triangle to make Legendary")', 'snprintf(req, sizeof req, "Press %s to make Legendary", kes_button_word(OSK_BTN_TRIANGLE))', 1),
        ("fmaxf(y[2], y[3]) < 0 || fminf(y[0], y[1]) > 544)", "fmaxf(y[2], y[3]) < 272.f - 0.5f * kes_ui_height() || fminf(y[0], y[1]) > 272.f + 0.5f * kes_ui_height())", 1),
    ],
    "gfx/vita/gfx_text.c": [
        ("gfx_mem_alloc(ATLAS_W * ATLAS_H * 4, 256, GFX_POOL_CDRAM, &s_atlas_mem)", "gfx_mem_alloc(ATLAS_W * ATLAS_H * 4, 256, GFX_POOL_CDRAM | KES_TEX, &s_atlas_mem)", 1),
        ("gfx_mem_alloc(stride * h * bpp, 256, GFX_POOL_MAIN, m) < 0 &&", "gfx_mem_alloc(stride * h * bpp, 256, GFX_POOL_MAIN | KES_TEX, m) < 0 &&", 1),
        ("gfx_mem_alloc(size, 256, GFX_POOL_MAIN, m) < 0 &&", "gfx_mem_alloc(size, 256, GFX_POOL_MAIN | KES_TEX, m) < 0 &&", 1),
        ("gfx_mem_alloc(stride * h * bpp, 256, GFX_POOL_CDRAM, m) < 0)\n        return -1;\n", "gfx_mem_alloc(stride * h * bpp, 256, GFX_POOL_CDRAM, m) < 0)\n        return kes_no_room(stride * h * bpp), -1;\n", 1),
        ("gfx_mem_alloc(size, 256, GFX_POOL_CDRAM, m) < 0) return -1;\n", "gfx_mem_alloc(size, 256, GFX_POOL_CDRAM, m) < 0) return kes_no_room(size), -1;\n", 1),
        # behind the menus: the chip makes it (kes_backdrop), darker already; in the original it is there at once
        ("    else if (soft && BD.in < 1.f) BD.in = fminf(1.f, BD.in + 0.125f);\n", "    else if (soft) BD.in = 1.f;\n", 1),
        ("    const u32 l = 255u - (u32)(38.f * BD.in), one =", "    const u32 l = 255u, one =", 1),
        ("    const u32 f = g_gfx.front, w = g_gfx.disp_w[f], h = g_gfx.disp_h[f], stride = g_gfx.disp_stride[f];\n    { /* depth first",
         "    const u32 f = g_gfx.front, w = g_gfx.disp_w[f], h = g_gfx.disp_h[f], stride = g_gfx.disp_stride[f];\n"
         "    const int kes = kes_backdrop(g_gfx.disp_mem[f].ptr, g_gfx.depth_mem.ptr, s_ui_mem[BD.img].ptr, z_near, z_far);\n"
         "    if (kes == 2) return 1; /* one more picture */\n"
         "    if (kes == 1) {\n"
         "        BD.ready = 1, BD.stage = 5, BD.row = 0, BD.in = 0.f;\n"
         "        GFX_LOGI(\"backdrop: made in %u us\", (unsigned)(gfx_time_us() - t0));\n"
         "        return 0;\n"
         "    }\n"
         "    return -1; /* (the world goes on behind it) */\n"
         "    { /* depth first", 1),
        ("#define MAX_TEXT_QUADS 3072", "#define MAX_TEXT_QUADS 4096", 1), # a letter is three with its shadow: a message over a full menu broke off
        ("    s_quad_img[s_quads] = s_cur_img;\n", "    kes_place(&v[0].x, sizeof *v, s_cur_img && s_cur_img == gfx_localmap_image());\n    s_quad_img[s_quads] = s_cur_img;\n", 1),
        ("        v[at[i]].add = add & 0xFFFFFFu;\n    }\n", "        v[at[i]].add = add & 0xFFFFFFu;\n    }\n    kes_place(&v[0].x, sizeof *v, image && image == gfx_localmap_image());\n", 1),
        ("{2.0f / GFX_W, -2.0f / GFX_H, -1.0f, 1.0f}", "{2.0f / GFX_W, -2.0f / kes_ui_height(), -1.0f, 1.0f}", 1),
        ("(TextVertex){0.f, GFX_H, 0.f, 1.f, c, 0}", "(TextVertex){0.f, kes_ui_height(), 0.f, 1.f, c, 0}", 1),
        ("(TextVertex){GFX_W, GFX_H, 1.f, 1.f, c, 0}", "(TextVertex){GFX_W, kes_ui_height(), 1.f, 1.f, c, 0}", 1),
    ],
}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--engine", type=pathlib.Path, help="OpenSK-Vita's engine/")
    ap.add_argument("--out", type=pathlib.Path)
    ap.add_argument("--list", action="store_true", help="only print the files' names")
    a = ap.parse_args()
    if a.list:
        print(";".join(FILES), end="")
        return
    for name, changes in FILES.items():
        text = (a.engine / name).read_text(encoding="utf-8")
        for old, new, times in changes:
            if old is END:
                text += new
                continue
            if text.count(old) != times:
                raise SystemExit("%s: '%s' is there %d times, not %d: another version of OpenSK-Vita?" % (name, old.strip(), text.count(old), times))
            text = text.replace(old, new)
        out = a.out / name
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text('#include "kes_screen.h"\n#line 1 "%s"\n' % name + text, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
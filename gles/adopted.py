"""Fixes by other players that OpenSK-Vita has been offered but not taken in yet (github.com/j-w-i/OpenSK-Vita/pull/NUMBER), all MIT
as the engine is. screen.py puts them on top of its own changes; take one out here once an OpenSK-Vita release has it."""

ADOPTED = [
    # draugr stay in their coffins until they are up; blows from the front reach no further than the arm and the weapon; a claw door is silent again once it is open
    ("182", "RedVelvetSky", {
        "actor/actor.c": [
            ('        cev(a, OSK_ACTOR_CEV_SEARCH_END, 0, NULL);\n        return 0;\n    }\n',
             '        cev(a, OSK_ACTOR_CEV_SEARCH_END, 0, NULL);\n        return 0;\n    }\n    if (riding_clip(a)) return 0; /* who lies in wait goes nowhere before it is up (draugr came gliding out of their coffins, lying) */\n'),
        ],
        "app/app.c": [
            ('static void cb_named_sound(const char *name, const f32 *at) {\n',
             'static OskVoice cb_named_sound(const char *name, const f32 *at) {\n'),
            ('    (void)v;\n',
             '    return v;\n'),
            ("        f32 rr = c->reach + CB.caps[i].radius + 60.f; /* T-CHARS4: from the body surface (a dragon's root is mid-body) */\n",
             "        f32 rr = c->reach + CB.caps[i].radius + (CB.cap_dragon[i] ? 60.f : 24.f); /* T-CHARS4: from the body surface (a dragon's root is mid-body); 24: the player's own */\n"),
        ],
        "app/app_props.inc.h": [
            ('    p->ref = ref;\n    return p;\n}\n',
             '    p->ref = ref;\n    return p;\n}\nstatic struct { u32 ref, name; OskVoice voice; } s_prop_sounds[16]; /* those still heard, for the clip\'s "SoundStop." */\n'),
            ('static void wprops_reset(void) {\n',
             'static void wprops_reset(void) {\n    for (u32 k = 0; k < OSK_ARRAY_COUNT(s_prop_sounds); k++) {\n        if (s_prop_sounds[k].voice) osk_audio_stop(s_prop_sounds[k].voice, 0.f);\n        s_prop_sounds[k].voice = 0;\n    }\n'),
            ('    if (DR.phase == OSK_APP_TRANSITION_NONE && osk_world_ref_matrix(ref, m)) cb_named_sound(name, (const f32[3]){m[3], m[7], m[11]});\n',
             "    if (DR.phase != OSK_APP_TRANSITION_NONE || !osk_world_ref_matrix(ref, m)) return;\n    const OskVoice v = cb_named_sound(name, (const f32[3]){m[3], m[7], m[11]});\n    for (u32 i = 0; v && i < OSK_ARRAY_COUNT(s_prop_sounds); i++) {\n        const int st = osk_audio_voice_state(s_prop_sounds[i].voice);\n        if (st == OSK_VOICE_PENDING || st == OSK_VOICE_PLAYING) continue;\n        s_prop_sounds[i].ref = ref, s_prop_sounds[i].name = (u32)osk_path_key(name), s_prop_sounds[i].voice = v;\n        return;\n    }\n}\nstatic void prop_sound_stop(u32 ref, const char *name) { /* (a claw door's grinding is a loop: it went on for good) */\n    for (u32 i = 0; i < OSK_ARRAY_COUNT(s_prop_sounds); i++) {\n        if (!s_prop_sounds[i].voice || s_prop_sounds[i].ref != ref || s_prop_sounds[i].name != (u32)osk_path_key(name)) continue;\n        osk_audio_stop(s_prop_sounds[i].voice, 0.3f), s_prop_sounds[i].voice = 0;\n    }\n"),
            ('    if (snd && !(p && p->flags & WPROP_HUSH)) prop_sound(ref, snd);\n',
             '    if (snd && !(p && p->flags & WPROP_HUSH)) prop_sound(ref, snd);\n    if (!strncmp(event, "SoundStop.", 10)) prop_sound_stop(ref, event + 10);\n'),
        ],
    }),
    # the lockpick turns about its place in the keyhole
    ("185", "Andiweli", {
        "ui/ui_model.c": [
            ('#define PICK_AT_X 14.5f /* the pick turns about this (and z 0) */\n',
             '#define PICK_AT_X 14.52f /* the pick turns about this, where its node (LockPick01) is in its clips: in the round of the keyhole */\n#define PICK_AT_Z 7.36f\n'),
            ('    const f32 turn[12] = {k, 0, s, PICK_AT_X * (1 - k), 0, 1, 0, 0, -s, 0, k, PICK_AT_X * s};\n',
             '    const f32 turn[12] = {k, 0, s, PICK_AT_X * (1 - k) - PICK_AT_Z * s, 0, 1, 0, 0, -s, 0, k, PICK_AT_Z * (1 - k) + PICK_AT_X * s};\n'),
        ],
    }),
    # the dead lie there when a room comes into view: no longer standing first and then falling
    ("187", "Andiweli", {
        "actor/actor.c": [
            ('#define RAG_RUSH_STEPS 1      /* 1/30 s steps per frame for an unseen pre-placed corpse (settles in <1 s inside 6 s hide window) */\n',
             '#define RAG_RUSH_STEPS 1      /* 1/30 s steps per frame for an unseen pre-placed corpse */\n#define RAG_CURTAIN_STEPS 6   /* the same behind a loading screen, where MAX_RAGS of them fall at once */\n#define RAG_HIDE_S 30.f       /* a corpse not laid out by then is shown as it is (each takes about 90 frames, two at a time) */\n#define RAG_NEAR 3000.f       /* the loading screen waits for the corpses within this */\n'),
            ('    u8 rag_used[MAX_RAGS];\n',
             '    u8 rag_used[MAX_RAGS];\n    u8 curtain;                    /* a loading screen hides everything */\n'),
            ('    S->rag_n = (u8)n;\n}\n\n',
             '    S->rag_n = (u8)n;\n}\n\n/* Dead when it got here and not down yet: nobody is to see it fall (one without a ragdoll lies there at once). */\nstatic int rag_unseen(const Actor *a) { return a->rag_placed && !a->collapse && a->rag < RAG_LANDED && a->rag_wait < RAG_HIDE_S; }\n\n'),
            ('    if (a->rag_placed && used >= RAG_RUSH) return 0;\n',
             '    if (a->rag_placed && used >= (G.curtain ? MAX_RAGS : RAG_RUSH)) return 0;\n    if (a->rag_placed && G.curtain && !solid_here(a->pos[0], a->pos[1])) return 0; /* (a slow card: what is under it so far need not be the floor) */\n'),
            ('            for (u32 n = a->rag_placed ? RAG_RUSH_STEPS : 1; n && a->rag == RAG_FALLS; n--) {\n',
             '            for (u32 n = !a->rag_placed ? 1 : G.curtain ? RAG_CURTAIN_STEPS : RAG_RUSH_STEPS; n && a->rag == RAG_FALLS; n--) {\n'),
            ('/* People who came with the place and wait for the clips of the seat or bed they are in: the loading screen waits with them. */\n',
             '/* People who came with the place and wait for the clips of the seat or bed they are in: the loading screen waits with them. */\nvoid osk_actors_set_curtain(int down) { G.curtain = down != 0; }\n'),
            ('        n += a->active && a->fresh_t > 0.f && a->fresh_tried & 8 && a->furn_state == FS_NONE;\n',
             '        n += a->active && a->fresh_t > 0.f && a->fresh_tried & 8 && a->furn_state == FS_NONE;\n        n += a->active && rag_unseen(a) && a->dist < RAG_NEAR;\n'),
            ('        if (a->rag_placed && a->rag < RAG_LANDED && a->rag_wait < 6.f) a->visible = 0, a->rag_wait += dt;\n',
             '        if (rag_unseen(a)) a->visible = 0, a->rag_wait += G.curtain ? 0.f : dt;\n'),
            ('        a->shadow_near = (u8)(!v->interior && v->sun_dir[2] > 0.05f && a->dist < 1800.f &&\n',
             '        a->shadow_near = (u8)(!v->interior && !rag_unseen(a) && v->sun_dir[2] > 0.05f && a->dist < 1800.f &&\n'),
        ],
        "app/app.c": [
            ('    osk_actors_set_solid(solid_about(about) ? about : NULL);\n',
             '    osk_actors_set_solid(solid_about(about) ? about : NULL);\n    void osk_actors_set_curtain(int down);\n    osk_actors_set_curtain(DR.phase == OSK_APP_TRANSITION_LOADING);\n'),
        ],
    }),
    # the claw is seen in a claw door only while it is used
    ("188", "Andiweli", {
        "app/app_props.inc.h": [
            ('#include "app/prop_graph.h"\n',
             '#include "app/prop_graph.h"\n#include "world_prop_claw.h"\n'),
            ('        if (mem && (havok ? osk_prop_havok_build(project, s.passable, mem, n) : own ? prop_clip_build(&s, mem, n) : osk_prop_anim_from_door(mem, n, &door, s.door_key)) != n) free(mem), mem = NULL, n = 0;\n',
             '        if (mem && (havok ? osk_prop_havok_build(project, s.passable, mem, n) : own ? prop_clip_build(&s, mem, n) : osk_prop_anim_from_door(mem, n, &door, s.door_key)) != n) free(mem), mem = NULL, n = 0;\n        if (havok) mem = osk_prop_claw(mem, &n, project);\n'),
        ],
        "asset/resource.c": [
            ('#include "asset/cart_wheels.h"\n',
             '#include "asset/cart_wheels.h"\n#include "claw_door.h"\n'),
            ('    osk_cart_wheels_split(s->key, pl, size);\n    if (size >= sizeof(OskMeshHeader)) {\n',
             '    osk_cart_wheels_split(s->key, pl, size);\n    if (size >= sizeof(OskMeshHeader)) {\n        osk_claw_door_split(s->key, pl, size);\n'),
            ('    static const u16 want_type[OSK_RES_TYPE_COUNT] = {OSK_ASSET_MESH, OSK_ASSET_TEXTURE, OSK_ASSET_TERRAIN};\n',
             "    static const u16 want_type[OSK_RES_TYPE_COUNT] = {OSK_ASSET_MESH, OSK_ASSET_TEXTURE, OSK_ASSET_TERRAIN};\n    if (!e && s->type == OSK_RES_MESH) e = osk_assets_find(osk_claw_source(s->key), &pak); /* (a claw door's claw is a part of its keyhole) */\n"),
        ],
    }),
]

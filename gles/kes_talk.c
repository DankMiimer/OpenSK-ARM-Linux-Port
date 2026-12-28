/* People who are near each other have a talk: the merchants of Whiterun, two guards, a drinker and the innkeeper, a child and a dog.
 * The game has some 800 such talks. Its story manager picks one that suits the two and the place when it hears that they met (its
 * event 'ADIA'); the engine has the event and all that follows, but nobody told it of such a meeting. This does, as the game does:
 * everybody thinks of it every 10 to 30 seconds and does it one time in ten, with somebody within 500 units, not with the same one
 * again for two minutes (fAISocialTimerForConversationsMin / Max, fAISocialchanceForConversation,
 * fAISocialRadiusToTriggerConversation, fAItalktosameNPCTimer), if what they are about has "Random conversations" ticked.
 * KES_TALK: the chance in percent, 0 = nobody does. */
#include "actor/actor.h"
#include "core/log.h"
#include "dialogue/dialogue.h"
#include "quest/quest.h"
#include <math.h>
#include <osk/packages.h>
#include <osk/records_ai.h>
#include <string.h>

int kes_env(const char *name, int otherwise);
void kes_talk(u32 ref, f32 clock, f32 chance, f32 when);

#include "kes_talk.inc.h"
static int has(const u32 *l, u32 n, u32 form) { /* (in order) */
    for (u32 a = 0; a < n;) {
        const u32 m = (a + n) / 2;
        if (l[m] == form) return 1;
        if (l[m] < form) a = m + 1;
        else n = m;
    }
    return 0;
}
#define HAS(l, form) has(l, sizeof(l) / sizeof *(l), form)

/* Whether what it is about leaves room for a talk. */
static int open_to_talk(OskQuestSys *qs, u32 ref) {
    OskQuestAiDirective d;
    OskActorSimInfo at;
    const int led = osk_quest_ai_directive(qs, ref, &d) && d.kind != OSK_QAI_DIR_NONE, day = osk_actors_sim_info(ref, &at);
    const u32 package = led ? d.package : day ? at.package : 0;
    if (!package) return 1; /* it stays where it was placed */
    if (HAS(kSilent, package)) return 0;
    if (day && at.package == package) return at.proc == OSK_PROC_SANDBOX || at.proc == OSK_PROC_EAT || HAS(kOpen, package);
    return d.proc == OSK_AIPROC_SANDBOX || d.proc == OSK_AIPROC_EAT || HAS(kOpen, package);
}
static int free_to_talk(OskQuestSys *qs, const OskActorState *a) {
    return a->loaded && !a->dead && !a->combat && !a->talking && a->rests < 2 && !osk_dialogue_speaking(a->ref_id) && !osk_quest_actor_in_scene(qs, a->ref_id);
}

#define PEOPLE 128
#define PAIRS 32
#define AGAIN 120.f
static struct { u32 ref; f32 next; } s_due[PEOPLE];
static struct { u32 a, b; f32 at; } s_met[PAIRS];
static u32 s_nmet;
static int met_lately(u32 a, u32 b, f32 clock) {
    for (u32 i = 0; i < PAIRS; i++)
        if (((s_met[i].a == a && s_met[i].b == b) || (s_met[i].a == b && s_met[i].b == a)) && clock >= s_met[i].at && clock < s_met[i].at + AGAIN) return 1;
    return 0;
}

/* One of those near the player, awake and at peace, has its turn. clock: seconds; chance, when: 0 to 1, thrown for it. */
void kes_talk(u32 ref, f32 clock, f32 chance, f32 when) {
    static int percent = -1;
    if (percent < 0) percent = kes_env("KES_TALK", 10);
    OskQuestSys *qs = percent > 0 ? osk_quest_app_sys() : NULL;
    if (!qs) return;
    u32 i = ref * 2654435761u >> 25, n = 0; /* (its place, or the first one free after it) */
    while (n < PEOPLE && s_due[i].ref && s_due[i].ref != ref && clock < s_due[i].next + 60.f && clock > s_due[i].next - 60.f) i = (i + 1) % PEOPLE, n++;
    const f32 next = clock + 10.f + 20.f * when;
    if (s_due[i].ref != ref || s_due[i].next > next + 30.f) { s_due[i].ref = ref, s_due[i].next = next; return; } /* new here, or the clock began again */
    if (clock < s_due[i].next) return;
    s_due[i].next = next;
    if (chance * 100.f >= (f32)percent) return;
    static OskActorState all[64];
    const u32 count = osk_actors_list(all, 64);
    const OskActorState *me = NULL, *who = NULL;
    for (u32 k = 0; k < count && !me; k++) if (all[k].ref_id == ref) me = &all[k];
    if (!me || !free_to_talk(qs, me) || !open_to_talk(qs, ref)) return;
    u32 near = 0;
    for (u32 k = 0; k < count; k++) { /* one of them, each as likely */
        const OskActorState *o = &all[k];
        const f32 dx = o->pos[0] - me->pos[0], dy = o->pos[1] - me->pos[1], dz = o->pos[2] - me->pos[2];
        if (o == me || dx * dx + dy * dy >= 500.f * 500.f || fabsf(dz) > 128.f /* (another floor) */ || met_lately(ref, o->ref_id, clock)) continue;
        if (!free_to_talk(qs, o) || !open_to_talk(qs, o->ref_id)) continue;
        near++;
        when = when * 7919.f + 0.137f, when -= floorf(when);
        if (when * (f32)near < 1.f) who = o;
    }
    if (!who || !osk_quest_story_dialogue(qs, osk_quest_player_location(qs), ref, who->ref_id)) return;
    s_met[s_nmet].a = ref, s_met[s_nmet].b = who->ref_id, s_met[s_nmet].at = clock;
    s_nmet = (s_nmet + 1) % PAIRS;
    OSK_LOGI("talk: %s (%08x) and %s (%08x)", osk_quest_ref_name(qs, ref), (unsigned)ref, osk_quest_ref_name(qs, who->ref_id), (unsigned)who->ref_id);
}

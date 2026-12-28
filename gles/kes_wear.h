/* What people wear follows what they have, as in Skyrim. OpenSK-Vita dresses somebody once, as they come into sight, by their
 * record: a body that was looted kept its clothes on, a follower never put on (or took up) what they were given, a mannequin stood
 * there bare, and an outfit a script gives (Delphine's armour, a prisoner's rags) was only noted.
 *   inventory/loot.c   what is different in somebody's things from what they came with (kes_wear_loot.inc.h)
 *   inventory/dress.c  the clothes and arms that makes (kes_wear_dress.inc.h)
 *   app/people.c       whose clothes, by which rule (kes_wear_people.inc.h)
 *   actor/actor.c      off with the old meshes, on with the new (kes_wear_actor.inc.h) */
#ifndef KES_WEAR_H
#define KES_WEAR_H
#include <osk/types.h>

struct OskActorPerson;
struct OskDressWho;
struct OskDress;
struct OskQuestSys;
struct OskInventory;

/* loot.c. A number for all that somebody has now, 0 = nobody has looked yet: it is what they came with. */
u32 kes_things_mark(u32 ref);
typedef struct KesThing { u32 form; s32 was, now; } KesThing; /* the item's own record, how many they came with, how many there are */
u32 kes_things_changed(u32 ref, KesThing *out, u32 cap);      /* weapons, armour and ammunition only */
int kes_things_gone(u32 ref, u32 form);                      /* somebody has gone through their things, and this is not among them */
u32 kes_outfit_roll(u32 outfit, u32 ref, u32 level, u32 *form, u32 cap); /* an OTFT's pieces for somebody */

/* dress.c. The pieces in this order (what comes first keeps its place); arms: of `things` (0: what it holds stays as it is). */
void kes_dress(const struct OskDressWho *w, const u32 *piece, u32 pieces, const u32 *things, u32 nthings, int arms, struct OskDress *o);

/* quest_more.c. What scripts put on somebody (on 1) or took off (on 0): Actor.EquipItem, UnequipItem. */
u32 kes_script_wear(const struct OskQuestSys *qs, u32 ref, int on, u32 *item, u32 cap);

/* people.c */
#define KES_WEAR_CLOTHES 1u /* other clothes than their record's */
#define KES_WEAR_ARMS 2u    /* other weapons, another shield */
u32 kes_wear_over(u32 ref, const struct OskDressWho *w, struct OskDress *d);
u32 kes_wear_mark(u32 ref); /* a number for all that decides it, but what scripts put on */
/* A script's outfit is among their things instead of the one they had: as they are first looked at, and when it changes (old: the
 * script's before, 0 their record's). */
void kes_outfit_into(u32 ref, struct OskInventory *inv, u32 old, u32 now);
void kes_outfit_set(u32 ref, u32 old, u32 now);
int kes_wear_any(u32 ref);  /* is anything not as their record has it? */
/* All they wear and hold now (its npc, traits: untouched). Returns KES_WEAR_*, what of it is not as their record has it, and the
 * highest bit; 0 = not somebody it can tell that of. */
u32 kes_wear_ask(u32 ref, u32 npc, const u32 skin[4] /* race, armour race, female, weight as f32 bits */, struct OskActorPerson *out);

/* actor.c, once a frame before the people move. Who has new arms or clothes since is told by kes_wear_next (0: nobody). */
void kes_wear_step(f32 dt);
u32 kes_wear_next(void);
#endif

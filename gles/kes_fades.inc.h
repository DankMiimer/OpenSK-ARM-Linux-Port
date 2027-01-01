/* Included by the changed copy of actor/actor.c: over how long people go into a clip of theirs and out of it. The engine takes
 * FADE_TIME for all of them. In the original each transition of the behaviour graph (mt_behavior) has a time of its own: a hand
 * that waves 0.2 s, somebody who sits down on a ledge a whole one, a drinker from one pose into the next two.
 * in: from standing. next: from another clip of the same idle. out: back to standing. Numbers into kKesFadeS. */
static const f32 kKesFadeS[] = {0.f, 0.033f, 0.2f, 0.3f, 0.5f, 1.f, 2.f, 3.f, 0.1f, 0.4f, 0.6f, 1.5f, 4.f};
static const struct { u8 in, next, out; const char *clips; } kKesFades[] = {
    {0, 0, 2, "mt_idlelounge"},
    {0, 0, 5, "ritualspell_ready staticpose staticposeb staticposec"},
    {1, 0, 2, "nocturnalrisingpool_enter"},
    {1, 1, 2, "altar_leftidle idlecoffin_idle mt_wounded_02exit"},
    {1, 1, 3, "db_astrididle"},
    {1, 2, 2, "idlecoffin_exit mt_boyritualstand"},
    {1, 2, 4, "mt_flinch"},
    {1, 4, 2, "altar_leftexit tg_statueexit"},
    {2, 2, 2, "animobjectchairdrinkingidlestart animobjectchairdrinkingidlevar1 animobjectchairdrinkingidlevar2 animobjectchaireatingidlestart "
              "animobjectchaireatingidlevar1 animobjectchaireatingidlevar2 animobjectchoploop animobjectcounterarmexit animobjectcounterarmtoright "
              "animobjectcounterenter animobjectcounterexit animobjectcounteridlearmsloopright animobjectcounteridleloopright aoexecutioneeidle "
              "aohammerenter aohammerloop aohammerwallenter bed_leftenter bed_leftexit bed_leftquickexit bed_leftsleep bed_rightenter bed_rightexit "
              "bed_rightquickexit bed_rightsleep bedroll_frontenter bedroll_frontquickexit bedroll_leftenter bedroll_leftquickexit bedroll_rightenter "
              "bedroll_rightquickexit blacksmithanvilenter blacksmithforgediscard blacksmithforgehammer blacksmithsharpeningwheelenter "
              "blacksmithsharpeningwheelexit blacksmithsharpeningwheelspin carttraveldriverexit chair_basevar1tobasevar2 chair_basevar1tocrossedvar1 "
              "chair_basevar1tocrossedvar2 chair_basevar1tolookdown chair_frontexit chair_idlearmscrossedvar1 chair_idlearmscrossedvar2 "
              "chair_idlebasevar1 chair_idlebasevar2 chair_idlelookdown chair_leftenter chair_leftexit chair_rightenter chair_rightexit hideexit "
              "idlechairgive idlecowerenter idlecowerexit idlecoweridle idledrinkfromfountain idlelaydown_enter idlelaydown_exit idleleantable_enter "
              "idlesitledge_exit mt_idleloungestand mt_leverfloorpull npc_turnleft180 npc_turnleft90 npc_turnright180 npc_turnright90 "
              "npc_turntowalkleft180 npc_turntowalkleft90 npc_turntowalkright180 npc_turntowalkright90 railleanexit railleanidle sneak_turnleft180 "
              "sneak_turnright180 stoolbackexit tablebackexit tg03meadbarrelexit vampire_feed_bedleft vampire_feed_bedright "
              "vampire_feed_bedrollleft_kneeling vampire_feed_bedrollright_kneeling webidlealerted webidlebase webidlebreathing webidleexit "
              "webidleexitqkturn webidlethrashshort webidlethrashshort2"},
    {2, 2, 3, "bump_backward bump_forward bump_left bump_right idledrunk_turnl idledrunk_turnr offsetmq201drinkr sneak_turnleft60 sneak_turnright60 "
              "sneakrun_backward sneakrun_bckwrdleft sneakrun_bckwrdright sneakrun_forward sneakrun_frwrdleft sneakrun_frwrdright sneakrun_left "
              "sneakrun_right sneakwalk_bckward sneakwalk_bckwrdleft sneakwalk_bckwrdright sneakwalk_forward sneakwalk_frwrdright sneakwalk_fwrwrdleft "
              "sneakwalk_left sneakwalk_right"},
    {2, 2, 4, "mt_runforwardcamerabob mt_walkforwardcamerabob"},
    {2, 2, 5, "combatidlea combatidleb idlecleansword idleexamine idlegive idlehoe idlelaugh idlelookfar idlemagic_01 idlepickup_ground idlepray "
              "idlesleepnod idlestudy_enter idletake idlewarmarms idlewave idlewipebrow mq201party_holdingdrinktray mt_activatedoor mt_activatepickup "
              "mt_activatepickuplow mt_beggaridle mt_beggarstand mt_doorbang mt_lockpick mt_pointclose mt_pointfar_01 mt_pointfar_02 mt_shackled_01 "
              "mt_shackled_02"},
    {2, 4, 2, "idlepickaxe_wall idleshackledexit wall_idlebackexit"},
    {2, 4, 3, "femalebodymorph mt_idle_skinny mt_idlemuscularoffset mt_turnright60"},
    {2, 4, 5, "idlenoteread"},
    {2, 6, 2, "chair_frontentervar1"},
    {2, 6, 5, "idlesell"},
    {3, 3, 3, "idledrunk mt_turnleft360 mt_turnright360 sneakmtidle"},
    {4, 2, 2, "hideidle"},
    {4, 4, 2, "animobjectchopstart animobjectcounterrighttoarm animobjectcounterwipelefttoright animobjectcounterwipeloopleft "
              "animobjectcounterwiperighttoleft aobarstooldrinkslam aobarstooldrinkslamvar1 aobarstoolidleplayer aobarstoolmugloop "
              "aobarstoolmugloopvar1 aobarstoolpassoutidle aobarstoolpassoutwake aobartabledrinkslam aobartabledrinkslamvar1 aobartableidleplayer "
              "aobartablemugloop aobartablemugloopvar1 aobartablepassoutidle aobartablepassoutwake aoboundkneesexit aoexecutioneeenter "
              "aoexecutionerchopplayerfall aoexecutionerchopplayerraiseaxe aoexecutionerchopplayerwait aoexecutionerenter aoexecutionguardchop "
              "aoexecutionguardenter aohammerexit aohammerwallexit aohammerwallloop bed_death bedroll_frontexit bedroll_frontsleep bedroll_leftexit "
              "bedroll_leftsleep bedroll_rightexit bedroll_rightsleep blacksmithforgeexit blacksmithforgetemper carttraveldriverenter "
              "carttraveldriveridle carttravelplayerenter carttravelplayerexit carttravelplayeridle chair_enterchildbasevar1 chair_enterchildleft "
              "chair_enterchildright chair_exitchildbasevar1 chair_exitchildleft chair_exitchildright chair_idlebasevar1shoulders "
              "chair_idlechildbasevar1 chair_soupidleeat craftingalchemybenchenter craftingalchemybenchtap craftingcookingpotenter "
              "craftingcookingpotspinenter craftingenchantingbenchenter craftingtanningenterb da02_boethiahpostenter da02_boethiahpostidle hideenter "
              "idleblessingkneel_enter idleblessingkneel_exit idleblessingkneel_loop idlebook_onepage idlebook_read idlebookdoublechecktable "
              "idlechairbook_onepage idlechairbook_pagesturn idlechairbook_read idlegreybeardmeditateentera idlegreybeardmeditateexita "
              "idlegreybeardmeditateidlea idlegreybeardmeditateidleb idlegreybeardmeditateidlec idlekneelenter idlekneelexit idlekneelidle "
              "idleleantable_exit idleleantable_point idlepickaxe_floorenter idlepickaxe_wallenter idlepickaxe_wallexit idlepraycrouched_enter "
              "idlepraycrouched_exit idlepraycrouched_loop idlepullchain idleshackled idlesit_crosslegged_enter idlesit_crosslegged_exit "
              "idlesitledge_enter idlewriteledgeridle idlewriteledgerwrite idlewritetablechairenter idlewritetablechairexit idlewritetablechairidle "
              "idlewritetablestandingenter idlewritetablestandingexit idlewritetablestandingidle mq201party_holdingdrinkr_drink mq203_esbernbookenter "
              "mq203_esbernbookexit mq206_felldirritualenter mq206_felldirritualexit mq206_felldirritualidlea mq206_felldirritualidleb "
              "mq206_felldirritualidlerecoil mt_boyritual mt_idle mt_wounded_01 mt_wounded_02 mt_wounded_03 searchingchest searchingtable "
              "sneak_npcturnleft90 sneak_npcturnright90 special_cornerpeekenter special_cornerpeekexit special_cornerpeekidle special_cornerpeekloop "
              "special_jarlchairenterwr special_jarlchairexitwr special_jarlchairidlewr stoolbackenter tablebackenter tg03meadbarrel "
              "tg03meadbarrelenter tg08_idle01 tg08_idle01_loop tg08_idle02 tg08_idle02_loop tg08_idle03 tg08_idle03_loop tg08_idle04 tg08_idle04_loop "
              "tg08_idle05 tg08_idle05_loop tg_statueidle01 tg_statueidle02 wall_idlebackenter wall_idlebackloop wall_soldier_idlearmscrossedexit "
              "wall_soldier_idlearmscrossedloop wall_soldier_idlearmscrossedtohandsonhips wall_soldier_idlebackenter wall_soldier_idlehandsonhipsexit "
              "wall_soldier_idlehandsonhipsloop wall_soldier_idlehandsonhipstoarmscrossed wall_soldier_idletoarmscrossed "
              "wall_soldier_idletohandsonhips webidleunalerted"},
    {4, 4, 3, "idledrunk_walk mq201party_holdingdrinkr_toasthold offsetboundstanding offsetcarrybasket offsetcarrybucket offsetcarrylog offsetcarrypot "
              "offsetflowerbasketalt offsetwoodposture t02_ascendfemaleidle t02_ascendmaleidle"},
    {4, 4, 4, "dialogueangrya dialogueangryb dialogueneutralexpressiveb dialogueneutralexpressivec dialogueneutralexpressived "
              "dialogueneutralexpressivee dialogueneutralexpressivef dialogueneutralexpressiveg dialogueneutralexpressiveh dialogueneutralexpressivei "
              "dialogueneutralexpressivej dialogueneutralexpressivek dialogueneutralexpressivel dialogueneutralexpressivem dialogueneutralexpressiven "
              "dialogueresponsenegativec dialogueresponsenegatived dialogueresponsepositivec idlehandsbehindback idlehandsbehindback_enter "
              "idlehandsbehindback_exit mq206_felldirshowscrollenter mq206_felldirshowscrollexit mq206_felldirshowscrollidle "
              "paired_offsetboundstandingcut"},
    {4, 4, 5, "animobjectcheer animobjectcheers animobjectdrinkcheers animobjectdrinkingidlestart animobjectdrinkingidlevar1 animobjecteatingidlestart "
              "animobjecteatingidlevar1 animobjectflutelong animobjectsweepingidlestart cannibal_feedcrouching cannibal_feedstanding "
              "db_marosarcasticclapping getattention01 hammer_table hammer_wall idlebook_pagesturn idledrinkpotion idlegrave_01 idlegrave_02 "
              "idlegreybeardwordteach idlenoteread_enter idlenoteread_exit idlesalute idlesell_b idlestudy idlestudy_exit idlewarmhands_crouched "
              "idlewarmhands_crouched_d1 idlewarmhands_crouched_d3 idlewarmhands_crouched_enter idlewarmhands_crouched_exit idlewarmhands_crouched_pot "
              "idlewarmhands_crouched_pot_d1 idlewarmhands_d1 idlewarmhands_d3 mq105_silentbow mt_beggarsit mt_idle_nervous mt_idle_nervous_lookaround "
              "mt_idle_nervous_lookleft mt_idle_nervous_lookright npc_applaud2 npc_applaud3 npc_applaud4 npc_applaud5 paired_offsetboundstandingcutnpc "
              "ritualspell_charge special_basketchickenfeed special_ceremony1welcome special_ceremony2blessing special_ceremony3chest "
              "special_ciceroagitated special_cicerodance1 special_cicerodance2 special_cicerodance3 special_cicerohappy special_civilwarcheer "
              "special_dwemerextractor special_hollowhornblow special_prisonerbeat special_ritualskull1 special_ritualskull2 special_ritualskull3 "
              "special_strhornblow special_surrender special_waveover spectatorcheer spectatorclap spectatorgawk spectatortalking tg05_stabplayer"},
    {4, 5, 2, "craftingtanningexita craftingtanningidleb"},
    {4, 5, 5, "animobjectsweepingidlebase"},
    {5, 2, 2, "idlelaydown idlesitledge"},
    {5, 4, 2, "aowoodpickup aowoodputdown idleleantable idlepickaxe_table idlesit_crosslegged"},
    {5, 4, 5, "animobjectfluteshort idlewarmhands"},
    {5, 5, 2, "animobjectchopstop animobjectmillloadstart aobarstooldrink aobartabledrink aoboundkneesenter aoboundkneesidle "
              "aoexecutioneealduinreaction aoexecutioneechop aoexecutionerchop aoexecutionerchopplayer aoexecutioneridle aohammeridle aohammerwallidle "
              "blacksmithanvilexit blacksmithanvilhammer chair_soupdeath chair_soupidle chair_soupidleeattwice craftingalchemybenchexit "
              "craftingalchemybenchpoundboth craftingalchemybenchstirboth craftingcookingpotaddingredient craftingcookingpotbasting "
              "craftingcookingpotexit craftingcookingpotspin craftingcookingpotspinexit craftingcookingpotstir craftingcookingpottalka "
              "craftingcookingpottalkb craftingcookingpottap craftingenchantingbenchcast craftingenchantingbenchdrop craftingenchantingbenchexit "
              "craftingenchantingbenchidle craftingenchantingbenchidlecircle craftingmillpush craftingsmelterenter craftingsmelterpour "
              "craftingsmeltershovel craftingtanningexitb craftingtanningidlea idlepickaxe_floor idlepickaxe_floorexit mt_walkforward "
              "nocturnalrisingpool_idle06 nocturnalrisingpool_idle07 offsetcarrybucketfill offsetcarrybucketpour railleanenter"},
    {5, 5, 3, "mt_turnleft60 offsetarmscrossed offsetcarryflowerbasketpick offsetcarrypotserve"},
    {5, 5, 4, "dialogueangrye dialogueneutralexpressivea dialogueresponsepositived mt_runbackward mt_runbackwardleft mt_runbackwardright mt_runforward "
              "mt_runforwardleft mt_runforwardright mt_runleft mt_runright mt_walkbackward mt_walkbackwardleft mt_walkbackwardright mt_walkforwardleft "
              "mt_walkforwardright mt_walkleft mt_walkright"},
    {5, 5, 5, "animobjectdrinkingidlestop animobjectdrumloop animobjecteatingidlestop animobjectluteloop"},
    {5, 6, 2, "blacksmithforgepull"},
    {5, 6, 5, "animobjectcheerslow"},
    {6, 6, 2, "animobjectchairdrinkingidlebase animobjectchaireatingidlebase aobarstoolidle aobarstoolidlevar2 aobarstoolmugdrink aobarstoolpassout "
              "aobarstoolsaluteloop aobartableidle aobartableidlevar2 aobartablemugdrink aobartablepassout aobartablesaluteloop "
              "aoexecutioneeidleonblockplayer blacksmithanvilidle"},
    {6, 6, 5, "animobjectdrinkingidlebase animobjectdrinkingidlevar2 animobjectdrinkwipe animobjecteatingidlebase animobjecteatingidlevar2 "
              "animobjectsweepingidlevar1 idlesell_idle"},
    {7, 7, 2, "nocturnalrisingpool_exit nocturnalrisingpool_idle01 nocturnalrisingpool_idle02 nocturnalrisingpool_idle05"},
};
/* The creatures', each out of the graph of its kind (? is a space). A draugr is out of its alcove at once: the clip begins as it lay. */
static const struct { u8 in, next, out; const char *who, *clips; } kKesFadesB[] = {
    {2, 2, 2, "ambient/chicken", "idle_fulbody2 idle_sitd1 mt_idle"},
    {3, 3, 2, "ambient/chicken", "idle_fulbody1 idle_fulbody3 idle_head1 idle_sitdownstart"},
    {4, 4, 2, "ambient/chicken", "idle_sitdpeck"},
    {4, 4, 5, "ambient/chicken", "aggrowarning1"},
    {3, 3, 2, "ambient/hare", "aggrowarning2"},
    {3, 3, 9, "ambient/hare", "idle_laydown idlestancelookl"},
    {4, 4, 2, "ambient/hare", "aggrowarning1"},
    {4, 4, 9, "ambient/hare", "idle_earleft idle_lay"},
    {4, 9, 9, "ambient/hare", "idle_earfromt"},
    {5, 9, 9, "ambient/hare", "idle_uplay"},
    {9, 9, 9, "ambient/hare", "idle_foraging idlesitlookl mt_idle"},
    {0, 2, 3, "atronachflame", "summon"},
    {2, 2, 3, "atronachflame", "combatidle_special1 combatidle_special2"},
    {2, 2, 4, "atronachflame", "idle_special1 idle_special2"},
    {2, 4, 2, "atronachflame", "mt_idle"},
    {2, 4, 4, "atronachflame", "combatidle"},
    {2, 2, 2, "atronachfrost", "combatidle idle"},
    {8, 8, 3, "atronachfrost", "combatidle02 dispel summon"},
    {3, 3, 3, "atronachstorm", "combatidle02 summon"},
    {3, 3, 9, "atronachstorm", "combatidle idle"},
    {0, 0, 0, "bear", "idlerooting idleshake mt_idle"},
    {0, 0, 2, "bear", "layloop"},
    {2, 0, 2, "bear", "layexit"},
    {2, 2, 2, "bear", "aggrowarning2 combatidle"},
    {2, 4, 2, "bear", "aggrowarning1"},
    {3, 3, 2, "bear", "laydown"},
    {2, 2, 2, "canine", "aggrowarning2 combatidle dog_idle_spice_head1 dog_idle_spice_head2 dog_spice_bark dog_spice_head3 dog_spice_head4 "
              "dog_spice_lay_idle dog_spice_lay_stop dog_spice_lay_tail1 dog_spice_lay_tail2 dog_spice_lay_tail3 dog_spice_sit_bark "
              "dog_spice_sit_head1 dog_spice_sit_head2 dog_spice_sit_head3 dog_spice_sit_head4 dog_spice_sit_idle dog_spice_sit_scratch "
              "dog_spice_sit_stop idlecombat1 idlecombat2 mt_idle"},
    {2, 2, 3, "canine", "dog_idle_spice_tail1 dog_idle_spice_tail2 dog_idle_spice_tail3 mt_idle_wolf wolf_idle_spice"},
    {2, 4, 2, "canine", "aggrowarning1"},
    {3, 3, 2, "canine", "dog_spice_lay_start dog_spice_scratch dog_spice_shake dog_spice_sit_start"},
    {2, 0, 9, "chaurus", "combatidle"},
    {2, 2, 3, "chaurus", "combatidle2"},
    {3, 3, 9, "chaurus", "idle_forage idle_lookleft idle_sleeps"},
    {4, 4, 3, "chaurus", "aggrowarning1"},
    {9, 9, 3, "chaurus", "idle_feed1"},
    {9, 9, 9, "chaurus", "idle_lookright idle_mandible1 idle_mandible2 mainidle spitidle"},
    {2, 2, 2, "cow", "combatidle mt_idle"},
    {2, 4, 2, "cow", "aggrowarning1"},
    {3, 3, 5, "cow", "idle_enterfeed idlelaydownenter"},
    {5, 5, 3, "cow", "idle_exitfeed idle_feed idle_forage idle_lookleft idle_lookright idle_mooo idle_tailwag2 idlelaydown idlelaydownexit"},
    {8, 8, 3, "cow", "idle_tailwag idle_tailwag1"},
    {2, 2, 2, "deer", "combatidle"},
    {5, 5, 3, "deer", "aggrowarning1 idle_feeding idle_forage idle_lookright3 mt_idle"},
    {2, 2, 2, "dragonpriest", "mt_idle"},
    {2, 2, 4, "dragonpriest", "coffin_awake staff_idle"},
    {3, 3, 4, "dragonpriest", "coffin_idle"},
    {0, 0, 2, "draugr", "alcove_wake specialidle_alcovelayingexit specialidle_sarcophagusexit specialidle_sitexit specialidle_sitslouched2exit "
              "specialidle_sitslouchedexit"},
    {2, 2, 2, "draugr", "2gsidle mtidle"},
    {3, 3, 2, "draugr", "alcove_idle specialidle_alcovelayingidle specialidle_sarcophagusidle specialidle_sitidle specialidle_sitslouched2idle "
              "specialidle_sitslouchedidle"},
    {8, 8, 2, "draugr", "2gstaunta 2gstauntb shield_tauntrally"},
    {0, 0, 0, "dwarvenspherecenturion", "specialanim_portexit"},
    {0, 0, 3, "dwarvenspherecenturion", "mt_unfold"},
    {0, 0, 8, "dwarvenspherecenturion", "ranged_release"},
    {2, 2, 3, "dwarvenspherecenturion", "specialidle_mtscan specialidle_warning"},
    {2, 2, 8, "dwarvenspherecenturion", "combat_idle"},
    {3, 3, 0, "dwarvenspherecenturion", "specialanim_portidle"},
    {3, 3, 3, "dwarvenspherecenturion", "mt_idle"},
    {3, 3, 8, "dwarvenspherecenturion", "combat_fastleft combat_fastright combat_left combat_right"},
    {3, 8, 3, "dwarvenspherecenturion", "mt_fastleft mt_fastright mt_left mt_right"},
    {8, 3, 8, "dwarvenspherecenturion", "ranged_draw"},
    {8, 8, 3, "dwarvenspherecenturion", "mt_fold"},
    {8, 8, 8, "dwarvenspherecenturion", "ranged_drawnidle ranged_drawnleft ranged_drawnright"},
    {2, 0, 9, "dwarvenspider", "mainidle"},
    {2, 9, 9, "dwarvenspider", "idle_headparts"},
    {3, 3, 9, "dwarvenspider", "horizontalportidle verticalportidle"},
    {9, 9, 9, "dwarvenspider", "combatidle horizontalportexit idle_pick idle_pickwall idle_search idle_stall left right spitidle verticalportexit"},
    {2, 2, 2, "dwarvensteamcenturion", "mtfastleft mtfastright specialidle_stall"},
    {2, 2, 3, "dwarvensteamcenturion", "specialidle_hibernateexit specialidle_scan"},
    {2, 2, 8, "dwarvensteamcenturion", "mtidle"},
    {0, 0, 3, "falmer", "podexit"},
    {2, 2, 2, "falmer", "idledetection mtidle"},
    {2, 2, 3, "falmer", "idlescratch1 idlesquatintro idlesquatloop idlesquatoutro podexitfalling podexitland"},
    {0, 0, 9, "frostbitespider", "fspidertrap?exit mediumspidertrap?exit smallspidertrap?exit"},
    {2, 2, 9, "frostbitespider", "mainidle"},
    {3, 3, 9, "frostbitespider", "fspidertrapidle"},
    {9, 9, 9, "frostbitespider", "combatidle fspidertrapfall fspidertraplanding left spitidle"},
    {3, 3, 3, "giant", "aggrowarning1 combatidle02 idle idle_backscratch idle_headscratch"},
    {10, 10, 3, "giant", "combatidle"},
    {2, 0, 2, "goat", "mainidle mt_idle"},
    {2, 2, 2, "goat", "combatidle"},
    {2, 4, 2, "goat", "aggrowarning1"},
    {3, 3, 4, "goat", "idlelaydownenter"},
    {4, 4, 3, "goat", "idle_feedexit idle_feeding idlelaydown idlelaydownexit idleshake"},
    {8, 8, 3, "goat", "idle-goatcall"},
    {2, 2, 2, "hagraven", "combatidle fireforgetcharge fireforgetselfcharge warn"},
    {2, 2, 3, "hagraven", "idle idlehandtwisting idlelookaround idlescratch"},
    {2, 2, 4, "hagraven", "concentrationselfloop"},
    {2, 2, 8, "hagraven", "concentrationloop"},
    {3, 3, 2, "hagraven", "shriek"},
    {4, 4, 3, "hagraven", "phoneme_bigaah phoneme_dst phoneme_eee phoneme_fv phoneme_k phoneme_l phoneme_r phoneme_th"},
    {8, 2, 4, "hagraven", "concentrationselfintro"},
    {8, 2, 8, "hagraven", "concentrationintro"},
    {8, 8, 2, "hagraven", "fireforgetintro fireforgetoutro fireforgetselfintro fireforgetselfoutro"},
    {8, 8, 4, "hagraven", "concentrationselfoutro"},
    {8, 8, 8, "hagraven", "concentrationoutro"},
    {2, 2, 2, "horker", "combatidle mt_idle"},
    {2, 4, 2, "horker", "aggrowarning1"},
    {6, 6, 3, "horker", "idle_entersleep idle_liedown idle_lookleft idle_lookright idle_scratch"},
    {12, 12, 3, "horker", "idle_exitsleep idle_sleep"},
    {2, 2, 2, "horse", "idle idle_head1 idle_head2 idle_head3 idle_head4 idle_pawing idle_pet idle_rearup idle_tail1 idle_tail2 idle_tail3 idle_tail4 "
              "idle_tail5 idle_tail6"},
    {4, 4, 2, "horse", "idle_headshake"},
    {3, 3, 3, "icewraith", "ambush_horz"},
    {3, 9, 9, "icewraith", "idle"},
    {9, 9, 3, "icewraith", "ambush_vert"},
    {9, 9, 9, "icewraith", "initialize"},
    {2, 2, 2, "mammoth", "aggrowarning2 combatidle"},
    {2, 4, 2, "mammoth", "aggrowarning1"},
    {3, 3, 3, "mammoth", "idle_body1 idle_body2 idle_body3 idle_earwagl1 idle_earwagl2 idle_earwagr1 idle_earwagr2 idle_tailwag idle_tailwag2 "
              "idle_tailwag3 idle_tailwag4"},
    {4, 4, 4, "mammoth", "mt_idle"},
    {2, 2, 3, "mudcrab", "combatidle2"},
    {2, 2, 9, "mudcrab", "combatidle"},
    {2, 9, 9, "mudcrab", "idle?mouth mainidle"},
    {3, 3, 4, "mudcrab", "diginstart"},
    {4, 4, 9, "mudcrab", "idle?mouth2 idle_diginsleep"},
    {5, 5, 9, "mudcrab", "idle_lookleft idle_lookright"},
    {5, 9, 9, "mudcrab", "digout"},
    {9, 9, 4, "mudcrab", "idle_feed"},
    {9, 9, 9, "mudcrab", "idle_antenna left right"},
    {2, 2, 2, "sabrecat", "_sabrecat_feeding1 aggrowarning2 combatidle idlecombat1 idlecombat2"},
    {2, 2, 11, "sabrecat", "_sabrecat_idle_getdown"},
    {2, 4, 2, "sabrecat", "aggrowarning1"},
    {4, 4, 3, "sabrecat", "mt_idle"},
    {11, 11, 3, "sabrecat", "_sabrecat_idle_defaultsit _sabrecat_idle_laydown _sabrecat_idle_laydownlookleft _sabrecat_idle_laydownlookright "
              "_sabrecat_idle_sleep"},
    {11, 11, 11, "sabrecat", "_sabrecat_idle_entersit _sabrecat_idle_exitsit"},
    {2, 2, 2, "skeever", "aggrowarning1 combatidle idlecombat1"},
    {2, 2, 3, "skeever", "mt_idle"},
    {0, 0, 4, "slaughterfish", "combatidle"},
    {2, 2, 4, "slaughterfish", "mainidle"},
    {2, 2, 2, "spriggan", "combatidle idle_lookaround mt_idle"},
    {2, 2, 3, "spriggan", "aggrowarning ambush combatidle_special1"},
    {2, 2, 2, "troll", "mtidle_standing mtidle_standinglookleft mtidle_standinglookright"},
    {2, 2, 3, "troll", "mtstand"},
    {8, 8, 3, "troll", "mtidle_crouched mtidle_crouchedlookleft mtidle_crouchedlookright mtidle_crouchedscratchhead"},
    {0, 4, 3, "werewolfbeast", "ww_specialfeedingleft"},
    {2, 2, 3, "werewolfbeast", "ww_howlexplode"},
    {3, 4, 2, "werewolfbeast", "ww_idlebasecombat"},
    {4, 4, 2, "werewolfbeast", "ww_idlebase"},
    {4, 4, 3, "werewolfbeast", "ww_wellescape"},
    {5, 5, 2, "werewolfbeast", "ww_idlebasecombatexcitedleft ww_idlebasecombatexcitedright"},
    {5, 5, 3, "werewolfbeast", "ww_fall ww_fallleft ww_fallright"},
    {8, 2, 3, "werewolfbeast", "ww_howl"},
    {2, 2, 2, "wisp", "mt_idle"},
    {2, 2, 3, "wisp", "ambush ambushidle combat_idle mouth_openclose snarl_updown"},
    {2, 2, 3, "witchlight", "mt_idle"},
};
typedef struct KesFade { u64 key; u8 in, next, out; } KesFade;
static KesFade *s_kes_fades;
static u32 s_kes_fades_n;
static int kes_fade_cmp(const void *a, const void *b) {
    const u64 x = ((const KesFade *)a)->key, y = ((const KesFade *)b)->key;
    return x < y ? -1 : x > y;
}
static void kes_fades_open(void) {
    static const char *const dir[3] = {"", "male/", "female/"};
    if (s_kes_fades) return;
    u32 n = 0;
    for (u32 i = 0; i < sizeof kKesFades / sizeof *kKesFades; i++)
        for (const char *p = kKesFades[i].clips; *p; p++) n += p[1] == ' ' || !p[1];
    n *= 3u;
    for (u32 i = 0; i < sizeof kKesFadesB / sizeof *kKesFadesB; i++)
        for (const char *p = kKesFadesB[i].clips; *p; p++) n += p[1] == ' ' || !p[1];
    if (!(s_kes_fades = (KesFade *)malloc(sizeof(KesFade) * n))) return; /* (all of them FADE_TIME) */
    G.tracked += sizeof(KesFade) * n;
    for (u32 i = 0; i < sizeof kKesFades / sizeof *kKesFades; i++)
        for (const char *p = kKesFades[i].clips; *p;) {
            const u32 len = (u32)strcspn(p, " ");
            for (int d = 0; d < 3 && s_kes_fades_n < n; d++) {
                char path[160];
                snprintf(path, sizeof path, "meshes/actors/character/animations/%s%.*s.hkx", dir[d], (int)len, p);
                s_kes_fades[s_kes_fades_n++] = (KesFade){osk_path_key(path), kKesFades[i].in, kKesFades[i].next, kKesFades[i].out};
            }
            p += len;
            while (*p == ' ') p++;
        }
    for (u32 i = 0; i < sizeof kKesFadesB / sizeof *kKesFadesB; i++)
        for (const char *p = kKesFadesB[i].clips; *p && s_kes_fades_n < n;) {
            const u32 len = (u32)strcspn(p, " ");
            char path[160];
            snprintf(path, sizeof path, "meshes/actors/%s/animations/%.*s.hkx", kKesFadesB[i].who, (int)len, p);
            for (char *q = path; *q; q++)
                if (*q == '?') *q = ' ';
            s_kes_fades[s_kes_fades_n++] = (KesFade){osk_path_key(path), kKesFadesB[i].in, kKesFadesB[i].next, kKesFadesB[i].out};
            p += len;
            while (*p == ' ') p++;
        }
    qsort(s_kes_fades, s_kes_fades_n, sizeof *s_kes_fades, kes_fade_cmp);
}
/* The clip one of fade_into's numbers stands for */
static const KesFade *kes_fade_of(const AnimSet *S, u32 of) {
    u64 key = 0;
    if (of >= 1u && of <= QIDLE_MAX) key = S->qidle[of - 1u].key;
    else if (of >= 100u && of < 100u + FU_COUNT * FC_COUNT) {
        const FurnClip *f = furn_nth(S, (int)(of - 100u));
        key = f ? f->key : 0;
    }
    const KesFade k = {key, 0, 0, 0};
    return key && s_kes_fades ? (const KesFade *)bsearch(&k, s_kes_fades, s_kes_fades_n, sizeof k, kes_fade_cmp) : NULL;
}
/* A blow, a stagger, a death: the engine led each in and out over 0.15 s for everybody, by way of the pose he stands in, also
 * between two blows of a row. In the original one goes into the next, over the time the graph of its kind has for it.
 * in: attackStart; row: from blow to blow; out: attackStop; hit, up: staggerStart, staggerStop. */
static const struct { const char *kind; f32 in, row, out, hit, up; } kKesBlows[] = {
    {"/character/", 0.05f, 0.15f, 0.2f, 0.2f, 0.2f}, {"/draugr/", 0.1f, 0.1f, 0.2f, 0.1f, 0.2f}, {"/falmer/", 0.2f, 0.2f, 0.2f, 0.2f, 0.2f},
    {"/giant/", 0.2f, 0.2f, 0.2f, 0.2f, 0.2f}, {"/troll/", 0.267f, 0.267f, 0.2f, 0.1f, 0.2f}, {"/werewolfbeast/", 0.25f, 0.25f, 0.5f, 0.066f, 0.1f},
    {"/atronachflame/", 0.2f, 0.2f, 0.5f, 0.1f, 0.2f}, {"/atronachstorm/", 0.3f, 0.3f, 0.3f, 0.3f, 0.3f}, {"/icewraith/", 0.3f, 0.3f, 0.3f, 0.3f, 0.3f},
    {"/dwarvenspherecenturion/", 0.1f, 0.1f, 0.3f, 0.1f, 0.3f}, {"/dwarvensteamcenturion/", 0.2f, 0.2f, 0.2f, 0.2f, 0.2f},
    {"/dwarvenspider/", 0.2f, 0.2f, 0.2f, 0.2f, 0.2f}, {"/frostbitespider/", 0.1f, 0.1f, 0.2f, 0.1f, 0.2f}, {"/horse/", 0.1f, 0.1f, 0.2f, 0.1f, 0.2f},
    {"/chaurus/", 0.2f, 0.2f, 0.2f, 0.2f, 0.2f}, {"/mudcrab/", 0.2f, 0.2f, 0.2f, 0.2f, 0.2f}, {"/wisp/", 0.2f, 0.2f, 0.2f, 0.2f, 0.2f},
    {"/witchlight/", 0.2f, 0.2f, 0.2f, 0.2f, 0.2f}, {"/dragonpriest/", 0.2f, 0.2f, 0.2f, 0.2f, 0.2f}, {"/dragon/", 0.6f, 0.6f, 0.6f, 0.033f, 0.3f},
    {"/slaughterfish/", 0.033f, 0.033f, 0.033f, 0.033f, 0.5f}, {"", 0.2f, 0.2f, 0.2f, 0.1f, 0.2f} /* the four-legged, and hagravens, spriggans */
};
#define KES_BLOW 0x2000u /* one of fade_into's numbers: what a->combat plays */
static int kes_blow(u32 of) { return (of & 0xe000u) == KES_BLOW; }
static u32 kes_blow_of(const Actor *a) {
    const u32 which = a->combat != 3 ? 0u : a->warn_clip ? 0x40u + a->warn_clip : a->atk_row ? 0x80u + a->atk_row : a->atk_clip;
    return KES_BLOW | (u32)(a->combat & 3u) << 8 | (which & 0xffu);
}
static f32 kes_blow_s(const AnimSet *S, u32 from, u32 to) {
    const char *sk = kes_kind(S);
    u32 i = 0;
    while (kKesBlows[i].kind[0] && !strstr(sk, kKesBlows[i].kind)) i++;
    const u32 was = kes_blow(from) ? from >> 8 & 3u : 0u, now = kes_blow(to) ? to >> 8 & 3u : 0u;
    return now == 2u ? 0.2f /* DeathAnim */ : now == 1u ? kKesBlows[i].hit : now ? (was == 3u ? kKesBlows[i].row : kKesBlows[i].in)
           : was == 1u ? kKesBlows[i].up : kKesBlows[i].out;
}
/* A dragon's, into each of its clips (dragonbehavior) */
static f32 kes_dragon_s(int clip) {
    switch (clip) {
    case CLIP_D_TAKEOFF: return 0.5f;
    case CLIP_D_BREATH: case CLIP_D_HBREATH: case CLIP_D_HOLEOUT: case CLIP_D_FLYOUT: case CLIP_D_RFLAME: case CLIP_D_WFLAME: case CLIP_D_TFLAME: return 0.2f; /* shoutRelease */
    case CLIP_D_PLEAVE: case CLIP_D_HOLELEAVE: case CLIP_D_RLEAVE: case CLIP_D_WLEAVE: return 0.25f; /* TakeOff_Vertical */
    case CLIP_D_GIDLE: case CLIP_D_GWALK: case CLIP_D_TAIL: case CLIP_D_PERCH: case CLIP_D_PROAR: case CLIP_D_HOLE: case CLIP_D_RIDLE: case CLIP_D_WIDLE: return 0.6f;
    default: return FADE_TIME; /* (shoutStart, BeginLand, FlyStop: just that) */
    }
}
static f32 kes_fade_s(const Actor *a, const AnimSet *S, u32 from, u32 to) {
    if (kes_blow(from) || kes_blow(to)) return kes_blow_s(S, from, to);
    if (S->set_flags & OSK_ASET_DRAGON) return to >> 16 ? kes_dragon_s((int)(to >> 16 & 0xffu) - 1) : FADE_TIME;
    if ((from | to) >> 16) return FADE_TIME; /* (a gait's) */
    const KesFade *f = kes_fade_of(S, from), *t = kes_fade_of(S, to);
    f32 s = FADE_TIME;
    if (to) s = t ? kKesFadeS[from ? t->next : t->in] : FADE_TIME;
    else if (f) s = a->combat || a->combat_reach > 0.f ? 0.2f : kKesFadeS[f->out]; /* (into a fight: blendDefault) */
    return s > 0.033f ? s : 0.033f;
}

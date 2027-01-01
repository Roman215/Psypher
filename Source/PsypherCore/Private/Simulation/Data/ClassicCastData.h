#pragma once

// Written from the game's programs; held to them by the project's tools. Do not edit.

#include "Simulation/Classic/ClassicActor.h"

namespace Psypher::Simulation::ClassicCastData
{
	using enum EClassicPart;

	/** Each name the stage scripts give: its part, its layer over the ground's (or its own view), whether its art faces the
	 * other way, and its art's files (a script's second variant's after them, where it has one). */
	inline constexpr FClassicCastEntry Cast[] = {
		{"robin", Robin, 2, 0x00, false, {"DRAMAMAN.MBP", "DRAMAMAN.FTP"}},
		{"grizelda", Plain, 4, 0x00, false, {"GRIZELDA.MBP", "GRIZELDA.FTP"}},
		{"ordyne_ev", Ordyne, 2, 0x00, false, {"ORDYNE_EV.MBP", "ORDYNE_EV.FTP"}},
		{"gwendlyn_event01", Gwendolyn, 4, 0x00, false, {"GWENDLYN_EVENT01.MBP", "GWENDLYN_EVENT01.FTP"}},
		{"oswald_event01", Oswald, 4, 0x00, false, {"OSWALD_EVENT01.MBP", "OSWALD_EVENT01.FTP"}},
		{"elfknight_ev", ElfKnight, 4, 0x00, false, {"ELFKNIGHT_EVENT01.MBP", "ELFKNIGHT_EVENT01.FTP"}, {"ELFKNIGHT_EVENT01.MBP", "PALADIN_EVENT01.FTP"}},
		{"valkyrie_ev", Valkyrie, 4, 0x00, false, {"VALKYIE_EVENT01.MBP", "VALKYIEC_EVENT01.FTP"}, {"VALKYIE_EVENT01.MBP", "VALKYIE_EVENT01.FTP"}},
		{"dwarf_event03", Dwarf, 5, 0x00, false, {"DWARF_EVENT03.MBP", "DWARF_EVENT03.FTP"}},
		{"berserker_ev", Berserker, 3, 0x00, false, {"BERSERKER_EVENT01.MBP", "BERSERKER_EVENT01.FTP"}},
		{"blom_lilipat", Plain, 5, 0x00, false, {"BLOM_LILIPAT.MBP", "BLOM_LILIPAT.FTP"}},
		{"gwendlyn_dress", GwendolynDress, 4, 0x00, false, {"GWENDLYN_DRESS.MBP", "GWENDLYN_DRESS.FTP"}},
		{"oswald_wounded", Plain, 4, 0x00, false, {"OSWALD_WOUNDED.MBP", "OSWALD_WOUNDED.FTP"}},
		{"unicornknight_ev", UnicornKnight, 3, 0x00, false, {"UNICORNKNIGHT_EVENT01.MBP", "UNICORNKNIGHT_EVENT01.FTP"}},
		{"velbet_event01", Velvet, 4, 0x00, false, {"VELBET_EVENT01.MBP", "VELBET_EVENT01.FTP"}},
		{"velbet_noarms", Plain, 4, 0x00, false, {"VELBET_NOARMS.MBP", "VELBET_NOARMS.FTP"}},
		{"leavanthan_egg_ev", Egg, 4, 0x00, false, {"LEAVANTHANEGG_EVENT02.MBP", "LEAVANTHANEGG_EVENT02.FTP"}},
		{"oswald_disarm", Plain, 4, 0x00, false, {"OSWALD_DISARM.MBP", "OSWALD_DISARM.FTP"}},
		{"gwendlyn_event02", Gwendolyn, 4, 0x00, false, {"GWENDLYN_EVENT02.MBP", "GWENDLYN_EVENT02.FTP"}},
		{"oswald_event02", Oswald, 4, 0x00, false, {"OSWALD_EVENT02.MBP", "OSWALD_EVENT02.FTP"}},
		{"gwendlyn_disarm", Plain, 4, 0x00, false, {"GWENDLYN_DISARM.MBP", "GWENDLYN_DISARM.FTP"}},
		{"ordyne_gw", Plain, 2, 0x00, false, {"ORDYNE_GW.MBP", "ORDYNE_GW.FTP"}},
		{"elfaria01", Elfaria, 2, 0x00, false, {"ELFARIA01.MBP", "ELFARIA01.FTP"}},
		{"onyx_event01", Onyx, 4, 0x00, false, {"ONYX_EVENT01.MBP", "ONYX_EVENT01.FTP"}},
		{"onyx_event02", Onyx, 4, 0x00, false, {"ONYX_EVENT02.MBP", "ONYX_EVENT02.FTP"}},
		{"warrior_ev", Warrior, 4, 0x00, true, {"WARRIOR_EVENT01.MBP", "WARRIOR_EVENT01.FTP"}},
		{"oswald_caught", Plain, 4, 0x00, false, {"OSWALD_CAUGHT.MBP", "OSWALD_CAUGHT.FTP"}},
		{"valentineking01", ValentineKing, 4, 0x00, true, {"VALENTINEKING01.MBP", "VALENTINEKING01.FTP"}},
		{"ordyne_br", Ordyne, 2, 0x00, false, {"ORDYNEBR.MBP", "ORDYNEBR.FTP"}},
		{"milis01", CoinBearer, 5, 0x00, true, {"MILIS01.MBP", "MILIS01.FTP"}},
		{"cornelius_disarm", Plain, 4, 0x00, false, {"POOKA01_DISARM.MBP", "POOKA01_DISARM.FTP"}},
		{"cornelius_event01", Cornelius, 4, 0x00, false, {"POOKA01_EVENT01.MBP", "POOKA01_EVENT01.FTP"}},
		{"leavanthan_egg_event01", Plain, 4, 0x00, false, {"LEAVANTHANEGG_EVENT01.MBP", "LEAVANTHANEGG_EVENT01.FTP"}},
		{"gwendlyn_sword", Plain, 4, 0x00, false, {"GWENDLYN_SWORD.MBP", "GWENDLYN_SWORD.FTP"}},
		{"gwendlyn_otherspear", Plain, 4, 0x00, false, {"GWENDLYN_OTHERSPEAR.MBP", "GWENDLYN_OTHERSPEAR.FTP"}},
		{"cauldron_event01", Cauldron, 0, 0x00, false, {"CAULDRON_EVENT01.MBP", "CAULDRON_EVENT01.FTP"}},
		{"brigand_event01", Plain, 2, 0x00, false, {"BRIGAND_EVENT01.MBP", "BRIGAND_EVENT01.FTP"}},
		{"mercedes_event01", Mercedes, 4, 0x00, true, {"MERCEDES_EVENT01.MBP", "MERCEDES_EVENT01.FTP"}},
		{"valentineking_lv", Plain, 4, 0x00, true, {"VALENTINEKING_LV.MBP", "VALENTINEKING_LV.FTP"}},
		{"drama_cooking", Plain, 5, 0x00, false, {"DRAMA_COOKING.MBP", "DRAMA_COOKING.FTP"}},
		{"wagner_ev", Wagner, 2, 0x00, true, {"WAGNER_EVENT01.MBP", "WAGNER_EVENT01.FTP"}},
		{"valkyrie_another_ev", Plain, 4, 0x00, false, {"VALKYIEANOTHER_EVENT01.MBP", "VALKYIEANOTHER_EVENT01.FTP"}},
		{"frogger_y", Frogger, 4, 0x00, true, {"FROGGERY.MBP", "FROGGERY.FTP"}},
		{"urdzur_event01", Plain, 4, 0x00, true, {"URDZUR_EVENT01.MBP", "URDZUR_EVENT01.FTP"}},
		{"titaniaking01", Plain, 4, 0x00, true, {"TITANIAKING01.MBP", "TITANIAKING01.FTP"}},
		{"vulcan_event01", Vulcan, 4, 0x00, false, {"VULCAN_EVENT01.MBP", "VULCAN_EVENT01.FTP"}},
		{"lilipat", Plain, 5, 0x00, false, {"LILIPAT.MBP", "LILIPAT.FTP"}},
		{"matthew", Plain, 5, 0x00, false, {"LILIPAT.MBP", "MATTHEW.FTP"}},
		{"melvin01", Plain, 4, 0x00, true, {"MELVIN01.MBP", "MELVIN01.FTP"}},
		{"blom", Plain, 5, 0x00, false, {"BLOM.MBP", "BLOM.FTP"}},
		{"cornelius_h", Plain, 4, 0x00, false, {"CORNELIUSH.MBP", "CORNELIUSH.FTP"}},
		{"verdo_event01", Verdo, 4, 0x00, true, {"VERDO_EVENT01.MBP", "VERDO_EVENT01.FTP"}},
		{"axeknight_ev", Plain, 3, 0x00, false, {"AXEKNIGHT_EVENT01.MBP", "AXEKNIGHT_EVENT01.FTP"}},
		{"hindel_ev", Hindel, 6, 0x00, false, {"HINDEL.MBP", "HINDEL.FTP"}},
		{"skulldy_ev", Plain, 4, 0x00, true, {"SKULLDY_EVENT01.MBP", "SKULLDY_EVENT01.FTP"}},
		{"yngwie_ev", Plain, 4, 0x00, false, {"YNGWIE.MBP", "YNGWIE.FTP"}},
		{"pooka_v", Plain, 5, 0x00, true, {"POOKAV.MBP", "POOKAV.FTP"}},
		{"oswald_berserk", Oswald, 4, 0x00, false, {"OSWALD_BERSERK.MBP", "OSWALD_BERSERK.FTP"}},
		{"odet_event01", Odette, 2, 0x00, false, {"ODET_EVENT01.MBP", "ODET_EVENT01.FTP"}},
		{"bugbear_ev", Bugbear, 2, 0x00, false, {"BUGBEAR_EVENT01.MBP", "BUGBEAR_EVENT01.FTP"}},
		{"cornelius_morphing01", Plain, 4, 0x00, false, {"CORNELIUS_MORPHING01.MBP", "CORNELIUS_MORPHING01.FTP"}},
		{"velbet_morphing01", Plain, 4, 0x00, false, {"VELBET_MORPHING01.MBP", "VELBET_MORPHING01.FTP"}},
		{"paladin_ev", ElfKnight, 4, 0x00, false, {"ELFKNIGHT_EVENT01.MBP", "PALADIN_EVENT01.FTP"}},
		{"onmemory_ev", Plain, 5, 0x00, false, {"ONMEMORY_EVENT01.MBP", "ONMEMORY_EVENT01.FTP"}},
		{"ghouls_ev", Plain, 5, 0x00, false, {"GHOULS_EVENT01.MBP", "GHOULS_EVENT01.FTP"}},
		{"penitente_ev", Plain, 4, 0x00, true, {"PENITENTE_EVENT01.MBP", "PENITENTE_EVENT01.FTP"}},
		{"ordyne_ev_b", Ordyne, 2, 0x00, false, {"ORDYNE_EVENT03.MBP", "ORDYNE_EVENT03.FTP"}},
		{"effect_ev", Effect, 7, 0x00, false, {"EFFECT.MBP", "EFFECT.FTP"}},
		{"axeknight_matthew", Plain, 3, 0x00, false, {"AXEKNIGHT_MATTHEW.MBP", "AXEKNIGHT_MATTHEW.FTP"}},
		{"os_dis_gw_dre", Plain, 4, 0x00, false, {"OSDIS_GWDRE.MBP", "OSDIS_GWDRE.FTP"}},
		{"wraith_event01", Plain, 3, 0x00, true, {"WRAITH_EVENT01.MBP", "WRAITH_EVENT01.FTP"}},
		{"blom_f", Blom, 5, 0x00, false, {"BLOM_F.MBP", "BLOM_F.FTP"}},
		{"blom_m", Plain, 5, 0x00, false, {"BLOM_M.MBP", "BLOM_M.FTP"}},
		{"blom_e", Plain, 5, 0x00, false, {"BLOM_E.MBP", "BLOM_E.FTP"}},
		{"pooka03", Plain, 5, 0x00, false, {"POOKA03.MBP", "POOKA03.FTP"}},
		{"pooka01_vel", PookaPair, 4, 0x00, false, {"POOKA01_VEL.MBP", "POOKA01_VEL.FTP"}},
		{"meril01", CoinBearer, 5, 0x00, true, {"MILIS01.MBP", "MERIL01.FTP"}},
		{"creutz01", Plain, 5, 0x00, true, {"CREUTZ01.MBP", "CREUTZ01.FTP"}},
		{"dragon_g_event01", Dragon, 2, 0x00, false, {"DRAGONG_EVENT01.MBP", "DRAGONG_EVENT01.FTP"}},
		{"pooka01_tired", Plain, 4, 0x00, false, {"POOKA01_TIRED.MBP", "POOKA01_TIRED.FTP"}},
		{"goblin_ev", Plain, 4, 0x00, true, {"GOBLIN_EVENT03.MBP", "REDCAPS_EVENT03.FTP"}},
		{"ring", Ring, 6, 0x00, false, {"RING.MBP", "RING.FTP"}},
		{"oswald_event03", OswaldWalk, 4, 0x00, false, {"OSWALD_EVENT03.MBP", "OSWALD_EVENT03.FTP"}},
		{"elfhunter_event01", ElfHunter, 4, 0x00, true, {"ELFHUNTER_EVENT01.MBP", "ELFHUNTER_EVENT01.FTP"}},
		{"velbet_pooka", Plain, 4, 0x00, true, {"VELBET_POOKA.MBP", "VELBET_POOKA.FTP"}},
		{"scapeghost", Plain, 4, 0x00, true, {"SCAPEGHOST.MBP", "SCAPEGHOST.FTP"}},
		{"geist_ev", Geist, 4, 0x00, false, {"GEIST_EVENT01.MBP", "GEIST_EVENT01.FTP"}},
		{"pooka02_ev", Plain, 5, 0x00, false, {"POOKA02_EVENT01.MBP", "POOKA02_EVENT01.FTP"}},
		{"ordyne_orz", Ordyne, 2, 0x00, false, {"ORDYNE_ORZ.MBP", "ORDYNE_ORZ.FTP"}},
		{"goblin_event01", Goblin, 4, 0x00, true, {"GOBLIN_EVENT01.MBP", "GOBLIN_EVENT01.FTP"}, {"GOBLIN_EVENT01.MBP", "REDCAPS_EVENT03.FTP"}},
		{"gwendlyn_event03", Plain, 4, 0x00, false, {"GWENDLYN_EVENT03.MBP", "GWENDLYN_EVENT03.FTP"}},
		{"ordyne_val", Plain, 2, 0x00, false, {"ORDYNE_VAL.MBP", "ORDYNE_VAL.FTP"}},
		{"grizelda_ghost", Plain, 4, 0x00, false, {"GRIZELDA_GHOST.MBP", "GRIZELDA_GHOST.FTP"}},
		{"ordyne_gri", Plain, 3, 0x00, false, {"ORDYNE_GRI.MBP", "ORDYNE_GRI.FTP"}},
		{"goblin_event02", Plain, 4, 0x00, true, {"GOBLIN_EVENT02.MBP", "GOBLIN_EVENT02.FTP"}},
		{"ordyne_event01", Ordyne, 2, 0x00, false, {"ORDYNE_EVENT01.MBP", "ORDYNE_EVENT01.FTP"}},
		{"ordyne_event02", Ordyne, 2, 0x00, false, {"ORDYNE_EVENT02.MBP", "ORDYNE_EVENT02.FTP"}},
		{"yngwie_darkover", Plain, 3, 0x00, false, {"YNGWIE_DARKOVER.MBP", "YNGWIE_DARKOVER.FTP"}},
		{"yngwie_blood", Plain, 4, 0x00, false, {"YNGWIE_BLOOD.MBP", "YNGWIE_BLOOD.FTP"}},
		{"feather", Plain, 6, 0x00, false, {"FEATHER.MBP", "FEATHER.FTP"}},
		{"onyx_gw", Onyx, 4, 0x00, false, {"ONYX_GW.MBP", "ONYX_GW.FTP"}},
		{"drama_dummy", PhozonWell, 0, 0x00, false, {"", ""}},
		{"galon_event01", Galon, 2, 0x00, true, {"GALON_EVENT01.MBP", "GALON_EVENT01.FTP"}},
		{"cauldron_event02", Plain, 0, 0x00, false, {"CAULDRON_EVENT02.MBP", "CAULDRON_EVENT02.FTP"}},
		{"verdo_pen", Plain, 4, 0x00, true, {"VERDO_PEN.MBP", "VERDO_PEN.FTP"}},
		{"darkover_event02", Plain, 2, 0x00, false, {"DARKOVER_EVENT02.MBP", "DARKOVER_EVENT02.FTP"}},
		{"pooka01_event02", Plain, 4, 0x00, false, {"POOKA01_EVENT02.MBP", "POOKA01_EVENT02.FTP"}},
		{"leavanthan_event01", Plain, 2, 0x00, false, {"LEAVANTHAN_EVENT01.MBP", "LEAVANTHAN_EVENT01.FTP"}},
		{"pooka01_vel02", Plain, 4, 0x00, false, {"POOKA01_VEL02.MBP", "POOKA01_VEL02.FTP"}},
		{"velbet_event02", Velvet, 4, 0x00, false, {"VELBET_EVENT02.MBP", "VELBET_EVENT02.FTP"}},
		{"mercedes_ver_yng", Plain, 4, 0x00, false, {"MERCEDES_VER_YNG.MBP", "MERCEDES_VER_YNG.FTP"}},
		{"alice_event01", Plain, 4, 0x00, true, {"ALICE_EVENT01.MBP", "ALICE_EVENT01.FTP"}},
		{"gwendlyn_event04", GwendolynSecond, 4, 0x00, false, {"GWENDLYN_EVENT04.MBP", "GWENDLYN_EVENT04.FTP"}},
		{"dramaman_2", Plain, 6, 0x00, false, {"DRAMAMAN2.MBP", "DRAMAMAN2.FTP"}},
		{"yngwie_velbet", Plain, 4, 0x00, false, {"YNGWIE_VELBET.MBP", "YNGWIE_VELBET.FTP"}},
		{"valentineking02", Plain, 4, 0x00, true, {"VALENTINEKING02.MBP", "VALENTINEKING02.FTP"}},
		{"oswald_event04", Plain, 4, 0x00, false, {"OSWALD_EVENT04.MBP", "OSWALD_EVENT04.FTP"}},
		{"staff", Plain, 0, 0x37, false, {"STAFF_RE.MBP", "STAFF.FTP"}},
		{"mercedes_final", Plain, 4, 0x00, false, {"MERCEDES_FINAL.MBP", "MERCEDES_FINAL.FTP"}},
		{"mercedes_final2", Plain, 4, 0x00, true, {"MERCEDES_FINAL2.MBP", "MERCEDES_FINAL2.FTP"}},
		{"vender_a_event01", Vendor, 4, 0x00, true, {"VENDERA_EVENT01.MBP", "VENDERA_EVENT01.FTP"}},
		{"psypher_event01", Plain, 4, 0x00, false, {"PSYPHER_EVENT01.MBP", "PSYPHER_EVENT01.FTP"}},
		{"velbet_event03", Plain, 4, 0x00, false, {"VELBET_EVENT03.MBP", "VELBET_EVENT03.FTP"}},
		{"pooka01_event03", Plain, 4, 0x00, false, {"POOKA01_EVENT03.MBP", "POOKA01_EVENT03.FTP"}},
		{"cauldron_event03", Plain, 2, 0x00, false, {"CAULDRON_EVENT03.MBP", "CAULDRON_EVENT03.FTP"}},
		{"drama_effect", Plain, 7, 0x00, false, {"DRAMAEFFECT.MBP", "DRAMAEFFECT.FTP"}},
		{"gwendlyn_event05", Plain, 4, 0x00, false, {"GWENDLYN_EVENT05.MBP", "GWENDLYN_EVENT05.FTP"}},
		{"oswald_event05", Plain, 4, 0x00, false, {"OSWALD_EVENT05.MBP", "OSWALD_EVENT05.FTP"}},
		{"pooka01_event04", Plain, 4, 0x00, false, {"POOKA01_EVENT04.MBP", "POOKA01_EVENT04.FTP"}},
		{"mercedes_event02", Plain, 4, 0x00, true, {"MERCEDES_EVENT02.MBP", "MERCEDES_EVENT02.FTP"}},
		{"area30_2", Plain, 4, 0x00, false, {"AREA30_2.MBP", "AREA30_2.FTP"}},
		{"pooka01_disarm2", Plain, 4, 0x00, false, {"POOKA01_DISARM2.MBP", "POOKA01_DISARM2.FTP"}},
		{"cornelius_h_vel", Plain, 4, 0x00, false, {"CORNELIUSH_VEL.MBP", "CORNELIUSH_VEL.FTP"}},
		{"filter", Plain, 0, 0x28, false, {"FILTER.MBP", "FILTER.FTP"}},
		{"mercedes_light01", Mercedes, 4, 0x00, true, {"MERCEDES_LIGHT01.MBP", "MERCEDES_LIGHT01.FTP"}},
		{"velbet_light01", Velvet, 4, 0x00, false, {"VELBET_LIGHT01.MBP", "VELBET_LIGHT01.FTP"}},
		{"g_word", Word, 6, 0x00, false, {"", ""}},
		{"op_press_start", PressStart, 0, 0x37, false, {"OP_PRESS_START.MBP", "OP_PRESS_START.FTP"}},
		{"op_butterfly", Butterfly, 6, 0x00, false, {"BUTTERFLY.MBP", "BUTTERFLY.FTP"}},
		{"gwendlyn_op", Plain, 4, 0x00, false, {"GWENDLYN_OP.MBP", "GWENDLYN_OP.FTP"}},
		{"mercedes_op", Plain, 4, 0x00, true, {"MERCEDES_OP.MBP", "MERCEDES_OP.FTP"}},
		{"oswald_op", Plain, 4, 0x00, false, {"OSWALD_OP.MBP", "OSWALD_OP.FTP"}},
		{"pooka01_op", Plain, 4, 0x00, false, {"POOKA01_OP.MBP", "POOKA01_OP.FTP"}},
		{"velbet_op", Plain, 4, 0x00, false, {"VELBET_OP.MBP", "VELBET_OP.FTP"}},
		{"staff_dummy", Plain, 0, 0x37, false, {"STAFF_DUMMY.MBP", "STAFF_DUMMY.FTP"}},
		{"psypher_npc", Figure, 0, 0x00, false, {"PSYPHER_NPC.MBP", "PSYPHER_NPC.FTP"}},
		{"sleeper_npc", Figure, 0, 0x00, false, {"SLEEPER_NPC.MBP", "SLEEPER_NPC.FTP"}},
	};

	/** How far each key of a moving animation takes its actor. */
	inline constexpr FClassicStride BerserkerWalk[] = {
		{0, 0, 0}, {15, 0, 0}, {16, 0, 0}, {25, 0, 0}, {25, 0, 0}, {24, 0, 0}, {24, 0, 0}, {7, 0, 0}, {12, 0, 0},
		{36, 0, 0}, {22, 0, 0}, {21, 0, 0}, {26, 0, 0}, {15, 0, 0}, {16, 0, 0}, {25, 0, 0}, {25, 0, 0}, {24, 0, 0},
	};
	inline constexpr FClassicStride UnicornWalk[] = {
		{0, 5, 0}, {-7, 8, 4}, {55, 8, 4}, {40, 4, 0}, {28, 4, 0}, {16, 5, 0}, {9, 16, 4}, {0, 3, 0}, {2, 5, 0},
		{-4, 4, 0}, {0, 12, 3}, {0, 6, 0}, {11, 15, 3}, {50, 8, 4}, {40, 4, 0}, {22, 4, 0}, {12, 5, 0}, {13, 16, 4},
		{0, 3, 0}, {0, 5, 0}, {0, 4, 0}, {0, 12, 3}, {0, 6, 0}, {5, 15, 3},
	};
	inline constexpr FClassicStride GeistWalk[] = {
		{1, 0, 0}, {24, 0, 0}, {18, 0, 0}, {0, 10, 4}, {0, 16, 4}, {0, 0, 0}, {5, 0, 0}, {42, 4, 2}, {42, 0, 0},
		{25, 0, 0}, {30, 0, 0}, {26, 0, 0}, {0, 10, 4}, {0, 16, 4}, {3, 0, 0}, {36, 4, 2}, {37, 0, 0}, {42, 0, 0},
		{33, 0, 0}, {19, 0, 0}, {0, 10, 4}, {0, 16, 4}, {0, 0, 0},
	};
	inline constexpr FClassicStride OrdyneWalk[] = {
		{0, 5, 0}, {24, 5, 0}, {22, 5, 0}, {24, 5, 0}, {29, 6, 0}, {23, 4, 0}, {23, 5, 0}, {23, 5, 0}, {22, 5, 0},
		{23, 5, 0}, {25, 6, 0}, {35, 6, 0}, {23, 4, 0}, {24, 5, 0}, {22, 5, 0}, {24, 5, 0}, {24, 5, 0}, {18, 6, 0},
	};
	inline constexpr FClassicStride ElfDownFirst[] = {
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {6, 0, 0}, {6, 0, 0}, {6, 0, 0}, {6, 0, 0},
	};
	inline constexpr FClassicStride ElfDownSecond[] = {
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
		{-22, 0, 0}, {-22, 0, 0}, {-21, 0, 0}, {-22, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {-12, 0, 0}, {-16, 0, 0},
		{-2, 0, 0}, {-3, 0, 0}, {-26, 0, 0}, {-26, 0, 0}, {-32, 0, 0}, {-2, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
	};
	inline constexpr FClassicStride ElfDownThird[] = {
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {12, 0, 0}, {25, 0, 0},
		{11, 0, 0}, {-8, 6, 3}, {0, 0, 0},
	};
	inline constexpr FClassicStride ValkyrieDownFirst[] = {
		{19, 0, 0}, {-2, 0, 0}, {37, 0, 0}, {1, 0, 0}, {0, 0, 0}, {0, 0, 0}, {6, 0, 0}, {11, 0, 0}, {18, 0, 0},
		{13, 0, 0},
	};
	inline constexpr FClassicStride ValkyrieDownSecond[] = {
		{22, 0, 0}, {0, 0, 0}, {30, 0, 0}, {0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {5, 0, 0}, {10, 0, 0}, {35, 0, 0},
		{-4, 0, 0},
	};
	inline constexpr FClassicStride ValkyrieDownThird[] = {
		{0, 0, 0}, {10, 0, 0}, {2, 0, 0}, {-12, 0, 0}, {3, 0, 0}, {0, 0, 0}, {-28, 0, 0}, {0, 0, 0}, {-10, 15, 5},
		{-1, 25, 5}, {0, 0, 0}, {1, 0, 0}, {-10, 0, 0}, {1, 0, 0}, {-26, 0, 0}, {35, 0, 0}, {-13, 0, 0}, {0, 0, 0},
		{0, 0, 0},
	};
	inline constexpr FClassicStride ValkyrieDownFourth[] = {
		{0, 0, 0}, {2, 0, 0}, {34, 0, 0}, {7, 0, 0}, {8, 0, 0}, {27, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
		{5, 0, 0}, {0, 0, 0},
	};

	/** A talking body's animations, each with that of the mouth over it. */
	inline constexpr std::array<int16, 2> OnyxFirstTalk[] = {
		{57, 59}, {62, 63}, {69, 71}, {87, 91}, {95, 96}, {115, 117}, {119, 121}, {124, 125}, {127, 130}, {89, 91},
		{111, 59}, {116, 117}, {120, 121}, {129, 130}, {134, 135}, {138, 139}, {141, 117}, {143, 71}, {145, 71},
		{147, 71}, {148, 71}, {149, 71}, {152, 153}, {154, 153}, {155, 153}, {156, 153}, {160, 153}, {164, 153},
		{157, 159}, {158, 159}, {161, 163}, {162, 163}, {165, 167}, {166, 167}, {172, 173}, {170, 173}, {58, 59},
		{112, 59}, {70, 71}, {146, 71}, {90, 91}, {99, 100},
	};
	inline constexpr std::array<int16, 2> OnyxSecondTalk[] = {
		{59, 61}, {64, 65}, {69, 70}, {80, 82}, {85, 86}, {100, 102}, {104, 106}, {109, 110}, {112, 114}, {81, 82},
		{98, 61}, {101, 102}, {105, 106}, {113, 114}, {117, 118}, {121, 122}, {124, 102}, {126, 70}, {127, 70},
		{128, 70}, {129, 70}, {130, 70}, {132, 133}, {134, 133}, {135, 133}, {136, 133}, {140, 133}, {144, 133},
		{137, 139}, {138, 139}, {141, 143}, {142, 143}, {145, 147}, {146, 147}, {151, 154}, {149, 154}, {60, 61},
	};
	inline constexpr std::array<int16, 2> OnyxDressedTalk[] = {
		{56, 57}, {60, 61}, {65, 66}, {72, 74}, {77, 78}, {93, 95}, {97, 99}, {102, 103}, {105, 107}, {73, 74},
		{91, 57}, {94, 95}, {98, 99}, {106, 107}, {110, 111}, {114, 115}, {117, 95}, {119, 66}, {120, 66}, {121, 66},
		{122, 66}, {123, 66}, {125, 126}, {127, 126}, {128, 126}, {129, 126}, {133, 126}, {137, 126}, {130, 132},
		{131, 132}, {134, 136}, {135, 136}, {138, 140}, {139, 140}, {169, 170}, {168, 170}, {145, 146}, {162, 164},
		{163, 164}, {166, 167},
	};
}

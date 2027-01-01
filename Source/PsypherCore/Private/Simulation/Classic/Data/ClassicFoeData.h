#pragma once

// Written from the game's programs; held to them by the project's tools. Do not edit.

#include "Simulation/Classic/ClassicFoe.h"

namespace Psypher::Simulation::ClassicFoeData
{
	/** What a foe draws its next plan from. */
	inline constexpr FClassicPlans Plans1{0, 0, 0, 0, 1, 1, 3, 3, 3, 3, 5, 5, 5, 5, 6, 6};
	inline constexpr FClassicPlans Plans2{0, 0, 1, 1, 3, 3, 3, 3, 3, 3, 3, 3, 5, 5, 6, 6};
	inline constexpr FClassicPlans Plans3{0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 5, 5, 5, 5};
	inline constexpr FClassicPlans Plans4{1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 4, 4};
	inline constexpr FClassicPlans Plans5{3, 3, 3, 3, 3, 3, 3, 3, 2, 2, 2, 2, 4, 4, 4, 4};
	inline constexpr FClassicPlans Plans6{1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4, 4, 4};
	inline constexpr FClassicPlans Plans7{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 3};
	inline constexpr FClassicPlans Plans8{0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 0, 0, 0, 0};
	inline constexpr FClassicPlans Plans9{2, 2, 2, 2, 4, 4, 4, 4, 0, 0, 1, 1, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans10{2, 2, 2, 2, 4, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
	inline constexpr FClassicPlans Plans11{3, 3, 3, 3, 2, 2, 4, 4, 4, 4, 1, 1, 1, 1, 0, 0};
	inline constexpr FClassicPlans Plans12{2, 2, 2, 2, 4, 4, 4, 4, 4, 4, 6, 6, 0, 0, 0, 0};
	inline constexpr FClassicPlans Plans13{2, 2, 2, 2, 2, 2, 3, 3, 4, 4, 4, 4, 6, 6, 6, 6};
	inline constexpr FClassicPlans Plans14{3, 3, 3, 3, 7, 7, 7, 7, 9, 9, 9, 9, 8, 8, 8, 8};
	inline constexpr FClassicPlans Plans15{7, 7, 7, 7, 7, 7, 7, 7, 9, 9, 9, 9, 9, 9, 9, 9};
	inline constexpr FClassicPlans Plans16{2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3};
	inline constexpr FClassicPlans Plans17{0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 2, 2, 3, 3, 3, 3};
	inline constexpr FClassicPlans Plans18{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 3, 3, 3};
	inline constexpr FClassicPlans Plans19{1, 1, 8, 8, 2, 2, 5, 5, 4, 4, 4, 4, 4, 3, 3, 3};
	inline constexpr FClassicPlans Plans20{4, 4, 4, 4, 3, 3, 3, 3, 3, 3, 4, 4, 8, 8, 5, 5};
	inline constexpr FClassicPlans Plans21{0, 0, 0, 3, 9, 9, 9, 6, 8, 8, 3, 3, 6, 6, 2, 2};
	inline constexpr FClassicPlans Plans22{0, 0, 0, 0, 0, 0, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9};
	inline constexpr FClassicPlans Plans23{9, 9, 9, 9, 0, 0, 0, 0, 3, 3, 3, 3, 3, 8, 2, 2};
	inline constexpr FClassicPlans Plans24{0, 0, 8, 8, 3, 3, 3, 3, 8, 8, 9, 9, 9, 2, 2, 2};
	inline constexpr FClassicPlans Plans25{0, 0, 0, 0, 0, 0, 0, 0, 3, 3, 3, 3, 8, 8, 7, 2};
	inline constexpr FClassicPlans Plans26{2, 2, 2, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4, 4, 4};
	inline constexpr FClassicPlans Plans27{3, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 4, 4, 4, 4};
	inline constexpr FClassicPlans Plans28{4, 4, 4, 4, 4, 4, 4, 4, 3, 3, 3, 3, 3, 3, 3, 3};
	inline constexpr FClassicPlans Plans29{0, 0, 0, 0, 4, 4, 4, 4, 3, 3, 3, 3, 3, 3, 3, 3};
	inline constexpr FClassicPlans Plans30{4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 3, 3, 3, 3};
	inline constexpr FClassicPlans Plans31{0, 0, 0, 0, 1, 1, 1, 1, 4, 4, 4, 4, 3, 3, 3, 3};
	inline constexpr FClassicPlans Plans32{1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 4, 4};
	inline constexpr FClassicPlans Plans33{0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2};
	inline constexpr FClassicPlans Plans34{5, 5, 6, 6, 7, 7, 8, 8, 0, 0, 0, 0, 13, 13, 13, 13};
	inline constexpr FClassicPlans Plans35{9, 9, 10, 10, 11, 11, 12, 12, 5, 5, 6, 6, 7, 7, 8, 8};
	inline constexpr FClassicPlans Plans36{13, 13, 14, 14, 15, 15, 16, 16, 9, 9, 10, 10, 11, 11, 12, 12};
	inline constexpr FClassicPlans Plans37{13, 13, 13, 13, 14, 14, 14, 14, 15, 15, 15, 15, 16, 16, 16, 16};
	inline constexpr FClassicPlans Plans38{2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2};
	inline constexpr FClassicPlans Plans39{3, 3, 3, 3, 4, 4, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans40{3, 3, 3, 3, 3, 3, 4, 4, 2, 2, 2, 2, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans41{3, 3, 3, 3, 3, 3, 3, 3, 2, 2, 1, 1, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans42{9, 9, 9, 9, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2};
	inline constexpr FClassicPlans Plans43{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans44{5, 5, 8, 8, 6, 6, 6, 6, 9, 9, 9, 9, 9, 9, 9, 9};
	inline constexpr FClassicPlans Plans45{5, 5, 5, 5, 5, 5, 5, 5, 9, 9, 9, 9, 9, 9, 9, 9};
	inline constexpr FClassicPlans Plans46{5, 5, 5, 5, 9, 9, 9, 9, 9, 9, 9, 9, 7, 7, 7, 7};
	inline constexpr FClassicPlans Plans47{5, 5, 5, 5, 5, 5, 9, 9, 9, 9, 9, 9, 9, 9, 7, 7};
	inline constexpr FClassicPlans Plans48{0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 4, 4, 4, 4};
	inline constexpr FClassicPlans Plans49{0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 6, 6};
	inline constexpr FClassicPlans Plans50{0, 0, 0, 0, 1, 1, 2, 2, 2, 2, 3, 3, 6, 6, 4, 4};
	inline constexpr FClassicPlans Plans51{1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 6, 6};
	inline constexpr FClassicPlans Plans52{5, 5, 3, 3, 3, 3, 3, 3, 3, 3, 4, 1, 1, 2, 0, 0};
	inline constexpr FClassicPlans Plans53{4, 4, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0};
	inline constexpr FClassicPlans Plans54{2, 2, 4, 4, 4, 4, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans55{3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 2, 2, 5, 5, 5, 5};
	inline constexpr FClassicPlans Plans56{7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 3, 3, 6, 6, 6, 6};
	inline constexpr FClassicPlans Plans57{3, 4, 5, 0, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6};
	inline constexpr FClassicPlans Plans58{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans59{0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans60{1, 1, 1, 1, 2, 3, 4, 5, 9, 6, 6, 6, 6, 6, 6, 6};
	inline constexpr FClassicPlans Plans61{2, 2, 2, 2, 6, 1, 3, 4, 5, 2, 8, 8, 9, 7, 7, 7};
	inline constexpr FClassicPlans Plans62{2, 2, 2, 2, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7};
	inline constexpr FClassicPlans Plans63{1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3};
	inline constexpr FClassicPlans Plans64{1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 0, 0, 3, 3, 3, 3};
	inline constexpr FClassicPlans Plans65{1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 0, 0};
	inline constexpr FClassicPlans Plans66{1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2};
	inline constexpr FClassicPlans Plans67{2, 2, 2, 2, 7, 7, 7, 7, 6, 6, 6, 6, 8, 8, 1, 1};
	inline constexpr FClassicPlans Plans68{2, 2, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1, 1, 5, 5};
	inline constexpr FClassicPlans Plans69{2, 2, 3, 3, 3, 3, 3, 3, 7, 7, 6, 6, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans70{2, 2, 2, 2, 4, 4, 4, 4, 4, 4, 4, 4, 8, 8, 0, 0};
	inline constexpr FClassicPlans Plans71{2, 2, 4, 4, 4, 4, 8, 8, 8, 8, 1, 1, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans72{2, 2, 2, 2, 2, 2, 2, 2, 8, 8, 8, 8, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans73{3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans74{2, 2, 3, 3, 4, 4, 5, 5, 8, 8, 8, 8, 1, 0, 0, 0};
	inline constexpr FClassicPlans Plans75{2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 8, 8, 1, 1, 1, 1};
	inline constexpr FClassicPlans Plans76{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 4, 4};
	inline constexpr FClassicPlans Plans77{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

	/** The elf knight; the paladin; the light one. */
	inline constexpr FClassicFoeKind ElfKnights[] = {
		{0x1E, {80, 100, 3, 60, 5, 0}, {"ELFKNIGHT.MBP", "ELFKNIGHT.FTP"}, {&Plans1, &Plans1, &Plans2, &Plans2, &Plans3, &Plans3, &Plans3, &Plans3, &Plans4, &Plans4, &Plans4, &Plans4}},
		{0x4B, {150, 120, 30, 60, 5, 0}, {"ELFKNIGHT.MBP", "PALADIN.FTP"}, {&Plans1, &Plans1, &Plans5, &Plans5, &Plans6, &Plans6, &Plans6, &Plans6, &Plans4, &Plans4, &Plans4, &Plans4}},
		{0x1E, {45, 100, 3, 60, 5, 0}, {"ELFKNIGHT.MBP", "ELFKNIGHT.FTP"}, {&Plans7, &Plans7, &Plans7, &Plans7, &Plans8, &Plans8, &Plans8, &Plans8, &Plans8, &Plans8, &Plans8, &Plans8}},
	};

	/** The elves that fly: the hunter and the witch. */
	inline constexpr FClassicFoeKind FlyingElves[] = {
		{0x44, {60, 20, 0, 60, 5, 0}, {"ELFHUNTER.MBP", "ELFHUNTER.FTP"}, {}},
		{0x46, {90, 20, 0, 60, 5, 0}, {"ELFHUNTER.MBP", "ELFHUNTER.FTP"}, {}},
	};

	/** The knight on the unicorn. */
	inline constexpr FClassicFoeKind UnicornKnights[] = {
		{0x1A, {800, 0, 0, 60, 2, 1, false, 0xFA}, {"UNICORNKNIGHT.MBP", "UNICORNKNIGHT.FTP"}, {&Plans9, &Plans9, &Plans10, &Plans10, &Plans11, &Plans11, &Plans12, &Plans12, &Plans13, &Plans13, &Plans13, &Plans13}},
	};

	/** Belial, his great shot, and a stone of it. */
	inline constexpr FClassicFoeKind Belials[] = {
		{0x17, {2200, 100, 50, 60, 1, 2}, {"BELIAL.MBP", "BELIAL.FTP"}, {&Plans14, &Plans14, &Plans14, &Plans14, &Plans14, &Plans14, &Plans14, &Plans14, &Plans15, &Plans15, &Plans15, &Plans15}},
		{0x18, {3, 0, 0, 60, 13, 0}, {"BELIAL.MBP", "BELIAL.FTP"}, {&Plans14, &Plans14, &Plans14, &Plans14, &Plans14, &Plans14, &Plans14, &Plans14, &Plans15, &Plans15, &Plans15, &Plans15}},
		{0x19, {1, 0, 0, 60, 13, 0, false, 0xFA}, {"BELIAL.MBP", "BELIAL.FTP"}, {}},
	};

	/** The sheep and the hen of a tree's fruit. */
	inline constexpr FClassicFoeKind Livestock[] = {
		{0x71, {200, 100, 0, 60, 13, 0}, {"ONMEMORY.MBP", "ONMEMORY.FTP"}, {}},
		{0x72, {200, 100, 0, 60, 13, 0}, {"ONMEMORY.MBP", "ONMEMORY.FTP"}, {}},
	};

	/** The mandragora. */
	inline constexpr FClassicFoeKind Mandragoras[] = {
		{0x9, {1, 1, 1, 60, 13, 0}, {"ONMEMORY.MBP", "ONMEMORY.FTP"}, {}},
	};

	/** The ooze. */
	inline constexpr FClassicFoeKind Oozes[] = {
		{0x2C, {30, 100, 0, 60, 8, 0}, {"ONMEMORY.MBP", "ONMEMORY.FTP"}, {}},
	};

	/** The goblin and the stronger one. */
	inline constexpr FClassicFoeKind Goblins[] = {
		{0x25, {80, 80, 3, 60, 5, 0}, {"GOBLIN.MBP", "GOBLIN.FTP"}, {&Plans16, &Plans16, &Plans16, &Plans16, &Plans17, &Plans17, &Plans17, &Plans17, &Plans18, &Plans18, &Plans18, &Plans18}},
		{0x25, {170, 100, 5, 60, 5, 0}, {"GOBLIN.MBP", "REDCAPS.FTP"}, {&Plans16, &Plans16, &Plans16, &Plans16, &Plans17, &Plans17, &Plans17, &Plans17, &Plans18, &Plans18, &Plans18, &Plans18}},
	};

	/** The frogger. */
	inline constexpr FClassicFoeKind Froggers[] = {
		{0x13, {50, 100, 2, 60, 11, 0}, {"ONMEMORY.MBP", "ONMEMORY.FTP"}, {&Plans19, &Plans19, &Plans19, &Plans19, &Plans20, &Plans20, &Plans20, &Plans20}},
	};

	/** The grizzly. */
	inline constexpr FClassicFoeKind Grizzlies[] = {
		{0x2, {270, 100, 1, 60, 5, 0}, {"GRIZZLY.MBP", "GRIZZLY.FTP"}, {&Plans21, &Plans21, &Plans22, &Plans22, &Plans21, &Plans21, &Plans23, &Plans23, &Plans24, &Plans24, &Plans24, &Plans24, &Plans25, &Plans25, &Plans25, &Plans25}},
	};

	/** The beehive and a bee of it. */
	inline constexpr FClassicFoeKind Bees[] = {
		{0x14, {200, 0, 0, 15, 7, 0}, {"BEEHIVE.MBP", "BEEHIVE.FTP"}, {}},
		{0x15, {1, 0, 0, 15, 5, 0}, {"BEEHIVE.MBP", "BEEHIVE.FTP"}, {}},
	};

	/** Velvet as a foe. */
	inline constexpr FClassicFoeKind VelvetFoes[] = {
		{0x51, {1000, 180, 3, 60, 1, 0}, {"VELBET_ENEMY.MBP", "VELBET_ENEMY.FTP"}, {}},
	};

	/** The manticora and a shot of it. */
	inline constexpr FClassicFoeKind Manticoras[] = {
		{0x8, {1000, 999, 50, 60, 3, 2}, {"MANTICORA.MBP", "MANTICORA.FTP"}, {&Plans26, &Plans27, &Plans27, &Plans27, &Plans28, &Plans29, &Plans29, &Plans29, &Plans30, &Plans31, &Plans31, &Plans31}},
		{0x0, {1, 999, 0, 60, 13, 0}, {"EFFECT.MBP", "EFFECT.FTP"}, {}},
	};

	/** The troll. */
	inline constexpr FClassicFoeKind Trolls[] = {
		{0xA, {150, 120, 10, 60, 7, 0}, {"TROLL.MBP", "TROLL.FTP"}, {&Plans32, &Plans33, &Plans33, &Plans33, &Plans34, &Plans35, &Plans36, &Plans36, &Plans37, &Plans37, &Plans37, &Plans37, &Plans38, &Plans38, &Plans38, &Plans38}},
	};

	/** One of the small trolls. */
	inline constexpr FClassicFoeKind SmallTrolls[] = {
		{0x34, {70, 150, 3, 60, 7, 0}, {"TROLLS.MBP", "TROLLS.FTP"}, {}},
	};

	/** The griffon. */
	inline constexpr FClassicFoeKind Griffons[] = {
		{0xC, {200, 200, 8, 60, 5, 0}, {"GRIFFON.MBP", "GRIFFON.FTP"}, {&Plans39, &Plans39, &Plans39, &Plans39, &Plans40, &Plans40, &Plans40, &Plans40, &Plans41, &Plans41, &Plans41, &Plans41, &Plans42, &Plans42, &Plans43, &Plans43, &Plans44, &Plans44, &Plans44, &Plans44, &Plans45, &Plans45, &Plans45, &Plans45, &Plans46, &Plans46, &Plans47, &Plans47}},
	};

	/** The flinge. */
	inline constexpr FClassicFoeKind Flinges[] = {
		{0xE, {1, 1, 1, 60, 7, 0}, {"ONMEMORY.MBP", "ONMEMORY.FTP"}, {}},
	};

	/** The bugbear. */
	inline constexpr FClassicFoeKind Bugbears[] = {
		{0xF, {800, 400, 100, 60, 1, 2}, {"BUGBEAR.MBP", "BUGBEAR.FTP"}, {}},
	};

	/** The berserker. */
	inline constexpr FClassicFoeKind Berserkers[] = {
		{0x1D, {850, 0, 0, 60, 2, 1}, {"BERSERKER.MBP", "BERSERKER.FTP"}, {&Plans48, &Plans48, &Plans48, &Plans48, &Plans49, &Plans49, &Plans49, &Plans49, &Plans50, &Plans50, &Plans50, &Plans50, &Plans51, &Plans51, &Plans51, &Plans51}},
	};

	/** The valkyrie, and the one who leads the others. */
	inline constexpr FClassicFoeKind Valkyries[] = {
		{0x41, {75, 100, 12, 60, 5, 0}, {"VALKYIE.MBP", "VALKYIECHEAPEDITION.FTP"}, {&Plans52, &Plans52, &Plans52, &Plans52, &Plans53, &Plans53, &Plans53, &Plans53, &Plans54, &Plans54, &Plans54, &Plans54, &Plans55, &Plans55, &Plans55, &Plans55, &Plans38, &Plans38, &Plans38, &Plans38, &Plans56, &Plans56, &Plans56, &Plans56, &Plans57, &Plans57, &Plans57, &Plans57}},
		{0x41, {190, 150, 25, 60, 5, 0}, {"VALKYIE.MBP", "VALKYIE.FTP"}, {&Plans52, &Plans52, &Plans52, &Plans52, &Plans53, &Plans53, &Plans53, &Plans53, &Plans54, &Plans54, &Plans54, &Plans54, &Plans55, &Plans55, &Plans55, &Plans55, &Plans38, &Plans38, &Plans38, &Plans38, &Plans56, &Plans56, &Plans56, &Plans56, &Plans57, &Plans57, &Plans57, &Plans57}},
	};

	/** The knight with the great axe. */
	inline constexpr FClassicFoeKind AxeKnights[] = {
		{0x2E, {1100, 150, 15, 60, 2, 1}, {"AXEKNIGHT.MBP", "AXEKNIGHT.FTP"}, {&Plans58, &Plans58, &Plans58, &Plans58, &Plans59, &Plans59, &Plans59, &Plans59}},
	};

	/** The dwarf, and a bomb of it. */
	inline constexpr FClassicFoeKind Dwarfs[] = {
		{0x11, {70, 70, 3, 60, 5, 0}, {"DWARF.MBP", "DWARF.FTP"}, {&Plans60, &Plans60, &Plans60, &Plans60, &Plans61, &Plans61, &Plans61, &Plans61, &Plans62, &Plans62, &Plans62, &Plans62}},
		{0x12, {1, 1, 0, 60, 13, 0, false, 0xFD}, {"DWARF.MBP", "DWARF.FTP"}, {}},
	};

	/** The gargoyle. */
	inline constexpr FClassicFoeKind Gargoyles[] = {
		{0x3C, {50, 0, 0, 60, 9, 0}, {"GARGOYLE.MBP", "GARGOYLE.FTP"}, {}},
	};

	/** The brigand, and a valkyrie that serves it. */
	inline constexpr FClassicFoeKind Brigands[] = {
		{0x4D, {2000, 350, 0, 60, 3, 2}, {"BRIGAND.MBP", "BRIGAND.FTP"}, {}},
		{0x4F, {50, 70, 12, 60, 5, 0}, {"VALKYIEANOTHER.MBS", "VALKYIEANOTHERCHEAPEDITION.FTX"}, {}},
	};

	/** The warrior. */
	inline constexpr FClassicFoeKind Warriors[] = {
		{0x49, {210, 100, 70, 60, 5, 0}, {"WARRIOR.MBP", "WARRIOR.FTP"}, {}},
	};

	/** The darkstalker and the geist. */
	inline constexpr FClassicFoeKind Geists[] = {
		{0x57, {80, 100, 20, 60, 14, 0}, {"GEIST.MBP", "GEIST.FTP"}, {}},
		{0x58, {150, 25, 5, 60, 14, 0}, {"GEIST.MBP", "GEIST.FTP"}, {}},
	};

	/** King Odin. */
	inline constexpr FClassicFoeKind Ordynes[] = {
		{0x2A, {2000, 500, 0, 60, 1, 2}, {"ORDYNE.MBP", "ORDYNE.FTP"}, {&Plans63, &Plans64, &Plans65, &Plans65, &Plans66, &Plans66, &Plans66, &Plans66}},
	};

	/** The volcane. */
	inline constexpr FClassicFoeKind Volcanes[] = {
		{0x1C, {150, 0, 1, 60, 10, 0}, {"VOLCANE.MBP", "VOLCANE.FTP"}, {}},
	};

	/** The burning. */
	inline constexpr FClassicFoeKind Burnings[] = {
		{0x27, {1, 1, 1, 60, 6, 0}, {"ONMEMORY.MBP", "ONMEMORY.FTP"}, {}},
	};

	/** Vulcan. */
	inline constexpr FClassicFoeKind Vulcans[] = {
		{0x3D, {700, 60, 10, 60, 4, 0}, {"VULCAN.MBP", "VULCAN.FTP"}, {}},
	};

	/** Wagner. */
	inline constexpr FClassicFoeKind Wagners[] = {
		{0x35, {2000, 0, 0, 60, 4, 2}, {"WAGNER.MBP", "WAGNER.FTP"}, {}},
	};

	/** A head of Galon's at either side, the middle one, and his chest. */
	inline constexpr FClassicFoeKind Galons[] = {
		{0x0, {500, 0, 0, 60, 1, 0}, {"GALON.MBP", "GALON.FTP"}, {}},
		{0x0, {800, 0, 0, 60, 1, 0}, {"GALON.MBP", "GALON.FTP"}, {}},
		{0x0, {800, 0, 0, 60, 1, 0}, {"GALON.MBP", "GALON.FTP"}, {}},
	};

	/** A head of Darkover's, one of the last book's and of the other's; a link of his chain, and a stump. */
	inline constexpr FClassicFoeKind Darkovers[] = {
		{0x5D, {1800, 0, 0, 60, 1, 0}, {"DARKOVER.MBP", "DARKOVER.FTP"}, {}},
		{0x5D, {3000, 0, 0, 60, 1, 0}, {"DARKOVER.MBP", "DARKOVER.FTP"}, {}},
		{0x5D, {100, 0, 0, 60, 1, 0}, {"DARKOVER.MBP", "DARKOVER.FTP"}, {}},
		{0x5D, {30, 0, 0, 60, 1, 0}, {"DARKOVER.MBP", "DARKOVER.FTP"}, {}},
	};

	/** Onyx, a fist of his, and a wall. */
	inline constexpr FClassicFoeKind Onyxes[] = {
		{0x47, {2500, 800, 0, 60, 4, 0}, {"ONYX.MBP", "ONYX.FTP"}, {}},
		{0x48, {50, 0, 0, 60, 13, 0}, {"ONYX.MBP", "ONYX.FTP"}, {}},
		{0x48, {150, 0, 0, 60, 13, 0}, {"ONYX.MBP", "ONYX.FTP"}, {}},
	};

	/** The salamander and the elder. */
	inline constexpr FClassicFoeKind Salamanders[] = {
		{0x50, {80, 80, 5, 60, 6, 0}, {"SALAMANDER.MBP", "SALAMANDER.FTP"}, {}},
		{0x50, {150, 120, 20, 60, 6, 0}, {"SALAMANDERELDER.MBP", "SALAMANDERELDER.FTP"}, {}},
	};

	/** The leavanthan's egg. */
	inline constexpr FClassicFoeKind LeavanthanEggs[] = {
		{0x23, {1500, 150, 50, 60, 4, 0}, {"LEAVANTHANEGG.MBP", "LEAVANTHANEGG.FTP"}, {&Plans67, &Plans67, &Plans67, &Plans67, &Plans68, &Plans68, &Plans69, &Plans69, &Plans70, &Plans71, &Plans71, &Plans72, &Plans73, &Plans74, &Plans74, &Plans75, &Plans76, &Plans76, &Plans76, &Plans76}},
	};

	/** Leavanthan, the egg on his head, and what shows on it once he comes out. */
	inline constexpr FClassicFoeKind Leavanthans[] = {
		{0x59, {2000, 0, 0, 60, 1, 0}, {"LEAVANTHAN.MBP", "LEAVANTHAN.FTP"}, {}},
		{0x0, {300, 0, 0, 60, 1, 0}, {"ONMEMORY.MBP", "ONMEMORY.FTP"}, {}},
		{0x0, {120, 0, 0, 60, 1, 0}, {"ONMEMORY.MBP", "ONMEMORY.FTP"}, {}},
	};

	/** Mercedes as a foe, and a shot of hers. */
	inline constexpr FClassicFoeKind MercedesFoes[] = {
		{0x3F, {1600, 180, 20, 60, 1, 0}, {"MERCEDES_ENEMY.MBP", "MERCEDES_ENEMY.FTP"}, {}},
		{0x40, {1, 1, 0, 60, 13, 0}, {"MERCEDES_ENEMY.MBP", "MERCEDES_ENEMY.FTP"}, {}},
	};

	/** Oswald as a foe. */
	inline constexpr FClassicFoeKind OswaldFoes[] = {
		{0x43, {1200, 300, 30, 60, 1, 0}, {"OSWALD_ENEMY.MBP", "OSWALD_ENEMY.FTP"}, {}},
	};

	/** The penitente. */
	inline constexpr FClassicFoeKind Penitentes[] = {
		{0x22, {500, 100, 3, 60, 1, 0}, {"PENITENTE.MBP", "PENITENTE.FTP"}, {&Plans77, &Plans77, &Plans77, &Plans77, &Plans43, &Plans43, &Plans43, &Plans43}},
	};

	/** The wraith, and what is sent of one. */
	inline constexpr FClassicFoeKind Wraiths[] = {
		{0x4C, {1000, 350, 0, 60, 1, 2}, {"WRAITH.MBP", "WRAITH.FTP"}, {}},
		{0x4C, {1, 350, 0, 60, 3, 2}, {"WRAITH_ATTACKER.MBP", "WRAITH.FTP"}, {}},
	};

	/** Odette. */
	inline constexpr FClassicFoeKind Odettes[] = {
		{0x2D, {2000, 300, 15, 60, 1, 2}, {"ODET.MBP", "ODET.FTP"}, {}},
	};

	/** The skulldies: the sorcerer, the weaker mage, and the stronger Verdo, Skulldy and Urdzur, of whom no release has the art. */
	inline constexpr FClassicFoeKind Skulldies[] = {
		{0x2F, {120, 0, 0, 60, 5, 0}, {"SORSAL.MBP", "SORSAL.FTP"}, {}},
		{0x53, {120, 0, 0, 60, 5, 0}, {"MAGE.MBP", "MAGE.FTP"}, {}},
		{0x55, {700, 0, 0, 60, 1, 0}, {"VERDO.MBP", "VERDO.FTP"}, {}},
		{0x56, {700, 0, 0, 60, 1, 0}, {"SKULLDY.MBP", "SKULLDY.FTP"}, {}},
		{0x54, {700, 0, 0, 60, 1, 0}, {"URDZUR.MBP", "URDZUR.FTP"}, {}},
	};

	/** An eye that a skulldy calls. */
	inline constexpr FClassicFoeKind WizardEyes[] = {
		{0x30, {80, 10, 0, 60, 5, 0}, {"WIZERDEYE.MBP", "WIZERDEYE.FTP"}, {}},
	};

	/** The Cauldron; its core, a tentacle, an engine, an arm and its eye; a shot of that, a foot, and the eye as it falls off. */
	inline constexpr FClassicFoeKind Cauldrons[] = {
		{0x32, {4999, 9999, 0, 60, 1, 0}, {"CAULDRON_2.MBP", "CAULDRON.FTP"}, {}},
		{0x33, {4999, 9999, 10, 60, 1, 0}, {"CAULDRON_1.MBP", "CAULDRON.FTP"}, {}},
		{0x33, {70, 9999, 10, 60, 13, 0}, {"CAULDRON_1.MBP", "CAULDRON.FTP"}, {}},
		{0x33, {1, 9999, 10, 60, 13, 0}, {"CAULDRON_1.MBP", "CAULDRON.FTP"}, {}},
		{0x33, {180, 9999, 50, 60, 13, 0}, {"CAULDRON_1.MBP", "CAULDRON.FTP"}, {}},
		{0x33, {599, 9999, 50, 60, 1, 0}, {"CAULDRON_1.MBP", "CAULDRON.FTP"}, {}},
		{0x0, {1, 1, 0, 60, 13, 0}, {"CAULDRON_1.MBP", "CAULDRON.FTP"}, {}},
		{0x0, {1, 9999, 10, 60, 1, 0}, {"CAULDRON_1.MBP", "CAULDRON.FTP"}, {}},
		{0x0, {599, 9999, 50, 60, 1, 0}, {"CAULDRON_1.MBP", "CAULDRON.FTP"}, {}},
	};

	/** The ghouls: the dog, the bird, the fish. */
	inline constexpr FClassicFoeKind Ghouls[] = {
		{0x38, {1, 1, 1, 60, 14, 0}, {"GHOULS.MBP", "GHOULS.FTP"}, {}},
		{0x39, {1, 1, 1, 60, 14, 0}, {"GHOULS.MBP", "GHOULS.FTP"}, {}},
		{0x3A, {1, 1, 1, 60, 14, 0}, {"GHOULS.MBP", "GHOULS.FTP"}, {}},
	};

	/** The knights' blow, each with his own. */
	inline constexpr FClassicSkill KnightBlows[] = {
		{5, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x10},
		{9, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x10},
		{1, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x10},
	};

	/** The hunter's arrow and the witch's cloud. */
	inline constexpr FClassicSkill ElfBlows[] = {
		{7, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x1F},
		{5, 0x4, 35, 5, 10, 0x10, 0x1.9p+5f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
	};

	/** The unicorn knight's lance, his leap and his charge. */
	inline constexpr FClassicSkill UnicornBlows[] = {
		{8, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x1F},
		{18, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x1F},
		{25, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x1F},
	};

	/** The sheep's butt. */
	inline constexpr FClassicSkill SheepBlow[] = {
		{2, 0x0, 35, 5, 10, 0, 0x1.9p+6f, {}, {-0x1.4p+2f, -0x1.4p+2f}, 99, 0x8},
	};

	/** The fire a habanero mandragora spits. */
	inline constexpr FClassicSkill MandragoraFire[] = {
		{1, 0x0, 25, 5, 10, 0x10, 0x1.9p+5f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
	};

	/** The frogger's leaps, the short and the long, and its tongue. */
	inline constexpr FClassicSkill FroggerBlows[] = {
		{6, 0x5, 0, 10, 10, 0x4, 0x1.4p+2f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{6, 0x5, 0, 10, 10, 0x4, 0x1.4p+4f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{5, 0x4, 35, 5, 10, 0x4, 0x1.ep+4f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
	};

	/** The grizzly's swipe. */
	inline constexpr FClassicSkill GrizzlySwipe[] = {
		{10, 0x4, 35, 5, 10, 0, 0.0f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 0, 0xC},
	};

	/** The grizzly's leap. */
	inline constexpr FClassicSkill GrizzlyLeap[] = {
		{10, 0x5, 35, 15, 10, 0, 0.0f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 0, 0xC},
	};

	/** A bee's sting. */
	inline constexpr FClassicSkill BeeSting[] = {
		{8, 0x4, 35, 5, 10, 0x4, 0x1.9p+4f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x1F},
	};

	/** The manticora's two bites, its swing as it lets its shots go, its leap, and a shot. */
	inline constexpr FClassicSkill ManticoraBlows[] = {
		{10, 0x4, 55, 10, 10, 0, 0.0f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 0, 0xA},
		{10, 0x5, 0, 10, 10, 0, 0.0f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 0, 0x9},
		{8, 0x4, 55, 10, 10, 0, 0.0f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 0, 0x9},
		{0, 0xD, 0, 10, 10, 0x100, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 0, 0xB},
		{3, 0x4, 25, 5, 60, 0x4, 0x1.ep+4f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 0, 0x8},
	};

	/** A small troll's pounce. */
	inline constexpr FClassicSkill SmallTrollBlow[] = {
		{8, 0x4, 25, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xC},
	};

	/** The griffon's peck, its swoop, and its wings as it sheds feathers. */
	inline constexpr FClassicSkill GriffonBlows[] = {
		{5, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xD},
		{15, 0xD, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{5, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
	};

	/** A feather it sheds. */
	inline constexpr FClassicSkill FeatherBlow[] = {
		{5, 0x0, 10, 10, 10, 0, 0.0f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 0, 0xD},
	};

	/** The touch of a flinge. */
	inline constexpr FClassicSkill FlingeTouch[] = {
		{5, 0x4, 55, 5, 10, 0x1, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
	};

	/** How a bugbear stretches out at her, and what its hold of her does. */
	inline constexpr FClassicSkill BugbearStretch[] = {
		{12, 0x1, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
	};
	inline constexpr FClassicSkill BugbearHold[] = {
		{0, 0xD, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {0.0f, -0x1.4p+3f}, 99, 0x8},
	};

	/** A valkyrie's slashes, and her dive. */
	inline constexpr FClassicSkill ValkyrieBlows[] = {
		{5, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x10},
		{7, 0x4, 55, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x1F},
	};

	/** A dwarf's bomb as it bursts, and its smoke after. */
	inline constexpr FClassicSkill DwarfBlows[] = {
		{35, 0x5, 0, 4, 10, 0x10, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x11},
		{10, 0x0, 0, 0, 0, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x11},
	};

	/** The fire a gargoyle spits. */
	inline constexpr FClassicSkill GargoyleFire[] = {
		{3, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
	};

	/** Creeps that lash about. */
	inline constexpr FClassicSkill CreepsBlow[] = {
		{2, 0x0, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
	};

	/** A berserker's axe, the ground it comes down on, and its whirl. */
	inline constexpr FClassicSkill BerserkerBlows[] = {
		{8, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xC},
		{18, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xF},
		{25, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
	};

	/** The axe knight's blow, his wide one and his threefold; his whirl, and as he comes down on her; and the ground as he lands. */
	inline constexpr FClassicSkill AxeKnightBlows[] = {
		{8, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x1F},
		{8, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xD},
		{8, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xE},
		{25, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xF},
		{18, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
	};

	/** King Odin's leap, his blow behind, his three ahead and the one below; a slow ray, a fast one, and the end of his chain. */
	inline constexpr FClassicSkill OrdyneBlows[] = {
		{23, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{18, 0x4, 80, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{18, 0x4, 80, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{18, 0x4, 80, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{23, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{18, 0xD, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xB},
		{3, 0x4, 40, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
		{4, 0x4, 40, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
		{35, 0x1, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xB},
	};

	/** A volcane's touch, and how it bursts. */
	inline constexpr FClassicSkill VolcaneBlows[] = {
		{5, 0x0, 35, 5, 10, 0x10, 0x1.9p+5f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{60, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
	};

	/** Galon's claw; a long neck that comes up, and one that is up; a short one; a lone head that comes, and one that is there; one never struck; his steps; his sweep; and his heads as they leave him. */
	inline constexpr FClassicSkill GalonBlows[] = {
		{1, 0x40, 0, 5, 10, 0, 0x1.9p+6f, {}, {}, 10, 0x8},
		{12, 0xD, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xB},
		{3, 0x0, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{5, 0x0, 55, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{18, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xB},
		{3, 0x0, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xC},
		{0, 0x0, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
		{2, 0x0, 25, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
		{8, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{20, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
	};

	/** The touch of a burning. */
	inline constexpr FClassicSkill BurningTouch[] = {
		{5, 0x4, 55, 5, 10, 0x10, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
	};

	/** Oswald's row, the last blow of it, that upward and that from low; his third in the air, and his dive; and in his rage the row, the one upward, that from low, and those from the third in the air on. */
	inline constexpr FClassicSkill OswaldFoeBlows[] = {
		{5, 0x4, 25, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{10, 0x5, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x14},
		{4, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{3, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{8, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{13, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{6, 0x4, 25, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{5, 0x4, 55, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{4, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{8, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
	};

	/** Vulcan's dive and its landing, his fists and a stone they let go, what he holds up on his guard, his stamp and a pillar of it. */
	inline constexpr FClassicSkill VulcanBlows[] = {
		{8, 0x4, 55, 10, 10, 0x10, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x1F},
		{20, 0xD, 0, 15, 10, 0x10, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x1F},
		{10, 0x4, 35, 5, 10, 0x10, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{5, 0x4, 35, 5, 10, 0x10, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{2, 0x0, 35, 5, 10, 0x10, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{15, 0x5, 0, 10, 10, 0x10, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x1F},
		{10, 0x5, 0, 10, 10, 0x10, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
	};

	/** What Belial does with his fists, his hand, his mouth, his shot and its stones. */
	inline constexpr FClassicSkill BelialBlows[] = {
		{5, 0x9, 0, 10, 10, 0x100, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{5, 0x9, 0, 10, 10, 0x100, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{5, 0x9, 0, 10, 10, 0x100, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{5, 0x9, 0, 10, 10, 0x100, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{5, 0x8, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{5, 0x9, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xE},
		{5, 0x9, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{3, 0x8, 0, 0, 0, 0, 0x1.9p+6f, {}, {}, 99, 0x9},
		{0, 0x9, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{10, 0x9, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xB},
		{3, 0x0, 10, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{2, 0x0, 10, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{5, 0x0, 10, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{5, 0x0, 0, 0, 20, 0, 0x1.9p+6f, {-0x1.4p+4f, -0x1.4p+3f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x9},
	};

	/** The ooze's lunge, what it does to the one it holds, and its letting go. */
	inline constexpr FClassicSkill OozeBlows[] = {
		{5, 0x1, 0, 0, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x18},
		{3, 0x0, 0, 0, 10, 0, 0x1.9p+6f, {}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x18},
		{5, 0x1, 0, 0, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x18},
	};

	/** The goblin's stab and its knife, and the stronger one's. */
	inline constexpr FClassicSkill GoblinBlows[] = {
		{5, 0x4, 25, 5, 10, 0x4, 0x1.4p+3f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xC},
		{4, 0x4, 25, 5, 10, 0x4, 0x1.18p+6f, {}, {-0x1p+0f, -0x1p+0f}, 99, 0x1F},
		{8, 0x4, 25, 5, 10, 0x4, 0x1.4p+3f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xC},
		{7, 0x4, 25, 5, 10, 0x4, 0x1.18p+6f, {}, {-0x1p+0f, -0x1p+0f}, 99, 0x1F},
	};

	/** What Velvet does with her chain, on the ground and aloft; what her chains do up there, and her bombs. */
	inline constexpr FClassicSkill VelvetBlows[] = {
		{5, 0x4, 25, 5, 10, 0, 0x1.9p+6f, {-0x1p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x15},
		{4, 0x4, 25, 5, 10, 0, 0x1.9p+6f, {-0x1p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x15},
		{3, 0x4, 25, 5, 10, 0, 0x1.9p+6f, {-0x1.8p+1f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x15},
		{3, 0x4, 25, 5, 10, 0, 0x1.9p+6f, {-0x1.8p+1f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x15},
		{3, 0x4, 25, 5, 10, 0, 0x1.9p+6f, {-0x1.8p+1f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x15},
		{8, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.2p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x14},
		{5, 0x4, 25, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x14},
		{5, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x14},
		{0, 0x4, 0, 0, 0, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{0, 0x4, 0, 0, 0, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{0, 0x4, 0, 0, 0, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{8, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{5, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{3, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{12, 0x40, 80, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x15},
		{10, 0x5, 0, 10, 10, 0x10, 0x1.ep+4f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x11},
		{3, 0x0, 25, 5, 10, 0, 0.0f, {-0x1.cp+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x1F},
		{3, 0x4, 35, 5, 10, 0x4, 0x1.ep+4f, {}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x8},
	};

	/** The troll's blow, its wide one, and its ball. */
	inline constexpr FClassicSkill TrollBlows[] = {
		{3, 0x4, 35, 5, 10, 0x1, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
		{9, 0x5, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+2f, -0x1.4p+4f}, 0, 0x9},
		{5, 0x4, 25, 5, 10, 0x1, 0x1.ep+3f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
	};

	/** The brigand's punch, tackle, stamp and a wave of it; its hammer that comes back, and one that does not; its flame, its leap, its catch, its hold and its letting go. */
	inline constexpr FClassicSkill BrigandBlows[] = {
		{3, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1p+1f, 0x1p+3f}, 99, 0xA},
		{8, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+4f, -0x1.4p+3f}, 99, 0xA},
		{5, 0xD, 0, 10, 10, 0, 0x1.9p+6f, {-0x1p+1f, 0.0f}, {-0x1p+1f, 0x1.4p+2f}, 99, 0xA},
		{3, 0x4, 55, 5, 10, 0, 0x1.9p+6f, {-0x1p+1f, 0.0f}, {-0x1p+1f, -0x1.ep+3f}, 99, 0xA},
		{5, 0x4, 55, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{3, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{2, 0x4, 25, 5, 10, 0x20, 0x1.ep+4f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{8, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1p+1f, -0x1.ep+3f}, 99, 0xB},
		{5, 0xC, 0, 0, 0, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
		{3, 0x8, 0, 0, 0, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
		{5, 0x9, 0, 0, 0, 0, 0x1.9p+6f, {}, {-0x1.ep+3f, 0x1.4p+4f}, 99, 0x8},
	};

	/** A warrior's axe thrown or fallen, its slashes, the first, the next and the last, and its charge. */
	inline constexpr FClassicSkill WarriorBlows[] = {
		{6, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xE},
		{8, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.8p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x10},
		{12, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.cp+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x10},
		{30, 0x4, 55, 15, 10, 0, 0x1.9p+6f, {-0x1p+3f, 0.0f}, {-0x1.8p+1f, -0x1.8p+1f}, 99, 0xC},
		{6, 0xD, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.8p+3f, 0.0f}, {-0x1.ep+3f, -0x1.8p+3f}, 99, 0x9},
	};

	/** The darkstalker's punch, its sinking and its rising, what it spits, the geist's bite, and their rising after a fall. */
	inline constexpr FClassicSkill GeistBlows[] = {
		{5, 0x4, 55, 5, 10, 0, 0.0f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x9},
		{4, 0x4, 55, 5, 10, 0, 0.0f, {-0x1.4p+2f, 0.0f}, {-0x1p+1f, -0x1.ep+3f}, 10, 0x9},
		{10, 0x5, 0, 10, 10, 0, 0.0f, {-0x1.4p+2f, 0.0f}, {-0x1p+1f, -0x1.ep+3f}, 10, 0xC},
		{3, 0x4, 35, 5, 10, 0x4, 0x1.4p+2f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x22},
		{5, 0x40, 35, 5, 10, 0, 0.0f, {-0x1p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x10},
		{8, 0x4, 55, 10, 10, 0, 0.0f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0xC},
	};

	/** The fire a salamander spits, its ball in flight and on the ground, and its pillar of fire: each with the elder's. */
	inline constexpr FClassicSkill SalamanderBlows[] = {
		{3, 0x4, 35, 5, 10, 0x10, 0x1.4p+5f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{5, 0x4, 35, 5, 10, 0x10, 0x1.4p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{2, 0x4, 35, 5, 10, 0x10, 0x1.4p+5f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{4, 0x4, 35, 5, 10, 0x10, 0x1.4p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{2, 0x4, 35, 5, 10, 0x10, 0x1.4p+6f, {-0x1.8p+1f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{4, 0x4, 35, 5, 10, 0x10, 0x1.8cp+6f, {-0x1.8p+1f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{6, 0x4, 35, 5, 10, 0x10, 0x1.ep+4f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{8, 0x0, 55, 5, 10, 0x10, 0x1.9p+5f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
	};

	/** The egg's bite and its butt, the ray ahead and the one that sweeps down, its breath, its ball of fire, and its run. */
	inline constexpr FClassicSkill EggBlows[] = {
		{30, 0x8, 10, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x8},
		{15, 0x1, 10, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x8},
		{18, 0x9, 10, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x9},
		{23, 0x9, 10, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x9},
		{5, 0x8, 10, 2, 1, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0xA},
		{50, 0x9, 10, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0xB},
		{25, 0x9, 10, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x8},
	};

	/** A shot of Mercedes's, and one she has loaded. */
	inline constexpr FClassicSkill MercedesShotBlows[] = {
		{4, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x16},
		{20, 0x5, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x17},
	};

	/** Wagner's wings as he rises and lands, his breath, his charge, a whirlwind of his, and fire that falls from the sky. */
	inline constexpr FClassicSkill WagnerBlows[] = {
		{10, 0xD, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xB},
		{8, 0x0, 80, 10, 10, 0x30, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{20, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.ep+3f, -0x1.ep+3f}, 99, 0xB},
		{12, 0x9, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.8p+2f, -0x1.ep+4f}, 99, 0x9},
		{3, 0x4, 35, 5, 10, 0x10, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
	};

	/** Darkover's bite, his landing, his right, that once he has roared, and his left; the ring of fire, the flame, the ball; the cube of ice and its pieces, the pillar, the needle; the stream of poison and the gas; his clash, the fire's, and the poison's as it rises and as it falls. */
	inline constexpr FClassicSkill DarkoverBlows[] = {
		{3, 0x4, 55, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xC},
		{15, 0xD, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xB},
		{5, 0x4, 55, 10, 10, 0, 0x1.9p+6f, {-0x1.ep+3f, 0.0f}, {-0x1.4p+4f, -0x1.4p+3f}, 99, 0xB},
		{5, 0x4, 80, 10, 10, 0x8, 0x1.9p+6f, {-0x1.ep+3f, 0.0f}, {-0x1.4p+4f, -0x1.4p+3f}, 99, 0xB},
		{12, 0xD, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.8p+1f, 0.0f}, 99, 0xA},
		{5, 0x4, 55, 5, 10, 0x10, 0x1.ep+4f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{1, 0x40, 25, 5, 10, 0x10, 0x1.9p+5f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x11},
		{5, 0x5, 0, 10, 10, 0x10, 0x1.4p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.8p+1f, -0x1.ep+3f}, 99, 0x11},
		{5, 0x4, 55, 10, 10, 0x2, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{3, 0x4, 35, 5, 10, 0x1, 0x1.9p+5f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{1, 0x0, 35, 5, 10, 0x1, 0x1.ep+4f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{5, 0x4, 55, 10, 10, 0x2, 0x1.9p+5f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
		{1, 0x0, 35, 5, 10, 0x4, 0x1.ep+4f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{1, 0x40, 25, 5, 10, 0x8, 0x1.9p+5f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
		{25, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xB},
		{1, 0x40, 25, 5, 10, 0x10, 0x1.9p+5f, {}, {0.0f, -0x1.4p+3f}, 99, 0x11},
		{1, 0xD, 0, 5, 10, 0x4, 0x1.ep+4f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
		{1, 0x48, 25, 5, 10, 0x8, 0x1.9p+5f, {}, {}, 99, 0x8},
	};

	/** Onyx's leap, his hand, that struck up, the fire he splashes and that thrown high; a ball of his; the wall, and what is farther off in it; his dash, the leap out of it, and the dash while he burns; his fists as they leave him; a fist, one that hits whom the other holds, and one struck off; a flame. */
	inline constexpr FClassicSkill OnyxBlows[] = {
		{18, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.9p+4f, -0x1p+3f}, 10, 0xB},
		{10, 0x5, 0, 10, 10, 0x30, 0x1.9p+5f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x9},
		{15, 0x5, 0, 15, 10, 0x30, 0x1.9p+5f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+3f, -0x1.ep+4f}, 10, 0xA},
		{10, 0x5, 0, 10, 10, 0x10, 0x1.ep+4f, {-0x1.4p+3f, 0.0f}, {-0x1.ep+3f, -0x1.ep+3f}, 10, 0x11},
		{30, 0xD, 0, 15, 10, 0x20, 0x1.9p+5f, {-0x1.ep+3f, 0.0f}, {-0x1.4p+4f, -0x1.4p+4f}, 10, 0x11},
		{5, 0x4, 55, 5, 10, 0x10, 0x1.4p+3f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x11},
		{2, 0x0, 25, 5, 10, 0x10, 0x1.4p+3f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+2f, -0x1.4p+2f}, 10, 0x11},
		{2, 0x0, 25, 5, 10, 0x10, 0x1.4p+3f, {0x1.4p+2f, 0.0f}, {0x1.4p+2f, -0x1.4p+2f}, 10, 0x11},
		{20, 0xD, 0, 15, 10, 0x10, 0x1.4p+3f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+4f, -0x1.4p+3f}, 10, 0x9},
		{25, 0xD, 0, 15, 10, 0x10, 0x1.4p+3f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+4f, -0x1.4p+3f}, 10, 0xA},
		{4, 0x0, 35, 10, 10, 0x20, 0x1.9p+5f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x11},
		{15, 0xD, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
		{15, 0x9, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{0, 0xD, 0, 0, 10, 0, 0x1.9p+6f, {0.0f, -0x1.ep+4f}, {0.0f, -0x1.ep+4f}, 10, 0x8},
		{99, 0x0, 0, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xA},
		{3, 0x4, 35, 5, 10, 0x10, 0x1.18p+5f, {-0x1p+1f, 0.0f}, {-0x1.8p+1f, -0x1.8p+1f}, 10, 0x11},
	};

	/** Leavanthan's bite as he catches her, shakes her and lets her go; his breath, and what throws her out of it; his back, his tail, a thunderbolt, a spark; a bullet that bursts, and one that flies; his roar as he is struck. */
	inline constexpr FClassicSkill LeavanthanBlows[] = {
		{6, 0xC, 0, 0, 10, 0, 0.0f, {}, {}, 0, 0x3},
		{2, 0x8, 0, 0, 10, 0, 0.0f, {}, {}, 0, 0x3},
		{8, 0xD, 0, 0, 10, 0, 0.0f, {}, {}, 0, 0x3},
		{3, 0x8, 0, 5, 5, 0, 0.0f, {-0x1.4p+2f, 0.0f}, {}, 0, 0x3},
		{15, 0x9, 0, 15, 0, 0, 0.0f, {}, {0x1.ep+3f, 0.0f}, 0, 0x3, 0x800},
		{5, 0x0, 25, 5, 10, 0, 0.0f, {-0x1p+1f, 0.0f}, {}, 0, 0x3},
		{10, 0xD, 0, 10, 10, 0, 0.0f, {}, {-0x1.8p+1f, -0x1.2p+4f}, 0, 0x3},
		{15, 0xD, 0, 15, 10, 0, 0.0f, {}, {0.0f, -0x1.4p+3f}, 0, 0x3},
		{3, 0x0, 25, 5, 10, 0, 0.0f, {}, {}, 0, 0x3},
		{8, 0x5, 0, 10, 10, 0, 0.0f, {}, {}, 0, 0x3},
		{8, 0x4, 35, 5, 10, 0, 0.0f, {}, {}, 0, 0x3},
		{0, 0xD, 0, 15, 10, 0, 0.0f, {}, {}, 0, 0x3, 0xA00},
	};

	/** What the Cauldron's four arms do; a shot of its eye, and its blast; a foot as it comes up, and that is up; its engines, and its body. */
	inline constexpr FClassicSkill CauldronBlows[] = {
		{2, 0x0, 8, 2, 10, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+2f, -0x1.4p+4f}, 5, 0x1F},
		{2, 0x0, 8, 2, 10, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+2f, -0x1.4p+4f}, 15, 0xC},
		{10, 0x4, 1000, 20, 30, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+2f, -0x1.4p+4f}, 10, 0xA, 0x1},
		{1, 0x40, 0, 2, 10, 0x1, 0x1.4p+3f, {}, {-0x1.4p+2f, -0x1.4p+4f}, 10, 0x8},
		{10, 0x0, 30, 0, 60, 0x10, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+2f, -0x1.4p+4f}, 10, 0x21},
		{50, 0x9, 1000, 0, 60, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+4f, -0x1.4p+5f}, 10, 0xB},
		{10, 0x0, 1000, 0, 60, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+2f, -0x1.4p+4f}, 10, 0xA},
		{2, 0x0, 10, 10, 20, 0, 0x1.9p+6f, {-0x1.4p+2f, 0.0f}, {-0x1.4p+2f, -0x1.4p+4f}, 10, 0x9},
		{1, 0x40, 0, 0, 4, 0, 0x1.4p+3f, {-0x1p+0f, 0.0f}, {-0x1.4p+2f, -0x1.4p+4f}, 10, 0x8},
		{10, 0x1, 1000, 0, 30, 0, 0x1.9p+6f, {}, {}, 10, 0xA, 0x1},
	};

	/** The touch of a ghoul. */
	inline constexpr FClassicSkill GhoulTouch[] = {
		{1, 0x0, 25, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+1f, 0.0f}, {-0x1.4p+2f, -0x1.4p+2f}, 99, 0x8},
	};

	/** A wraith's parry and its coming back after, its claw and what that leaves, its sweep and its whirl, its hands, the four of its coming back after them, its shot and its letting go. */
	inline constexpr FClassicSkill WraithBlows[] = {
		{10, 0xD, 0, 15, 10, 0x4, 0x1.4p+5f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0xA},
		{10, 0x4, 55, 10, 10, 0, 0.0f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x9},
		{5, 0xC, 55, 10, 10, 0, 0x1.9p+5f, {-0x1.8p+1f, 0.0f}, {-0x1.8p+1f, 0.0f}, 10, 0xA},
		{6, 0x4, 80, 10, 10, 0x4, 0x1.18p+5f, {-0x1.4p+2f, 0.0f}, {-0x1.8p+1f, -0x1.4p+4f}, 10, 0xA},
		{4, 0x4, 55, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xC},
		{15, 0x5, 0, 15, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
		{1, 0x0, 35, 5, 10, 0, 0.0f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x9},
		{2, 0x4, 25, 5, 10, 0, 0.0f, {-0x1p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x10},
		{2, 0x4, 25, 5, 10, 0, 0.0f, {-0x1p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x10},
		{2, 0x4, 25, 5, 10, 0, 0.0f, {-0x1p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x10},
		{2, 0x4, 25, 5, 10, 0, 0.0f, {-0x1p+2f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0x10},
		{8, 0x5, 0, 10, 10, 0, 0.0f, {-0x1p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 10, 0xE},
		{3, 0x0, 55, 5, 10, 0x4, 0x1.9p+4f, {-0x1.8p+1f, 0.0f}, {-0x1.8p+1f, -0x1.4p+2f}, 10, 0x9},
		{4, 0x0, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x8},
	};

	/** Odette's call, her weapon, the spider she is, her change into it, and the one she sends below. */
	inline constexpr FClassicSkill OdetteBlows[] = {
		{3, 0x9, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0x9},
		{10, 0x1, 0, 10, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xC},
		{2, 0x0, 25, 5, 10, 0, 0x1.9p+6f, {-0x1p+1f, 0.0f}, {-0x1.8p+1f, 0.0f}, 99, 0x9},
		{0, 0x9, 0, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+4f, 0.0f}, {-0x1.4p+4f, -0x1.4p+3f}, 99, 0x9},
		{10, 0x0, 25, 5, 10, 0, 0x1.9p+6f, {-0x1p+1f, 0.0f}, {-0x1p+1f, 0.0f}, 99, 0xB},
	};

	/** A skulldy's sword, a stronger one's, a sword struck off, the shot of an eye, and thunder. */
	inline constexpr FClassicSkill SkulldyBlows[] = {
		{3, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xD},
		{10, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xD},
		{15, 0x4, 35, 5, 10, 0, 0x1.9p+6f, {-0x1.4p+3f, 0.0f}, {-0x1.4p+3f, -0x1.4p+3f}, 99, 0xD},
		{2, 0x4, 35, 5, 10, 0x100, 0x1.4p+4f, {}, {}, 10, 0x8},
		{5, 0x4, 55, 5, 10, 0x4, 0x1.ep+5f, {}, {}, 10, 0x8},
	};

	/** How a knight is about his moves, walks and runs. */
	inline constexpr FClassicFoeMotion KnightRests{0x1p-1f, 0x1.4p+4f, 0.0f, 0.0f, 0x1.99999ap-4f, 0.0f, 0.0f, 0.0f, 0x1.99999ap-5f, 0.0f};
	inline constexpr FClassicFoeMotion KnightWalks{0x1p-1f, 0x1.4p+4f, 0x1.99999ap-1f, 0x1.8p+2f, 0x1.99999ap-2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion KnightRuns{0x1p-1f, 0x1.4p+4f, 0x1.99999ap-1f, 0x1.4p+3f, 0x1.99999ap-2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How an elf flies ahead and back, and springs back and away. */
	inline constexpr FClassicFoeMotion ElfFlies{0x1.99999ap-3f, 0x1.9p+6f, 0x1.ccccccp-1f, 0x1.4p+3f, 0x1.99999ap-3f, 0.0f, 0x1.99999ap-2f, 0x1.4p+1f, 0x1.47ae14p-5f, 0.0f};
	inline constexpr FClassicFoeMotion ElfBacks{0.0f, 0.0f, 0x1p-1f, 0x1.cp+2f, 0x1.99999ap-3f, 0.0f, 0x1.99999ap-2f, 0x1.4p+1f, 0x1.47ae14p-5f, 0.0f};
	inline constexpr FClassicFoeMotion ElfSpringsBack{0x1.99999ap-2f, 0x1.8p+1f, -0x1.9p+6f, 0x1p+3f, 0x1.333334p-4f, 0.0f, -0x1.9p+6f, 0x1.cp+2f, 0x1.47ae14p-5f, 0.0f};
	inline constexpr FClassicFoeMotion ElfSpringsAway{0x1.99999ap-2f, 0x1.8p+1f, -0x1.9p+6f, 0x1.4p+3f, 0x1.333334p-4f, 0.0f, -0x1.9p+6f, 0x1.4p+3f, 0x1.47ae14p-5f, 0.0f};

	/** How the unicorn is about its moves, leaps and charges. */
	inline constexpr FClassicFoeMotion UnicornRests{0x1p-1f, 0x1.4p+3f, 0.0f, 0.0f, 0x1.99999ap-3f, 0.0f, 0.0f, 0.0f, 0x1.99999ap-5f, 0.0f};
	inline constexpr FClassicFoeMotion UnicornLeapsBy{0x1.4p+3f, 0x1.9p+5f, 0.0f, 0.0f, 0.0f, 0.0f, -0x1.9p+5f, 0x1.9p+5f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion UnicornCharges{0.0f, 0.0f, 0x1p+1f, 0x1.8p+3f, 0x1.333334p-3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How the sheep runs, and the hen walks and runs by. */
	inline constexpr FClassicFoeMotion SheepRuns{0x1.333334p-2f, 0x1.9p+6f, 0x1p-1f, 0x1p+2f, 0x1p-2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion HenWalksBy{0x1.333334p-2f, 0x1.9p+6f, 0x1p-2f, 0x1p+0f, 0x1.99999ap-4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion HenRunsBy{0x1.333334p-2f, 0x1.9p+6f, 0x1p-2f, 0x1.4p+2f, 0x1.99999ap-4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How the ooze creeps, and goes as it parts and comes together. */
	inline constexpr FClassicFoeMotion OozeCreeps{0x1.99999ap-1f, 0x1.4p+4f, 0x1.99999ap-3f, 0x1.cp+0f, 0x1.99999ap-5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion OozeGathers{0x1.99999ap-1f, 0x1.4p+4f, 0x1.8p+0f, 0x1.2p+2f, 0x1.1eb852p-2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How a goblin is about its moves. */
	inline constexpr FClassicFoeMotion GoblinMoves{0x1p-1f, 0x1.4p+4f, 0x1p+0f, 0x1p+3f, 0x1.333334p-3f, 0.0f, 0.0f, 0.0f, 0x1.99999ap-5f, 0.0f};

	/** How Velvet is about her moves, springs out of a swing, and is thrown. */
	inline constexpr FClassicFoeMotion VelvetMoves{0x1.ccccccp-2f, 0x1.8p+2f, 0x1p-1f, 0x1.8p+2f, 0x1.666666p-2f, 0.0f, -0x1.4p+4f, 0x1.cp+3f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion VelvetSprings{0.0f, 0.0f, 0x1p+3f, 0x1.9p+6f, 0.0f, 0.0f, -0x1.8p+3f, 0x1.9p+6f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion VelvetIsThrown{0x1.ccccccp-2f, 0x1.9p+6f, 0x1p-1f, 0x1.8p+2f, 0x1.666666p-2f, 0.0f, -0x1.4p+4f, 0x1.cp+3f, 0.0f, 0.0f};

	/** How the troll is about its moves, goes, hops back and is thrown. */
	inline constexpr FClassicFoeMotion TrollStands{0x1.333334p-1f, 0x1.8cp+6f, 0.0f, 0.0f, 0x1p-1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion TrollGoes{0x1.333334p-1f, 0x1.8p+3f, 0x1.4p+1f, 0x1.4p+1f, 0.0f, 0.0f, -0x1.8p+3f, 0x1.4p+4f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion TrollHopsBack{0x1.333334p-1f, 0x1.8p+3f, -0x1.4p+2f, 0x1.4p+3f, 0x1p+0f, 0.0f, -0x1.8p+3f, 0x1.4p+4f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion TrollIsThrown{0x1p+0f, 0x1.4p+3f, -0x1.4p+2f, 0x1.4p+2f, 0x1.333334p-3f, 0.0f, -0x1.4p+3f, 0x1.4p+3f, 0.0f, 0.0f};

	/** How a small troll is about its moves, and pounces. */
	inline constexpr FClassicFoeMotion SmallTrollMoves{0x1.333334p-1f, 0x1.8cp+6f, 0x1p-1f, 0x1.2p+2f, 0x1.333334p-2f, 0.0f, -0x1.ep+3f, 0x1.4p+4f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion SmallTrollPounces{0x1p+0f, 0x1.8cp+6f, 0x1p+3f, 0x1p+3f, 0x1.333334p-2f, 0.0f, -0x1.8p+3f, 0x1.4p+4f, 0.0f, 0.0f};

	/** How the griffon hovers, flies, rests, walks, staggers, is thrown, pecks, swoops and sheds. */
	inline constexpr FClassicFoeMotion GriffonHovers{0x1.99999ap-4f, 0x1p+0f, 0x1.cp+1f, 0x1p+2f, 0x1.47ae14p-5f, 0.0f, -0x1p+2f, 0x1.cp+2f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion GriffonFlies{0x1.99999ap-4f, 0x1p+0f, 0x1.cp+1f, 0x1p+3f, 0x1.47ae14p-5f, 0.0f, -0x1p+2f, 0x1.cp+2f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion GriffonRests{0x1.47ae14p-7f, 0x1p+0f, 0.0f, 0.0f, 0x1p-2f, 0.0f, 0.0f, 0.0f, 0x1.99999ap-5f, 0.0f};
	inline constexpr FClassicFoeMotion GriffonWalks{0.0f, 0.0f, 0x1.ep+3f, 0x1.ep+3f, 0x1p-2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion GriffonStaggers{0.0f, 0.0f, -0x1.4p+3f, 0x1.4p+3f, 0x1p-1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion GriffonIsThrown{0x1p-1f, 0x1.4p+3f, -0x1.4p+1f, 0x1.cp+1f, 0x1p+1f, 0.0f, -0x1.4p+3f, 0x1.4p+3f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion GriffonPecks{0.0f, 0.0f, 0.0f, 0.0f, 0x1p-2f, 0.0f, 0.0f, 0.0f, 0x1.99999ap-4f, 0.0f};
	inline constexpr FClassicFoeMotion GriffonSwoops{0.0f, 0.0f, 0x1p+2f, 0x1.4p+3f, 0x1.99999ap-3f, 0x1p+0f, 0x1p+2f, 0x1.8p+2f, 0x1.99999ap-4f, 0x1p-1f};
	inline constexpr FClassicFoeMotion GriffonSheds{0.0f, 0.0f, 0.0f, 0.0f, 0x1.99999ap-5f, 0.0f, 0.0f, 0.0f, 0x1.99999ap-5f, 0.0f};

	/** How a bugbear is about its moves. */
	inline constexpr FClassicFoeMotion BugbearMoves{0x1.9p+6f, 0x1.9p+6f, 0x1.99999ap-4f, 0x1.99999ap-1f, 0x1.47ae14p-7f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How a berserker is about its moves, leaps (and where foes flinch), and whirls. */
	inline constexpr FClassicFoeMotion BerserkerMoves{0x1p-1f, 0x1.4p+3f, 0.0f, 0.0f, 0x1.99999ap-3f, 0.0f, 0.0f, 0.0f, 0x1.99999ap-5f, 0.0f};
	inline constexpr FClassicFoeMotion BerserkerLeaps{0x1.4p+3f, 0x1.9p+5f, 0.0f, 0.0f, 0.0f, 0.0f, -0x1.9p+5f, 0x1.9p+5f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion BerserkerLeapsSlower{0x1p+1f, 0x1.9p+5f, 0.0f, 0.0f, 0.0f, 0.0f, -0x1.9p+5f, 0x1.9p+5f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion BerserkerWhirls{0.0f, 0.0f, 0x1.b33334p-1f, 0x1.ep+3f, 0x1.99999ap-3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How the axe knight is about his moves, and leaps. */
	inline constexpr FClassicFoeMotion AxeKnightMoves{0x1p-1f, 0x1.4p+3f, 0.0f, 0.0f, 0x1.99999ap-3f, 0.0f, 0.0f, 0.0f, 0x1.99999ap-5f, 0.0f};
	inline constexpr FClassicFoeMotion AxeKnightLeaps{0x1.4p+3f, 0x1.9p+5f, 0.0f, 0.0f, 0.0f, 0.0f, -0x1.9p+5f, 0x1.9p+5f, 0.0f, 0.0f};

	/** How Oswald is about his moves in his rage and out of it; as his blows carry him, out of it and in it; as he strikes the third time in the air, and dives. */
	inline constexpr FClassicFoeMotion OswaldRages{0x1.99999ap-2f, 0x1.4p+3f, 0x1p+1f, 0x1.ep+3f, 0x1p+0f, 0.0f, -0x1.8p+3f, 0x1.9p+6f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion OswaldMoves{0x1p-1f, 0x1.ep+4f, 0x1.8p-1f, 0x1.4p+3f, 0x1p-1f, 0.0f, -0x1.ep+3f, 0x1.9p+6f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion OswaldLunges{0.0f, 0.0f, 0x1p+3f, 0x1p+3f, 0x1p-1f, 0.0f, 0x1.19999ap-1f, 0x1.9p+6f, 0x1.99999ap-5f, 0.0f};
	inline constexpr FClassicFoeMotion OswaldLungesInRage{0.0f, 0.0f, 0x1.ap+3f, 0x1.ap+3f, 0x1p-1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion OswaldStrikesAloft{0.0f, 0.0f, 0x1.ep+3f, 0x1.ep+3f, 0x1p-1f, 0.0f, 0x1.19999ap-1f, 0x1.9p+6f, 0x1.99999ap-5f, 0.0f};
	inline constexpr FClassicFoeMotion OswaldDives{0x1p-1f, 0x1.ep+4f, 0x1.4p+2f, 0x1.4p+4f, 0x1p-1f, 0.0f, 0x1p+0f, 0x1.4p+4f, 0x1.333334p-2f, 0.0f};

	/** How a valkyrie is about her moves, steps on her guard, glides, takes off and dives. */
	inline constexpr FClassicFoeMotion ValkyrieMoves{0x1.666666p-2f, 0x1.4p+4f, 0x1.666666p-1f, 0x1.4p+3f, 0x1.333334p-2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion ValkyrieGuards{0x1.9p+6f, 0x1.4p+4f, 0x1.8p+1f, 0x1p+0f, 0x1.0624dep-10f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion ValkyrieGlides{0x1.99999ap-3f, 0x1.8p+0f, 0x1.333334p-2f, 0x1.ep+3f, 0x1.47ae14p-4f, 0.0f, -0x1.8p+0f, 0x1.2p+2f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion ValkyrieTakesOff{0x1.99999ap-3f, 0x1.4p+3f, 0x1.666666p-2f, 0x1.8p+2f, 0x1.99999ap-3f, 0.0f, -0x1.9p+6f, 0x1.4p+3f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion ValkyrieDives{0.0f, 0x1.4p+4f, -0x1.333334p-2f, 0x1.cp+1f, 0x1.0624dep-10f, 0.0f, -0x1.666666p-2f, 0x1.e66666p+1f, 0x1.0624dep-10f, 0.0f};

	/** How the brigand is about its moves, tackles and leaps, and its hammers and shields. */
	inline constexpr FClassicFoeMotion BrigandMoves{0x1p+0f, 0x1.9p+6f, 0.0f, 0.0f, 0x1p+0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion BrigandTackles{0x1p+0f, 0x1.9p+6f, 0x1.4p+3f, 0x1.9p+4f, 0x1p+1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion BrigandLeaps{0x1p+0f, 0x1.9p+6f, 0x1.f38p+9f, 0x1.ap+3f, 0x1p+0f, 0.0f, -0x1.1p+4f, 0x1.1p+4f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion BrigandHammers{0x1.333334p-2f, 0x1.9p+6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion BrigandShields{0x1.333334p-2f, 0x1.4p+4f, 0.0f, 0.0f, 0x1.99999ap-4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How a gargoyle is about its moves. */
	inline constexpr FClassicFoeMotion GargoyleMoves{0x1.4p+3f, 0x1.4p+3f, 0x1.99999ap-4f, 0x1.8p+1f, 0x1.99999ap-5f, 0.0f, 0x1.333334p-2f, 0x1p+1f, 0x1.1eb852p-4f, 0.0f};

	/** How the jug of a valkyrie falls. */
	inline constexpr FClassicFoeMotion JugFalls{0x1.333334p-2f, 0x1.4p+4f, 0.0f, 0.0f, 0x1.99999ap-4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How a warrior is about its moves and goes ahead, back, runs, and goes back on its guard; and its axe. */
	inline constexpr FClassicFoeMotion WarriorMoves{0x1.666666p-1f, 0x1.ep+3f, 0x1.666666p-1f, 0x1.8p+1f, 0x1.99999ap-3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion WarriorBacks{0x1.666666p-1f, 0x1.ep+3f, 0x1.666666p-2f, 0x1p+1f, 0x1.333334p-2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion WarriorRuns{0x1.666666p-1f, 0x1.ep+3f, 0x1p+0f, 0x1.cp+2f, 0x1.99999ap-3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion WarriorBacksOnGuard{0x1.666666p-1f, 0x1.ep+3f, 0x1.333334p+0f, 0x1.333334p+0f, 0x1.0a3d7p-3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion WarriorAxeFalls{0x1p-1f, 0x1.f38p+9f, 0x1.4p+3f, 0x1.f38p+9f, 0.0f, 0.0f, -0x1.ep+3f, 0x1.f38p+9f, 0.0f, 0.0f};

	/** How the darkstalker and the geist are about their moves, and struck; and what the first spits. */
	inline constexpr FClassicFoeMotion DarkstalkerMoves{0x1p+0f, 0x1.f38p+9f, -0x1.8p+3f, 0x1.8p+3f, 0x1.8p-1f, 0.0f, -0x1.8p+3f, 0x1.8p+3f, 0x1.47ae14p-7f, 0.0f};
	inline constexpr FClassicFoeMotion GeistMoves{0x1p+0f, 0x1.f38p+9f, 0x1.333334p-3f, 0x1.4p+2f, 0x1.eb851ep-7f, 0.0f, 0x1.333334p-2f, 0x1p+1f, 0x1.99999ap-6f, 0.0f};
	inline constexpr FClassicFoeMotion GeistIsStruck{0x1p+0f, 0x1.f38p+9f, -0x1.8p+3f, 0x1.8p+3f, 0x1.8p-1f, 0.0f, -0x1.8p+3f, 0x1.8p+3f, 0x1.47ae14p-7f, 0.0f};
	inline constexpr FClassicFoeMotion SpittleFalls{0x1.333334p-2f, 0x1p+5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How King Odin is about his moves, jumps, and leaps at her. */
	inline constexpr FClassicFoeMotion OrdyneMoves{0x1.333334p-2f, 0x1.4p+3f, 0x1.4p+1f, 0x1.2p+4f, 0x1p+0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion OrdyneJumps{0x1.f38p+9f, 0x1.ep+4f, 0.0f, 0.0f, 0.0f, 0.0f, -0x1.f38p+9f, 0x1.ep+4f, 0.0f, -0x1.f38p+9f};
	inline constexpr FClassicFoeMotion OrdyneLeaps{0x1.6p+1f, 0x1.4p+5f, 0x1.4p+3f, 0x1.4p+3f, 0x1.99999ap+0f, 0.0f, -0x1.f38p+9f, 0x1.1p+4f, 0.0f, -0x1.f38p+9f};

	/** How a volcane lands, and is about its other moves. */
	inline constexpr FClassicFoeMotion VolcaneLands{0x1.333334p-2f, 0x1.4p+4f, 0x1.99999ap-2f, 0x1.8p+2f, 0x1.99999ap-4f, 0.0f, -0x1p+1f, 0x1.4p+4f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion VolcaneMoves{0x1.99999ap-3f, 0x1.4p+4f, 0x1.333334p-2f, 0x1p+2f, 0x1p-2f, 0.0f, -0x1p+3f, 0x1p+3f, 0.0f, 0.0f};

	/** How Vulcan is about his moves, dives, goes on out of a dive, strikes or guards, springs back, and falls dead. */
	inline constexpr FClassicFoeMotion VulcanMoves{0x1.4p+1f, 0x1.ep+4f, 0x1.333334p-1f, 0x1p+3f, 0x1.333334p-2f, 0.0f, 0x1.333334p-1f, 0x1.8p+2f, 0x1.333334p-2f, 0.0f};
	inline constexpr FClassicFoeMotion VulcanDives{0.0f, 0.0f, 0x1p+1f, 0x1.4p+4f, 0x1p-1f, 0.0f, 0x1p+0f, 0x1p+1f, 0x1.47ae14p-7f, 0.0f};
	inline constexpr FClassicFoeMotion VulcanEndsDive{0x1p-1f, 0x1.4p+2f, 0x1.9p+6f, 0x1.4p+4f, 0x1p-1f, 0.0f, -0x1.9p+6f, 0x1.4p+3f, 0x1.47ae14p-7f, 0.0f};
	inline constexpr FClassicFoeMotion VulcanStrikes{0.0f, 0.0f, 0x1.99999ap-3f, 0x1.8p+1f, 0x1.333334p-3f, 0.0f, 0x1.70a3d8p-3f, 0x1p+1f, 0x1.333334p-3f, 0.0f};
	inline constexpr FClassicFoeMotion VulcanSpringsBack{0x1p-1f, 0x1.4p+1f, -0x1.9p+6f, 0x1.ep+3f, 0x1p-1f, 0.0f, -0x1.9p+6f, 0x1.4p+3f, 0x1.47ae14p-7f, 0.0f};
	inline constexpr FClassicFoeMotion VulcanFallsDead{0x1p-1f, 0x1.4p+4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How Wagner is about his moves, reared up or backing, walks, goes on as he breathes, and charges. */
	inline constexpr FClassicFoeMotion WagnerMoves{0x1.99999ap-4f, 0x1p+0f, 0.0f, 0x1.9p+6f, 0x1.47ae14p-4f, 0.0f, -0x1p-1f, 0x1p+2f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion WagnerFlaps{0x1.99999ap-4f, 0x1p+0f, 0x1.4cccccp-1f, 0x1.ap+3f, 0x1.70a3d8p-5f, 0.0f, -0x1p-1f, 0x1p+2f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion WagnerWalks{0x1.99999ap-4f, 0x1p+0f, 0x1.70a3d8p-1f, 0x1.ep+3f, 0x1.99999ap-5f, 0.0f, -0x1p-1f, 0x1p+2f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion WagnerBreathes{0x1.99999ap-5f, 0x1p-1f, 0x1p+0f, 0x1.ep+3f, 0x1.99999ap-5f, 0.0f, -0x1.99999ap-2f, 0x1.4p+3f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion WagnerCharges{0x1p-2f, 0x1.4p+4f, 0x1p-1f, 0x1.9p+4f, 0x1.eb851ep-4f, 0.0f, -0x1.99999ap-2f, 0x1.4p+3f, 0.0f, 0.0f};

	/** How Galon is about his moves. */
	inline constexpr FClassicFoeMotion GalonMoves{0x1p+1f, 0x1.9p+6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How Darkover is about his moves; a ball of his that follows, one that bursts and its pieces, one that walks, and a head he has lost. */
	inline constexpr FClassicFoeMotion DarkoverMoves{0x1p+1f, 0x1.9p+6f, 0x1.08p+5f, 0x1.08p+5f, 0x1p+0f, 0.0f, -0x1.f38p+9f, 0x1.18p+6f, 0x1.47ae14p-7f, 0.0f};
	inline constexpr FClassicFoeMotion DarkoverBallFollows{0.0f, 0.0f, 0x1.333334p-3f, 0x1.4p+4f, 0x1.a36e2ep-14f, 0.0f, 0x1.99999ap-5f, 0x1.4p+2f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion DarkoverBallFalls{0x1.99999ap-5f, 0x1.9p+6f, 0x1.333334p-2f, 0x1.4p+3f, 0x1.a36e2ep-14f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion DarkoverPieceFalls{0x1.99999ap-4f, 0x1.9p+6f, 0x1.333334p-2f, 0x1.4p+3f, 0x1.a36e2ep-14f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion DarkoverBallWalks{0x1.99999ap-5f, 0x1.9p+6f, 0x1.333334p-2f, 0x1p+2f, 0x1.a36e2ep-14f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion DarkoverHeadFalls{0x1.99999ap-1f, 0x1.ep+3f, 0.0f, 0.0f, 0x1.99999ap-4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How Onyx is about his moves, as he springs, dashes and leaps out of that; a ball of his; and a fist: the fast one, the slow one, and as it leaves. */
	inline constexpr FClassicFoeMotion OnyxMoves{0x1.f38p+9f, 0x1.f38p+9f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion OnyxSprings{0x1.ep+5f, 0x1.ep+5f, 0.0f, 0.0f, 0.0f, 0.0f, -0x1.9p+5f, 0x1.9p+5f, 0x1.0624dep-10f, 0.0f};
	inline constexpr FClassicFoeMotion OnyxDashes{0x1p+0f, 0x1.9p+4f, 0x1.333334p-1f, 0x1.ep+4f, 0x1.99999ap-2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion OnyxDashLeaps{0x1.99999ap-2f, 0x1.9p+4f, 0x1.4p+5f, 0x1.4p+5f, 0x1.99999ap-2f, 0.0f, -0x1.f38p+9f, 0x1.8p+3f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion OnyxBallFalls{0x1p-1f, 0x1.ep+3f, 0.0f, 0x1.9p+4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion OnyxFastFist{0.0f, 0.0f, 0x1.333334p-2f, 0x1.9p+4f, 0x1.99999ap-4f, 0.0f, 0x1.333334p-4f, 0x1p+1f, 0x1.eb851ep-6f, 0.0f};
	inline constexpr FClassicFoeMotion OnyxSlowFist{0.0f, 0.0f, 0x1.333334p-2f, 0x1.1p+4f, 0x1.99999ap-4f, 0.0f, 0x1.0a3d7p-3f, 0x1p+1f, 0x1.eb851ep-6f, 0.0f};
	inline constexpr FClassicFoeMotion OnyxFistLeaves{0.0f, 0.0f, 0.0f, 0x1.ep+4f, 0x1p-2f, 0.0f, -0x1p-1f, 0x1.8cp+6f, 0x1.eb851ep-6f, 0.0f};

	/** How a salamander is about its moves; its fire and its ball. */
	inline constexpr FClassicFoeMotion SalamanderMoves{0x1p+0f, 0x1.8cp+6f, 0x1p+1f, 0x1p+3f, 0x1p-1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion SalamanderFireFlies{0.0f, 0.0f, 0x1.f38p+9f, 0x1.bp+3f, 0x1.ccccccp-2f, 0x1.4p+2f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion SalamanderBallFalls{0x1.333334p-3f, 0x1.4p+3f, 0x1.4p+3f, 0x1.4p+3f, 0x1.0624dep-10f, 0.0f, 0.0f, 0x1.4p+3f, 0x1.0624dep-10f, 0.0f};

	/** The egg flies, drops, strikes and runs; and its crown, struck off. */
	inline constexpr FClassicFoeMotion EggFlies{0x1.99999ap-5f, 0x1p-1f, 0x1.666666p+1f, 0x1p+3f, 0x1.eb851ep-6f, 0.0f, -0x1p+1f, 0x1p+2f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion EggDrops{0x1.99999ap-2f, 0x1.ep+3f, 0.0f, 0.0f, 0x1.99999ap-3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion EggStrikes{0.0f, 0.0f, 0x1.333334p-2f, 0x1.4p+2f, 0x1.99999ap-4f, 0.0f, 0.0f, 0.0f, 0x1.99999ap-4f, 0.0f};
	inline constexpr FClassicFoeMotion EggRuns{0.0f, 0.0f, 0x1.19999ap-1f, 0x1.19999ap+3f, 0x1.0624dep-3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion EggCrownFalls{0x1.99999ap-1f, 0x1.9p+4f, 0.0f, 0.0f, 0x1.99999ap-3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** Mercedes on the ground and in the air, as she hovers, as a loaded shot drives her back, and thrown. */
	inline constexpr FClassicFoeMotion MercedesGoes{0x1.99999ap-3f, 0x1.8p+1f, 0x1.d70a3ep-3f, 0x1.acccccp+1f, 0x1.333334p-3f, 0.0f, -0x1.4p+3f, 0x1.4p+3f, 0x1.99999ap-5f, 0.0f};
	inline constexpr FClassicFoeMotion MercedesHovers{0.0f, 0.0f, 0x1.8p+0f, 0x1.4p+3f, 0x1.666666p-2f, 0.0f, 0x1p-1f, 0x1.cp+1f, 0x1.333334p-3f, 0.0f};
	inline constexpr FClassicFoeMotion MercedesRecoils{0.0f, 0.0f, -0x1.9p+6f, 0x1.4p+2f, 0.0f, 0.0f, -0x1.8p+1f, 0x1.8p+1f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion MercedesIsThrown{0x1.333334p-2f, 0x1.4p+3f, 0.0f, 0.0f, 0x1.99999ap-4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How a ghoul goes, the dog, the bird and the fish; and how the dog runs. */
	inline constexpr FClassicFoeMotion GhoulDogGoes{0x1.4p+3f, 0x1.4p+3f, 0x1p+0f, 0x1.666666p-1f, 0x1.99999ap-3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion GhoulBirdGoes{0.0f, 0.0f, 0x1.47ae14p-4f, 0x1p+1f, 0x1.47ae14p-6f, 0.0f, 0x1.99999ap-5f, 0x1p+0f, 0x1.47ae14p-6f, 0.0f};
	inline constexpr FClassicFoeMotion GhoulFishGoes{0.0f, 0.0f, 0x1.70a3d8p-3f, 0x1.666666p+1f, 0x1.47ae14p-5f, 0.0f, 0x1.c28f5cp-3f, 0x1p+2f, 0x1.47ae14p-4f, 0.0f};
	inline constexpr FClassicFoeMotion GhoulDogRuns{0x1.4p+3f, 0x1.4p+3f, 0x1p+0f, 0x1p+2f, 0x1p-1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How a wraith goes, and whirls; and its shot. */
	inline constexpr FClassicFoeMotion WraithGoes{0x1p+0f, 0x1.f38p+9f, 0x1.99999ap-5f, 0x1p+0f, 0x1.47ae14p-6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	inline constexpr FClassicFoeMotion WraithWhirls{0x1p+0f, 0x1.f38p+9f, 0x1.19999ap+0f, 0x1.ep+4f, 0x1.47ae14p-6f, 0.0f, 0x1.99999ap-3f, 0x1p+1f, 0x1.99999ap-4f, 0.0f};
	inline constexpr FClassicFoeMotion WraithShotGoes{0.0f, 0.0f, 0x1.8cp+6f, 0x1.4p+2f, 0x1.47ae14p-6f, 0.0f, 0x1.99999ap-3f, 0x1p+0f, 0x1.99999ap-5f, 0.0f};

	/** How Odette is about her moves. */
	inline constexpr FClassicFoeMotion OdetteMoves{0x1.9p+6f, 0x1.9p+6f, 0x1.99999ap-4f, 0x1p+1f, 0x1.99999ap-5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

	/** How a skulldy is about its moves, and an eye. */
	inline constexpr FClassicFoeMotion SkulldyMoves{0x1p+0f, 0x1.f38p+9f, 0x1.99999ap-2f, 0x1.8p+2f, 0x1.99999ap-4f, 0.0f, 0x1.99999ap-3f, 0x1p+2f, 0x1.99999ap-5f, 0.0f};
	inline constexpr FClassicFoeMotion EyeMoves{0x1.333334p-2f, 0x1.4p+3f, 0x1.99999ap-2f, 0x1.8p+2f, 0x1.99999ap-5f, 0.0f, 0x1.99999ap-3f, 0x1p+2f, 0x1.99999ap-5f, 0.0f};

	/** Crouched on his guard he steps ahead and back; down, how each of his falls takes him along. */
	inline constexpr FClassicStride KnightStepsAhead[] = {
		{0, 0, 0}, {0, 0, 0}, {18, 20, 4}, {0, 0, 0}, {0, 0, 0}, {6, 16, 4}, {18, 20, 4},
	};
	inline constexpr FClassicStride KnightStepsBack[] = {
		{0, 0, 0}, {-27, 32, 4}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
	};
	inline constexpr FClassicStride KnightFallsFirst[] = {
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {6, 0, 0}, {6, 0, 0}, {6, 0, 0}, {6, 0, 0},
	};
	inline constexpr FClassicStride KnightFallsSecond[] = {
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
		{-22, 0, 0}, {-22, 0, 0}, {-21, 0, 0}, {-22, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {-12, 0, 0}, {-16, 0, 0},
		{-2, 0, 0}, {-3, 0, 0}, {-26, 0, 0}, {-26, 0, 0}, {-32, 0, 0}, {-2, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
	};
	inline constexpr FClassicStride KnightFallsThird[] = {
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {12, 0, 0}, {25, 0, 0}, {11, 0, 0},
		{-8, 6, 3}, {0, 0, 0},
	};

	/** And the unicorn's. */
	inline constexpr FClassicStride UnicornSteps[] = {
		{0, 5, 0}, {-7, 8, 4}, {55, 8, 4}, {40, 4, 0}, {28, 4, 0}, {16, 5, 0}, {9, 16, 4}, {0, 3, 0}, {2, 5, 0},
		{-4, 4, 0}, {0, 12, 3}, {0, 6, 0}, {11, 15, 3}, {50, 8, 4}, {40, 4, 0}, {22, 4, 0}, {12, 5, 0}, {13, 16, 4},
		{0, 3, 0}, {0, 5, 0}, {0, 4, 0}, {0, 12, 3}, {0, 6, 0}, {5, 15, 3},
	};

	/** The berserker's, and those on its guard. */
	inline constexpr FClassicStride BerserkerSteps[] = {
		{0, 0, 0}, {15, 0, 0}, {16, 0, 0}, {25, 0, 0}, {25, 0, 0}, {24, 0, 0}, {24, 0, 0}, {7, 0, 0}, {12, 0, 0},
		{36, 0, 0}, {22, 0, 0}, {21, 0, 0}, {26, 0, 0}, {15, 0, 0}, {16, 0, 0}, {25, 0, 0}, {25, 0, 0}, {24, 0, 0},
	};
	inline constexpr FClassicStride BerserkerStepsOnGuard[] = {
		{0, 0, 0}, {6, 0, 0}, {16, 0, 0}, {15, 0, 0}, {25, 0, 0}, {25, 0, 0}, {24, 0, 0}, {23, 0, 0}, {7, 0, 0},
		{12, 0, 0}, {36, 0, 0}, {21, 0, 0}, {22, 0, 0}, {26, 0, 0},
	};

	/** The axe knight's, and those he runs with. */
	inline constexpr FClassicStride AxeKnightSteps[] = {
		{0, 0, 0}, {0, 0, 0}, {24, 8, 4}, {27, 12, 6}, {26, 8, 4}, {0, 0, 0}, {22, 8, 4}, {26, 12, 6}, {27, 8, 4},
	};
	inline constexpr FClassicStride AxeKnightRuns[] = {
		{0, 0, 0}, {48, 8, 4}, {0, 0, 0}, {46, 8, 4}, {77, 7, 3}, {90, 8, 4}, {0, 0, 0}, {40, 8, 4}, {97, 7, 3},
	};

	/** How each of a valkyrie's falls takes her along. */
	inline constexpr FClassicStride ValkyrieFallsFirst[] = {
		{19, 0, 0}, {-2, 0, 0}, {37, 0, 0}, {1, 0, 0}, {0, 0, 0}, {0, 0, 0}, {6, 0, 0}, {11, 0, 0}, {18, 0, 0},
		{13, 0, 0},
	};
	inline constexpr FClassicStride ValkyrieFallsSecond[] = {
		{22, 0, 0}, {0, 0, 0}, {30, 0, 0}, {0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {5, 0, 0}, {10, 0, 0}, {35, 0, 0}, {-4, 0, 0},
	};
	inline constexpr FClassicStride ValkyrieFallsThird[] = {
		{0, 0, 0}, {10, 0, 0}, {2, 0, 0}, {-12, 0, 0}, {3, 0, 0}, {0, 0, 0}, {-28, 0, 0}, {0, 0, 0}, {-10, 15, 5},
		{-1, 25, 5}, {0, 0, 0}, {1, 0, 0}, {-10, 0, 0}, {1, 0, 0}, {-26, 0, 0}, {35, 0, 0}, {-13, 0, 0}, {0, 0, 0},
		{0, 0, 0},
	};
	inline constexpr FClassicStride ValkyrieFallsFourth[] = {
		{0, 0, 0}, {2, 0, 0}, {34, 0, 0}, {7, 0, 0}, {8, 0, 0}, {27, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
		{5, 0, 0}, {0, 0, 0},
	};

	/** How a warrior's slashes take it along, and its blow from above. */
	inline constexpr FClassicStride WarriorSlashes[] = {
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {-10, 2, 1}, {-50, 2, 1}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
		{0, 0, 0}, {-40, 3, 1}, {-40, 2, 1}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
		{0, 0, 0}, {-20, 4, 2}, {-20, 2, 2}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
	};
	inline constexpr FClassicStride WarriorStrikes[] = {
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {-20, 4, 2}, {-20, 2, 2}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
		{0, 0, 0}, {0, 0, 0},
	};

	/** The darkstalker's steps. */
	inline constexpr FClassicStride DarkstalkerSteps[] = {
		{1, 0, 0}, {24, 0, 0}, {18, 0, 0}, {0, 10, 4}, {0, 16, 4}, {0, 0, 0}, {5, 0, 0}, {42, 4, 2}, {42, 0, 0},
		{25, 0, 0}, {30, 0, 0}, {26, 0, 0}, {0, 10, 4}, {0, 16, 4}, {3, 0, 0}, {36, 4, 2}, {37, 0, 0}, {42, 0, 0},
		{33, 0, 0}, {19, 0, 0}, {0, 10, 4}, {0, 16, 4}, {0, 0, 0},
	};

	/** The brigand's, and those it breathes fire with. */
	inline constexpr FClassicStride BrigandSteps[] = {
		{26, 8, 0}, {67, 8, 0}, {58, 10, 5}, {25, 10, 5}, {35, 10, 5}, {50, 8, 0}, {42, 10, 5}, {23, 10, 5}, {24, 10, 5},
		{57, 8, 0}, {48, 10, 5},
	};
	inline constexpr FClassicStride BrigandStepsAflame[] = {
		{0, 10, 5}, {41, 10, 0}, {68, 8, 0}, {57, 10, 5}, {46, 10, 5}, {64, 8, 0}, {42, 10, 5}, {37, 10, 5}, {58, 8, 0},
	};

	/** King Odin's, and how his blows behind and ahead take him along. */
	inline constexpr FClassicStride OrdyneSteps[] = {
		{0, 5, 0}, {24, 5, 0}, {22, 5, 0}, {24, 5, 0}, {29, 6, 0}, {23, 4, 0}, {23, 5, 0}, {23, 5, 0}, {22, 5, 0},
		{23, 5, 0}, {25, 6, 0}, {35, 6, 0}, {23, 4, 0}, {24, 5, 0}, {22, 5, 0}, {24, 5, 0}, {24, 5, 0}, {18, 6, 0},
	};
	inline constexpr FClassicStride OrdyneStepsBehind[] = {
		{-3, 5, 0}, {-15, 4, 0}, {0, 2, 0}, {4, 10, 5}, {27, 5, 0}, {36, 5, 0}, {10, 4, 0}, {5, 4, 0}, {64, 4, 0},
	};
	inline constexpr FClassicStride OrdyneStepsAhead[] = {
		{-3, 4, 0}, {-15, 4, 0}, {4, 8, 4}, {48, 5, 0}, {48, 4, 0}, {102, 3, 0}, {12, 6, 0}, {89, 6, 0}, {102, 5, 0},
		{18, 7, 0}, {22, 8, 0}, {-1, 8, 4}, {1, 6, 3}, {0, 4, 0}, {-13, 4, 0}, {0, 6, 0}, {1, 6, 0}, {0, 5, 0}, {0, 5, 0},
	};

	/** Galon's steps. */
	inline constexpr FClassicStride GalonSteps[] = {
		{20, 10, 3}, {35, 14, 3}, {15, 14, 3}, {2, 16, 3}, {3, 12, 3}, {25, 16, 3}, {35, 16, 3}, {15, 14, 3}, {2, 14, 3},
		{3, 12, 3}, {35, 16, 3},
	};

	/** The steps of the spider Odette is, ahead and back. */
	inline constexpr FClassicStride OdetteSpiderAhead[] = {
		{0, 0, 0}, {49, 24, 2}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {50, 24, 2}, {50, 24, 2}, {0, 0, 0}, {0, 0, 0},
		{0, 0, 0}, {52, 24, 2},
	};
	inline constexpr FClassicStride OdetteSpiderBack[] = {
		{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {-50, 8, 2}, {-50, 24, 2}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
		{-49, 8, 2}, {-51, 24, 2},
	};

	/** Where the butterfly is about its place, by the keys of its drawing. */
	inline constexpr std::array<float, 2> ButterflyBodies[] = {
		{0.0f, 0.0f}, {0x1.4p+1f, -0x1.cp+2f}, {0x1.6p+2f, -0x1.dp+3f}, {0x1.5p+3f, -0x1.9p+3f}, {0x1.1p+4f, -0x1.38p+4f},
		{0x1.6p+4f, -0x1.2p+4f}, {0x1.cp+4f, -0x1.3p+4f}, {0x1.1aaaacp+5f, -0x1.3aaaaap+4f},
		{0x1.45554cp+5f, -0x1.4aaaacp+4f}, {0x1.77fffap+5f, -0x1.65555ap+4f}, {0x1.9ffffep+5f, -0x1.bffffcp+4f},
		{0x1.d2aaaap+5f, -0x1.b5555ap+4f}, {0x1.08p+6f, -0x1.e55552p+4f}, {0x1.295556p+6f, -0x1.aaaabp+4f},
		{0x1.3c0004p+6f, -0x1.8ffffep+4f}, {0x1.4c0004p+6f, -0x1.0aaaacp+4f}, {0x1.4aaaa8p+6f, -0x1.60000ep+3f},
		{0x1.42aaacp+6f, -0x1.55553ep-2f}, {0x1.32aaacp+6f, 0x1.8p+2f}, {0x1.23fffep+6f, 0x1.c00002p+3f},
		{0x1.fd5552p+5f, 0x1.fffffap+3f}, {0x1.baaaaep+5f, 0x1.255556p+4f}, {0x1.82aaacp+5f, 0x1.2p+4f},
		{0x1.5p+5f, 0x1.7aaaaap+4f}, {0x1.17fffep+5f, 0x1.baaaaep+4f}, {0x1.b5555cp+4f, 0x1.0aaaacp+5f},
		{0x1.055554p+4f, 0x1.cp+4f}, {0x1.b55554p+2f, 0x1.7d5558p+4f}, {0x1.55553ep-2f, 0x1.180004p+4f},
		{-0x1.4aaaa8p+2f, 0x1.22aaa8p+4f}, {-0x1.4p+2f, 0x1.aaaaaap+3f}, {-0x1.a00002p+3f, 0x1.2aaaa8p+4f},
		{-0x1.32aaacp+4f, 0x1.1p+4f}, {-0x1.6d5552p+4f, 0x1.7aaaa8p+3f}, {-0x1.9aaaacp+4f, 0x1.2aaaa6p+3f},
		{-0x1.fd5552p+4f, 0x1.0ffffcp+3f}, {-0x1.2d555ep+5f, 0x1.5ffffep+3f}, {-0x1.500004p+5f, 0x1.2aaaa8p+3f},
		{-0x1.680006p+5f, 0x1.4p+2f}, {-0x1.82aaacp+5f, 0x1.15554cp+2f}, {-0x1.c8p+5f, 0x1.aaaabp+0f},
		{-0x1.e80004p+5f, 0x1.55553ep-1f}, {-0x1.faaaacp+5f, 0.0f}, {-0x1.180002p+6f, -0.0f}, {-0x1.2eaaacp+6f, 0x1p+0f},
		{-0x1.455556p+6f, 0x1.55556p+0f}, {-0x1.5p+6f, 0x1.2aaaa8p+1f}, {-0x1.5ffffep+6f, 0x1p+2f},
		{-0x1.615554p+6f, 0x1.200006p+3f}, {-0x1.5aaaa6p+6f, 0x1.b55552p+3f}, {-0x1.4cp+6f, 0x1.05555p+4f},
		{-0x1.33fff8p+6f, 0x1.355554p+4f}, {-0x1.1cp+6f, 0x1.2aaaacp+4f}, {-0x1.06aaaep+6f, 0x1.5aaaaap+4f},
		{-0x1.caaaa6p+5f, 0x1.5aaabp+4f}, {-0x1.92aaacp+5f, 0x1.555558p+4f}, {-0x1.4d5554p+5f, 0x1.355552p+4f},
		{-0x1.280002p+5f, 0x1.2aaaa8p+4f}, {-0x1.d5554ap+4f, 0x1.ep+3f}, {-0x1.9aaaa6p+4f, 0x1.7ffffep+3f},
		{-0x1.755558p+4f, 0x1.3aaaacp+3f}, {-0x1.0aaaa8p+4f, 0x1.fffffcp+2f}, {-0x1.b5555cp+3f, 0x1.ap+2f},
		{-0x1.2aaaap+2f, 0x1.cp+1f}, {0.0f, 0.0f},
	};

	/** The angle of the ray an egg sweeps with, off straight down, by the keys of its drawing. */
	inline constexpr float EggSweeps[] = {
		0x1.015bf2p-4f, 0x1.015bf2p-4f, 0x1.8209fcp-4f, 0x1.015bf2p-3f, 0x1.41b2f8p-3f, 0x1.8209fcp-3f, 0x1.c260fp-3f,
		0x1.015bfap-2f, 0x1.218774p-2f, 0x1.8cc31cp-2f, 0x1.d4403cp-2f, 0x1.16ce4ep-1f, 0x1.437c7ep-1f,
	};

	/** Those that come back where a battle was won: so many of a kind, and which of it. */
	struct FBack
	{
		uint16 Kind = 0;
		uint8 Count = 0, Variant = 0;
	};
	/** Some of them together, in an area, for the players of some books (a bit for each). */
	struct FPartyBack
	{
		uint8 Area, Books;
		std::array<FBack, 4> Kinds;
	};
	inline constexpr FPartyBack PartiesBack[] = {
		{1, 0x1F, {{{0x39, 2, 0}, {0x38, 2, 0}, {0x3A, 2, 0}}}},
		{1, 0x1F, {{{0x39, 1, 0}, {0x38, 1, 0}, {0x3A, 1, 0}, {0x57, 2, 0}}}},
		{1, 0x1F, {{{0x3B, 4, 0}, {0x57, 2, 0}}}},
		{1, 0x1F, {{{0x3B, 3, 0}, {0x58, 1, 0}}}},
		{1, 0x1F, {{{0x57, 3, 0}}}},
		{2, 0x1F, {{{0x0E, 6, 0}}}},
		{2, 0x1F, {{{0x0E, 3, 0}, {0x34, 2, 0}}}},
		{2, 0x1F, {{{0x34, 4, 0}}}},
		{2, 0x1F, {{{0x0E, 2, 0}, {0x0C, 1, 0}, {0x34, 1, 0}}}},
		{2, 0x1F, {{{0x0A, 1, 0}, {0x34, 2, 0}}}},
		{3, 0x1F, {{{0x11, 5, 0}}}},
		{3, 0x1F, {{{0x3C, 2, 0}, {0x3C, 2, 0}}}},
		{3, 0x1F, {{{0x11, 3, 0}, {0x3C, 2, 0}}}},
		{3, 0x1F, {{{0x3C, 2, 0}, {0x49, 1, 0}}}},
		{3, 0x1F, {{{0x3C, 2, 0}, {0x41, 2, 0}}}},
		{4, 0x01, {{{0x1E, 3, 0}}}},
		{4, 0x01, {{{0x44, 3, 0}}}},
		{4, 0x01, {{{0x1E, 2, 0}, {0x1E, 2, 0}}}},
		{4, 0x01, {{{0x44, 2, 0}, {0x1E, 2, 0}}}},
		{4, 0x01, {{{0x1E, 3, 0}, {0x46, 1, 0}}}},
		{4, 0x12, {{{0x1E, 3, 0}}}},
		{4, 0x12, {{{0x44, 3, 0}}}},
		{4, 0x12, {{{0x1E, 2, 0}, {0x1E, 2, 0}}}},
		{4, 0x12, {{{0x44, 2, 0}, {0x1E, 2, 0}}}},
		{4, 0x12, {{{0x1E, 3, 0}, {0x46, 1, 0}}}},
		{4, 0x12, {{{0x11, 5, 0}}}},
		{4, 0x12, {{{0x11, 3, 0}, {0x41, 1, 0}}}},
		{4, 0x12, {{{0x41, 2, 0}}}},
		{4, 0x12, {{{0x49, 1, 0}}}},
		{4, 0x12, {{{0x11, 1, 0}, {0x49, 1, 0}}}},
		{4, 0x0C, {{{0x11, 5, 0}}}},
		{4, 0x0C, {{{0x11, 3, 0}, {0x41, 1, 0}}}},
		{4, 0x0C, {{{0x41, 2, 0}}}},
		{4, 0x0C, {{{0x49, 1, 0}}}},
		{4, 0x0C, {{{0x11, 1, 0}, {0x49, 1, 0}}}},
		{5, 0x1F, {{{0x53, 3, 0}}}},
		{5, 0x1F, {{{0x25, 2, 0}, {0x53, 1, 0}}}},
		{5, 0x1F, {{{0x53, 1, 0}, {0x2F, 1, 0}}}},
		{5, 0x1F, {{{0x30, 2, 0}, {0x53, 1, 0}}}},
		{5, 0x1F, {{{0x25, 2, 0}, {0x25, 1, 1}}}},
		{6, 0x1F, {{{0x13, 4, 0}}}},
		{6, 0x1F, {{{0x13, 3, 0}, {0x25, 1, 0}}}},
		{6, 0x1F, {{{0x13, 1, 0}, {0x25, 3, 0}}}},
		{6, 0x1F, {{{0x14, 1, 0}, {0x13, 2, 0}}}},
		{6, 0x1F, {{{0x14, 1, 0}, {0x14, 1, 0}}}},
		{7, 0x1B, {{{0x1E, 4, 0}}}},
		{7, 0x1B, {{{0x1E, 1, 0}, {0x44, 4, 0}}}},
		{7, 0x1B, {{{0x1E, 3, 0}, {0x44, 1, 0}}}},
		{7, 0x1B, {{{0x44, 3, 0}, {0x46, 1, 0}}}},
		{7, 0x1B, {{{0x1E, 4, 0}, {0x46, 1, 0}}}},
		{7, 0x04, {{{0x13, 2, 0}, {0x13, 2, 0}}}},
		{7, 0x04, {{{0x13, 5, 0}}}},
		{7, 0x04, {{{0x13, 3, 0}, {0x13, 3, 0}}}},
		{8, 0x1F, {{{0x27, 6, 0}}}},
		{8, 0x1F, {{{0x50, 2, 0}, {0x50, 2, 0}}}},
		{8, 0x1F, {{{0x1C, 2, 0}, {0x1C, 1, 0}}}},
		{8, 0x1F, {{{0x27, 3, 0}, {0x50, 3, 0}}}},
		{8, 0x1F, {{{0x50, 2, 0}, {0x1C, 1, 0}}}},
	};

	/** How the mandragoras in a stage's ground are drawn: for each sort so many tries, each so likely in a hundred. */
	struct FMandragorasDrawn
	{
		std::array<uint8, 5> Chances, Tries;
	};
	inline constexpr FMandragorasDrawn MandragorasDrawn[] = {
		{{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}},
		{{10, 0, 40, 0, 0}, {1, 0, 4, 0, 0}},
		{{10, 0, 0, 40, 0}, {1, 0, 0, 5, 0}},
		{{10, 60, 30, 1, 1}, {1, 3, 1, 1, 1}},
		{{50, 50, 20, 1, 1}, {2, 2, 1, 1, 1}},
		{{10, 1, 20, 50, 50}, {1, 1, 1, 2, 2}},
		{{60, 30, 10, 1, 1}, {3, 1, 1, 1, 1}},
		{{50, 50, 20, 1, 1}, {2, 2, 1, 1, 1}},
		{{10, 0, 0, 0, 40}, {1, 0, 0, 0, 5}},
		{{10, 10, 10, 10, 10}, {3, 3, 3, 3, 3}},
		{{25, 0, 0, 100, 0}, {2, 0, 0, 1, 0}},
		{{100, 0, 40, 0, 0}, {1, 0, 4, 0, 0}},
		{{100, 0, 0, 0, 0}, {3, 0, 0, 0, 0}},
		{{10, 20, 0, 0, 40}, {1, 1, 0, 0, 4}},
	};
}

#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/**
	 * One of Classic's townsfolk, made as a stage's script makes it, strolling about its place while Gwendolyn, whom a script
	 * leads, stands by or comes up to it: its kind, the radius it strolls within, her script, how far beyond her it is made, and
	 * the digest of the original's own run of it.
	 */
	struct FClassicTalkerCase
	{
		std::string_view Name;
		std::string_view Kind;
		float Radius;
		std::string_view Script;
		float Apart;
		std::string_view Digest;
	};

	inline constexpr std::array ClassicTalkerCases = {
		FClassicTalkerCase{"warrior, she stands far off", "warrior_npc", 200.0f, "1500", 900.0f, "aa1633d410aad45d"},
		FClassicTalkerCase{"warrior, she stands near", "warrior_npc", 200.0f, "1500", 150.0f, "21ed9d2751e24580"},
		FClassicTalkerCase{"warrior, she stands behind it", "warrior_npc", 200.0f, "1500", -160.0f, "12bdc2f843a3bd97"},
		FClassicTalkerCase{"warrior, she walks up to it and back", "warrior_npc", 200.0f, "60 90:R 200 90:L 300 40:R 600", 500.0f, "eb2423311f38d737"},
		FClassicTalkerCase{"warrior, she leaps about by it", "warrior_npc", 200.0f, "30 3:X 60 3:X 40 30:R 3:X 80 30:L 3:X 600", 180.0f, "dcfcc36e74e9d65c"},
		FClassicTalkerCase{"brigand, she stands far off", "brigand_npc", 0.0f, "1500", 900.0f, "82ace4d0e4254fe2"},
		FClassicTalkerCase{"brigand, she stands near", "brigand_npc", 0.0f, "1500", 150.0f, "10d204ae8da36419"},
		FClassicTalkerCase{"brigand, she stands behind it", "brigand_npc", 0.0f, "1500", -160.0f, "e600fef0f4dc5312"},
		FClassicTalkerCase{"brigand, she walks up to it and back", "brigand_npc", 0.0f, "60 90:R 200 90:L 300 40:R 600", 500.0f, "a6217a8cf0041c60"},
		FClassicTalkerCase{"brigand, she leaps about by it", "brigand_npc", 0.0f, "30 3:X 60 3:X 40 30:R 3:X 80 30:L 3:X 600", 180.0f, "e06d3ef8b1663071"},
		FClassicTalkerCase{"dwarf, she stands far off", "dwarf_npc", 100.0f, "1500", 900.0f, "5995989b2b2c8db7"},
		FClassicTalkerCase{"dwarf, she stands near", "dwarf_npc", 100.0f, "1500", 150.0f, "fca270b6e5623bbd"},
		FClassicTalkerCase{"dwarf, she stands behind it", "dwarf_npc", 100.0f, "1500", -160.0f, "0668c538ed5a2ac3"},
		FClassicTalkerCase{"dwarf, she walks up to it and back", "dwarf_npc", 100.0f, "60 90:R 200 90:L 300 40:R 600", 500.0f, "017c7bc95ec73abe"},
		FClassicTalkerCase{"dwarf, she leaps about by it", "dwarf_npc", 100.0f, "30 3:X 60 3:X 40 30:R 3:X 80 30:L 3:X 600", 180.0f, "c14f7ef5b7f178e6"},
		FClassicTalkerCase{"creutz, she stands far off", "creutz_npc", 150.0f, "1500", 900.0f, "3382ad105a80195a"},
		FClassicTalkerCase{"creutz, she stands near", "creutz_npc", 150.0f, "1500", 150.0f, "7bc1efb9c6755c6d"},
		FClassicTalkerCase{"creutz, she stands behind it", "creutz_npc", 150.0f, "1500", -160.0f, "de8336c99c09dc8b"},
		FClassicTalkerCase{"creutz, she walks up to it and back", "creutz_npc", 150.0f, "60 90:R 200 90:L 300 40:R 600", 500.0f, "5604701010d384c2"},
		FClassicTalkerCase{"creutz, she leaps about by it", "creutz_npc", 150.0f, "30 3:X 60 3:X 40 30:R 3:X 80 30:L 3:X 600", 180.0f, "6e57b64b3f41c33a"},
		FClassicTalkerCase{"axeknight, she stands far off", "axeknight_npc", 300.0f, "1500", 900.0f, "3c60dba475924b36"},
		FClassicTalkerCase{"axeknight, she stands near", "axeknight_npc", 300.0f, "1500", 150.0f, "3b7636cf47c32fb0"},
		FClassicTalkerCase{"axeknight, she stands behind it", "axeknight_npc", 300.0f, "1500", -160.0f, "5985a1d0f5926f3b"},
		FClassicTalkerCase{"axeknight, she walks up to it and back", "axeknight_npc", 300.0f, "60 90:R 200 90:L 300 40:R 600", 500.0f, "99329e58501c7398"},
		FClassicTalkerCase{"axeknight, she leaps about by it", "axeknight_npc", 300.0f, "30 3:X 60 3:X 40 30:R 3:X 80 30:L 3:X 600", 180.0f, "a1573c1a489c02c4"},
		FClassicTalkerCase{"milis, she stands far off", "milis01_npc", 100.0f, "1500", 900.0f, "dbffabff8b58c189"},
		FClassicTalkerCase{"milis, she stands near", "milis01_npc", 100.0f, "1500", 150.0f, "a4e871956aa9f898"},
		FClassicTalkerCase{"milis, she stands behind it", "milis01_npc", 100.0f, "1500", -160.0f, "4d1866d3426a45d7"},
		FClassicTalkerCase{"milis, she walks up to it and back", "milis01_npc", 100.0f, "60 90:R 200 90:L 300 40:R 600", 500.0f, "3443f95f64cea67f"},
		FClassicTalkerCase{"milis, she leaps about by it", "milis01_npc", 100.0f, "30 3:X 60 3:X 40 30:R 3:X 80 30:L 3:X 600", 180.0f, "0ea4f120430c8e48"},
		FClassicTalkerCase{"frogger, she stands far off", "frogger_npc", 120.0f, "1500", 900.0f, "d3537b5bb0328b1a"},
		FClassicTalkerCase{"frogger, she stands near", "frogger_npc", 120.0f, "1500", 150.0f, "73cabc15b7f4ff9b"},
		FClassicTalkerCase{"frogger, she stands behind it", "frogger_npc", 120.0f, "1500", -160.0f, "c80760ebb21c4c03"},
		FClassicTalkerCase{"frogger, she walks up to it and back", "frogger_npc", 120.0f, "60 90:R 200 90:L 300 40:R 600", 500.0f, "e111d8c244163f32"},
		FClassicTalkerCase{"frogger, she leaps about by it", "frogger_npc", 120.0f, "30 3:X 60 3:X 40 30:R 3:X 80 30:L 3:X 600", 180.0f, "17bbab26f4db4e85"},
		FClassicTalkerCase{"geist_f, she stands far off", "geist_f_npc", 200.0f, "1500", 900.0f, "55a604a60c0fd35d"},
		FClassicTalkerCase{"geist_f, she stands near", "geist_f_npc", 200.0f, "1500", 150.0f, "aef2628cd8b0e302"},
		FClassicTalkerCase{"geist_f, she stands behind it", "geist_f_npc", 200.0f, "1500", -160.0f, "773e3888cfa3c12b"},
		FClassicTalkerCase{"geist_f, she walks up to it and back", "geist_f_npc", 200.0f, "60 90:R 200 90:L 300 40:R 600", 500.0f, "8562a026f88e124c"},
		FClassicTalkerCase{"geist_f, she leaps about by it", "geist_f_npc", 200.0f, "30 3:X 60 3:X 40 30:R 3:X 80 30:L 3:X 600", 180.0f, "92c1b3c59340fd85"},
	};
}

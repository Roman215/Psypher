#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** Waves and generators of foes against Classic's Gwendolyn, as the original sends them. */
	struct FClassicWaveCase
	{
		std::string_view Name;
		/** The wave's foes: "kind:how many:how:variant:rank", one after another. */
		std::string_view Wave;
		/** The generator: kind, two variants, how many in all, in a lot, at a time, the steps before the first lot, between two,
		 * between the foes of one, its flags (1: the first lot waits for room, 16: it goes once the last is sent); then its
		 * shapes: which, whether a speed, three numbers. */
		std::string_view Generator;
		std::string_view Script;
		std::string_view Words;
		/** Her levels of life and strength, and the level of the foes. */
		std::array<int32, 2> Levels;
		int32 Level;
		/** What the SHA-1 of the told steps begins with, from the oracle. */
		std::string_view Digest;
	};

	inline constexpr FClassicWaveCase ClassicWaveCases[] = {
		FClassicWaveCase{"three elf knights", "0x1e:3:0:0:0", "", "#101:1500", "", {0, 0}, 0, "0770f41d415a90ac"},
		FClassicWaveCase{"all kinds of elves", "0x1e:1:0:0:0 0x44:2:0:0:0 0x46:1:0:0:0 0x4b:1:0:0:0 0x28:1:0:0:0", "", "#102:1200", "", {12, 0}, 0, "74f22d4afd3dca35"},
		FClassicWaveCase{"strong against paladins", "0x4b:3:0:0:0", "", "#103:1500", "", {9, 60}, 3, "aab187a27761a416"},
		FClassicWaveCase{"each way of coming", "0x1e:1:1:0:0 0x1e:1:2:0:0 0x1e:1:3:0:0 0x1e:1:4:0:0 0x1e:1:5:0:0", "", "400", "", {0, 0}, 0, "7847aa2642706382"},
		FClassicWaveCase{"a middle boss, and knights sent", "0x1a:1:0:0:2", "0x1e 0 0 20 2 2 100 60 15 16 7 0 0 -300 0 4 0 1000 0 0", "#104:1500", "", {20, 40}, 0, "2bbf38017169c82f"},
		FClassicWaveCase{"a boss stays where it fell", "0x1a:1:0:0:1", "", "#105:1500", "", {30, 98}, 0, "1cb132f8ec2a55f8"},
		FClassicWaveCase{"hunters sent one by one", "0x28:1:0:0:0", "0x44 0 0 4 1 1 60 120 0 16 7 0 0 -300 0 4 0 1000 0 0", "#106:1800", "", {12, 98}, 0, "c3a78aeb3840adcd"},
		FClassicWaveCase{"knights sent on a circle, and gone with the last of them", "", "0x1e 0 2 7 3 3 20 30 0 1 7 0 0 -500 0 6 0 400 0 0 6 1 5 0 0", "#107:1500", "", {12, 98}, 0, "d85825e664df5596"},
		FClassicWaveCase{"goblins come back", "back:1:0:0", "", "#108:900", "", {20, 40}, 0, "2d02c6bac01ca5d2"},
		FClassicWaveCase{"others come back there", "back:1:2:2", "", "#109:900", "", {20, 40}, 0, "e74edb03495a0bac"},
		FClassicWaveCase{"in the snow", "back:2:3:1", "", "#110:900", "", {20, 40}, 0, "22da4bdbc0a120a0"},
		FClassicWaveCase{"dwarves come back", "back:3:4:3", "", "#111:900", "", {20, 40}, 0, "c64fcbc11165c2f2"},
		FClassicWaveCase{"elves come back for a paladin", "back:4:0:2", "", "#112:900", "", {20, 40}, 0, "c888aeba612c825e"},
		FClassicWaveCase{"elves or dwarves come back for a prince", "back:4:1:4", "", "#113:900", "", {20, 40}, 0, "ab64f0f7d242e679"},
		FClassicWaveCase{"dwarves come back for an elf", "back:4:2:1", "", "#114:900", "", {20, 40}, 0, "e2c96ceaf8e5c16e"},
		FClassicWaveCase{"the dead come back", "back:5:0:0", "", "#115:900", "", {20, 40}, 0, "ab0d79a7548faab6"},
		FClassicWaveCase{"soldiers come back", "back:6:3:1", "", "#116:900", "", {20, 40}, 0, "717d7bf7276f6b04"},
		FClassicWaveCase{"elves come back at the last", "back:7:4:0", "", "#117:900", "", {20, 40}, 0, "733c7742db0dff56"},
		FClassicWaveCase{"others come back at the last for an elf", "back:7:2:2", "", "#118:900", "", {20, 40}, 0, "f6f3996d9511e3d6"},
		FClassicWaveCase{"in the fire", "back:8:0:2", "", "#119:900", "", {20, 40}, 0, "ada1cf7d04d46673"},
	};
}

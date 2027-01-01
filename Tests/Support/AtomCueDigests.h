#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** CRI's library above the player, as the original digests each case of the core's test. */
	namespace AtomCueDigests
	{
		/** Each server call's playback statuses (and, in a case of the game's every-frame step, its players'), then each
		 * chunk the mixer made (its frames and the master's eight speakers): the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 86> Cue = {
			"f719d2c73d6344f4", "e26bb03bc73cecae", "cb6fddc87abafb8c", "cc5eae71f7cc739e",
			"ae0f4ba430988921", "bec7bbe147ee77fe", "984d892c5f686a6d", "559f934b62ce5cb4",
			"55f1798e30d19459", "685c107aa5f2b767", "5d866f676a37e873", "c32f139a18d1b64b",
			"97e383e435d54cc5", "b39e96b68d4dfbfd", "9f0bdabd40b7ca38", "427e25c2dc5d09e6",
			"b404ef2353def861", "0e9e524c3dc839be", "ea9dbfd1027c05fc", "a6d50aa5c633a032",
			"2cb76fa15fef5f77", "7a9fe4cbb417bad8", "307f809f0bc8506a", "5fa0124c4440d019",
			"e79f6ce597ebf16e", "9d34c64067594e12", "b43b63b845fb18bb", "b14cf0dccb212acc",
			"ff365fe49214e6ee", "c59f5fcb573fc1ac", "4399cfb8bc05e2b4", "cbb92cd37c2dbd74",
			"6438be26cb5a8ebd", "959a2f67634381dd", "b8cc13ceec5d3092", "90e8c913ce4e843b",
			"9f177f0af2a700a2", "9e244cdb6964b5ac", "0c2935adedbb87cb", "2b43f77657036526",
			"6f6d1f809e031a68", "922c8402335a11fc", "06ee733816c95c28", "b57c8a482bb50d26",
			"7024b720d540e900", "c8efc16f4bd28b31", "78173063934e1d0d", "028fe7e6cfdfe3ff",
			"54a4adeca84eec6c", "6eef05e7499153b1", "89acb444426e1f93", "257c63d6f4cd401a",
			"0aaca25a25b9ae46", "9c17caa562310178", "9aace926d023204e", "9f9e82de0ea25f8a",
			"d1230f82a8f20e67", "f2b093583de9d339", "dc45892e374bd51d", "bfab5e2b250bd99d",
			"5cf74d715a70dca0", "e80da2bff305667b", "bd1b11d97916a101", "edb80a1f8f65c238",
			"cb11dd224d087fc4", "5c265f3ed5d7e1ec", "d32393d3617b3eb2", "384f686224829d70",
			"ece5cb8a196f5015", "107132a218d06f48", "d611446c0d1aa26f", "83643a47f50469e0",
			"7b0bf3d050684e20", "d32393d3617b3eb2", "48d2cfe1494af047", "3128cb682787b773",
			"86e44a9a1bb11896", "dd600efa90963869", "066e5c1e0e4eb15a", "5a860f3cf104795d",
			"fa2c38d636e4273c", "8ae1e2661e36ccb6", "e9e4905f39b010ac", "b89a5cdc692d9225",
			"18ff4b31b374cb6c", "b10bef94f97eb957",
		};
	}
}

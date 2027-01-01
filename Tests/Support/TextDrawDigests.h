#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/**
	 * The text's draw, as the original digests each case of the core's test (`TextDrawCases.h`): what the PS4 build's
	 * draw of the item asks of the GPU, made by the oracle, one digest a case.
	 */
	namespace TextDrawDigests
	{
		inline constexpr std::array<std::string_view, 40> Draw = {
			"9069ca78e7450a28", "25fbd1eb147162ad", "82e1856fa9c24a12", "24c520ee32b8778a",
			"42895409ca485c6d", "901e5d8455efbf96", "f0c437f63cc4677f", "d52cf07a3edaa831",
			"fb8ccd749ee07712", "3dc16cdcbfe4281c", "35d5f68db7d599ea", "779003ca4274fdf2",
			"9069ca78e7450a28", "5c08bb0ffbca8235", "7b16477690df1932", "6b0ffe1415aff0d0",
			"1ec1311d173a7fde", "9c82190d3029bb88", "b33fdb7e209ef6a2", "9069ca78e7450a28",
			"f1684a15937c0747", "d06777b6edec20ab", "675b5d2b3bb630a4", "43c15c2e8b30dac4",
			"6eedffc2a35306b6", "a0d87910cd2398d7", "d5ec13b6b4a019f5", "fdb60b7bf6eaaa93",
			"0ae6c3a38a596dae", "f99ef278d7ab1d7e", "a8127e5e49d51b41", "77daa49c08caa431",
			"c9f7c4ea0a5dd929", "9069ca78e7450a28", "f16f310d1f33913b", "738470e6244bc942",
			"54d299e590840685", "7f290aa6a2760aa1", "3f85fd119c90ca87", "c18c3c4df82513cb",
		};
	}
}

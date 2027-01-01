#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** The game's sound playing its effects and streams on CRI's library, as the original digests each case of the
	 * core's test. */
	namespace SoundSessionDigests
	{
		/** Each frame's calls' results, then after its step the effects' slots, the voices' counts, the stream
		 * players' cues, playbacks and volumes and the Refined owner's state, then each chunk the mixer made: the
		 * original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 19> Session = {
			"89279646b8b32e92", "17174535508e3be0", "2389e4fa31b57917", "2be1e1ca0e02d142",
			"d76237e362c47f72", "f573a12a5948a743", "e4e209e086b683fc", "9761ab8236543273",
			"9a2b7390dc881791", "356577f786ef89c1", "6c69c6d130c95f78", "a7262fde8080033c",
			"bcebaf1ef15e65fb", "ab8fdfcd29f784a1", "4ca457e6185eecd4", "a4652367f7cf04b9",
			"b8b4c53091df7f94", "bc9ff389318f8b37", "b50232b410176965",
		};
	}
}

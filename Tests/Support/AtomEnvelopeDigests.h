#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** CRI's mixer's envelope, as the original digests each case of the core's test. */
	namespace AtomEnvelopeDigests
	{
		/** Each case's level, step, frames left and stage after each step: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 48> Envelope = {
			"163ec2041bf9d0a8", "d52817be817c673b", "bc41491e285a6048", "553ab33d858b740b",
			"f3b65916f8e8163e", "d6cfefad5ea522f4", "67e938a1ecc68e4a", "60cc1e5277ad8478",
			"b295a0c66e22eddb", "7ef6f6b76912907f", "24046db7656e9431", "206d6f8cb308b13b",
			"a496cbd670f2a6ce", "e6ed95db6e947576", "d63bbc65032be3e6", "bceaf2c38a55603f",
			"98a194ab20169ff5", "0d0f08ed6054315b", "940f02fb505aba4a", "bad93b2e37406cea",
			"9eea2058c3bdfa61", "77b206b2c3cb47b8", "dc7a04f8f2eb73d6", "b320087bd5c51ccc",
			"c5f8a5c2b56524d7", "fa165b9c319e2c4d", "cbf627f44d877214", "187a2c08c7f2ea51",
			"299b27ccccafd8d1", "a081a48a4d9c9106", "65917d566a68357c", "9b176b3db7875905",
			"25af1b9cca47dcf6", "487581b39186714f", "db98b8846af9ff1d", "8ae1d69de741dd27",
			"a199ea5b4fe7cbc4", "f5021bfff6ab491c", "c47c9a297fa47a8e", "2aaf0e47aa15f1d8",
			"7261484848444e70", "ed758853ed62ea7a", "f24abc18a63527c7", "b07c5e21d3937ceb",
			"2aa1d85275261e5d", "366e9c01b8e5f89f", "f4ebd911960f7911", "27e4bea97ffdddae",
		};
	}
}

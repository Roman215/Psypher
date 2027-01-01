#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/**
	 * The shapes' draw, as the original digests each case of the core's test (`ShapeDrawCases.h`): what the PS4 build's
	 * draw of the item asks of the GPU, made by the oracle, one digest a case.
	 */
	namespace ShapeDrawDigests
	{
		inline constexpr std::array<std::string_view, 48> Draw = {
			"5d51d167776a62fd", "b9f22fa1809a6d27", "ab6dd69207708565", "7eba1c39a02b809e",
			"a16d38e9ab79ad83", "d28374b13c4df85a", "f5aecbd543ba4e30", "f189b8d394f610ba",
			"488e488fc562e874", "ce638eab70d8fa28", "62dc22efd6f57fd4", "6efbeb461d9a34f5",
			"cc2c44e0a11744f9", "ec69ae59456222e9", "6bd33bbebcdc6d9d", "8e330799365d34c2",
			"2f63b9865dad986b", "fe9db029eec72e9d", "c64dc6a2b7dbf952", "c40ad47662b49bc2",
			"d98c83a281d8c3d4", "04eae07441096968", "f59e4eb2bb7cb96d", "145d4e4197860a28",
			"1c40860a25329a2f", "0e7888d4afcf33be", "95aa6c15f6e1bae7", "290ae1e626a81197",
			"aff211ec6ff12d8a", "09ff63131e0b2da8", "5cb9d27f101bf106", "c968d310afb538f7",
			"fc8a1ba4b43ee3f3", "1eee71edfd8d82c1", "1cda9d766123699d", "28b2bb119bc0f470",
			"428edbed43075024", "3657c5ca5fdb159d", "9f89f11d32e7d008", "fbdbbc0059cb25ab",
			"183e73702bf8e898", "7f50671a1eaf66fc", "0597a40626d5ba87", "c218b8e0a89d326c",
			"20ccfd4323f22f54", "b30366bb4469e9ec", "7de771646d6a1d0a", "7791a00ff796dfcd",
		};
	}
}

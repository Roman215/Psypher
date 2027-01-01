#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/**
	 * The sprites' draw, as the original digests each case of the core's test (`SpriteDrawCases.h`): what the PS4
	 * build's draw of the item asks of the GPU, made by the oracle, one digest a case.
	 */
	namespace SpriteDrawDigests
	{
		inline constexpr std::array<std::string_view, 48> Draw = {
			"5cd8e5ebd4b60d3f", "ea98398fae9ca8f6", "dcb994bfd7c556a9", "375201cb8fd55179",
			"e81a338e64a3cd11", "9ca782f201bfbdb0", "5dde803af00cee20", "22454d150509f741",
			"ed1960293ee5a957", "a56bab361d764318", "93a87dca9301f5e6", "9069ca78e7450a28",
			"6e65ace6b91c66c9", "8b4c4e41b630fe18", "ca26be5c78611efa", "27bd0153b9333638",
			"9069ca78e7450a28", "ce55cd418b0a637c", "12b9e6aa28127824", "9069ca78e7450a28",
			"5dde803af00cee20", "5c08d28b29d7f8c3", "459557bbc2262127", "a6f689bf1bc28ec8",
			"970a18d2bf9b3069", "ded46e463d5f965d", "c5609031a759d90d", "5dde803af00cee20",
			"2eb86788c3ed2bdb", "a8b84a658d8bd4b6", "9069ca78e7450a28", "f4f7bb1e21efd7d1",
			"60431a816de15643", "c140e682533ed056", "bc299a58433cc57f", "8f067d930630b8dc",
			"c3d2c43ca9eaba84", "85806ecbaffb3ec0", "e2f1eb0e38be8311", "212840d4d9ae234f",
			"528098a5b2a9a27a", "e720ed3e9e961c5a", "8707568f43da018d", "bf359558bc330dc6",
			"a0618d9317d15736", "84954b748dcf4ec7", "3584f4b3110b8d81", "9069ca78e7450a28",
		};
	}
}

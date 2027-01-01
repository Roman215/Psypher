#pragma once

// Written from the game's programs; held to them by the project's tools. Do not edit.

#include "Foundation/Types.h"

namespace Psypher::OutputMatrixData
{
	/** Mono: every speaker of the mix shared between the output's front pair. Both releases' programs hold the same. */
	inline constexpr float Mono[8][8] = {
		{
			0x1.6b851ep-1f, 0x1.6b851ep-1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0x1.6b851ep-1f, 0x1.6b851ep-1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0x1p+0f, 0x1p+0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0x1p-1f, 0x1p-1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0x1p-1f, 0x1p-1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0x1.6b851ep-2f, 0x1.6b851ep-2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0x1.6b851ep-2f, 0x1.6b851ep-2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
	};

	/** Stereo: each speaker of the mix to its own. */
	inline constexpr float Stereo[8][8] = {
		{
			0x1p+0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0.0f, 0x1p+0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0.0f, 0.0f, 0x1p+0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0.0f, 0.0f, 0.0f, 0x1p+0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0.0f, 0.0f, 0.0f, 0.0f, 0x1p+0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0x1p+0f, 0.0f, 0.0f,
		},
		{
			0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0x1p+0f, 0.0f,
		},
		{
			0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0x1p+0f,
		},
	};

}

#pragma once

#include "Foundation/Types.h"

#include <array>

namespace Psypher
{
	/** The light an object carries, which a dark stage is lit by: where it stands from the object's place, its colour
	 * (the darkness there turns to it, as dark as its alpha) and its radius, which swells by a wave at its phase (degrees). */
	struct FObjectLight
	{
		bool bOn = false;
		std::array<float, 2> Offset{};
		std::array<uint8, 4> Colour{0, 0, 0, 255};
		float Radius = 100.0f;
		float Phase = 0.0f;
	};

	/** A light as it falls on a dark stage: its place, its radius and the height of the floor under it; `bOnFloor`, it
	 * lies along that floor and shrinks with the height over it. */
	struct FStageLight
	{
		std::array<float, 2> Place{};
		float Radius = 0.0f;
		float FloorHeight = 100000.0f;
		std::array<uint8, 4> Colour{};
		bool bOnFloor = false;
	};
}

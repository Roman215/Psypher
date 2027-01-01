#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <array>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/** A span of an area's shade: what it casts at its two ends, blended from the one to the other across it. */
	struct FAreaShadeSpan
	{
		float From = 0.0f;
		float To = 0.0f;
		/** The shade the span sets among the area's (the lanes' spans); the actors' is one alone. */
		int16 Shade = 0;
		/** The fog's colour at each end, and how dark it is there (0 to 1). */
		std::array<std::array<uint8, 3>, 2> Colours{};
		std::array<float, 2> Darkness{};
		/** The light at each end: red, green, blue, alpha. */
		std::array<std::array<uint8, 4>, 2> Lights{};
	};

	/** A drawing of a lane: a sprite at its place. */
	struct FAreaPart
	{
		float X = 0.0f;
		float Y = 0.0f;
		float ScaleX = 1.0f;
		float ScaleY = 1.0f;
		float Turn = 0.0f;
		/** Its animations' file and its picture, among the area's names. */
		uint16 AnimationFile = 0;
		uint16 Picture = 0;
		uint16 Animation = 0;
		uint16 Flags = 0;
		std::array<uint8, 4> Colour{};
		std::array<uint8, 3> FogColour{};
		/** 255 without fog, 0 the fog's colour alone. */
		float Clear = 255.0f;
		/** Its own shade (-1: its lane's). */
		int16 Shade = -1;
		/** The steps it waits before it moves. */
		int32 Delay = 0;
	};

	namespace AreaPartFlags
	{
		constexpr uint16 FlipX = 0x01;
		constexpr uint16 FlipY = 0x02;
		constexpr uint16 MovesUnseen = 0x04;
		/** Its animation is begun at a time reckoned from its distance. */
		constexpr uint16 StartsByDistance = 0x08;
		constexpr uint16 RestartsUnseen = 0x10;
	}

	/** A floor of the ground's lane, from one end to the other. */
	struct FAreaFloor
	{
		std::array<float, 2> From{};
		std::array<float, 2> To{};
		uint32 Kind = 0;
	};

	namespace AreaLaneFlags
	{
		/** The lane the actors stand on. */
		constexpr uint16 Ground = 0x01;
		constexpr uint16 HeldToActor = 0x04;
	}

	struct FAreaLane
	{
		/** How far the lane goes as the view goes, across and down (1: with the ground). */
		float FactorX = 1.0f;
		float FactorY = 1.0f;
		uint16 Flags = 0;
		/** The shade its parts take (-1: none). */
		int16 Shade = -1;
		std::vector<FAreaPart> Parts;
		std::vector<FAreaFloor> Floors;
	};

	/** An area of the Classic game: its lanes from the farthest to the nearest, its art's files, its light. */
	struct FClassicArea
	{
		float Width = 0.0f;
		float Height = 0.0f;
		/** Where the view may lie, and where the actors may: left, top, right, bottom. */
		std::array<float, 4> ViewBounds{};
		std::array<float, 4> ActorBounds{};
		/** Its art's files: each picture's and its animations', under the names the game first had for them. */
		std::vector<std::string> Files;
		std::vector<FAreaLane> Lanes;
		/** How many shades its lanes and their parts take theirs from, and the spans that set them. */
		int32 Shades = 0;
		std::vector<FAreaShadeSpan> LaneShades;
		std::vector<FAreaShadeSpan> ActorShades;
	};

	/**
	 * Reads an area (.ard), the same bytes on both consoles: little-endian chunks, each a tag, the size of its body, the
	 * size of its header and its children's count. "OARE" (a 0x20-byte header) holds one stage, "OSTG" (its size, its
	 * bounds, its files' names, 0x20 bytes each), then the shades its header counts, "OSSE" for the lanes and "OSOE" for
	 * the actors (spans of 0x20 bytes); the stage's children are its lanes, "OLAN", whose header goes on with the lane's
	 * parts (0x30 bytes) and floors (0x14). A chunk that runs past its parent or whose records do not fill it makes the
	 * file an error.
	 */
	PSYPHERCORE_API TResult<FClassicArea> ReadClassicArea(std::span<const uint8> Bytes);
}

#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <array>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/** What a scene's key does when the page's clock reaches its start. Each mode's scene player acts on the kinds it
	 * knows and passes over the others: the Refined mode's knows Animate to Drift, Command and UncheckedBalloon; the
	 * Classic mode's all but UncheckedBalloon. */
	enum class ESceneKeyKind : uint8
	{
		None = 0,
		Animate = 1,
		Balloon = 2,
		Place = 3,
		Move = 4,
		MoveOn = 5,
		Approach = 6,
		Drift = 7,
		Fade = 8,
		Hide = 9,
		Effect = 10,
		Tint = 11,
		Command = 12,
		UncheckedBalloon = 13,
	};

	/** A timed key of a scene's track: an actor's animation, a move, a speech balloon, a command of the actor's own. */
	struct FSceneKey
	{
		ESceneKeyKind Kind = ESceneKeyKind::None;
		/** The page's step the key fires on, and the steps it lasts. */
		uint16 Start = 0;
		uint16 Length = 0;
		/** A balloon's message number in the scene's sheet (-1 elsewhere). */
		int16 Message = -1;
		/** A balloon's style bits. */
		uint16 Flags = 0;
		/** How the actor faces, which layer it takes, how its animation is set. */
		uint16 Options = 0;
		/** The fields the key's kind shows; one of them turns the actor by the scene's direction. */
		uint16 Fields = 0;
		/** A position, a second position or offset, or a speed, by the kind. */
		std::array<float, 4> Values{};
		/** A balloon's style and placement, a fade's opacity (the first read as a float), a tint's colour. */
		std::array<int32, 4> Integers{};
		/** A command's name, the animation set when the key fires and the one set when its steps end. */
		std::string Command;
		std::string Animation;
		std::string NextAnimation;
	};

	/** A track of a scene's page: the keys for the actor of its name, and where that actor starts. */
	struct FSceneTrack
	{
		std::string Actor;
		uint8 Flags = 0;
		/** The actor's tint (red, green, blue, alpha), its start, its layer: the Classic mode's player reads them. */
		std::array<uint8, 4> Colour{};
		float X = 0.0f;
		float Y = 0.0f;
		uint8 Layer = 0;
		/** A number the scene gives its actor, which the actors read. */
		int8 Slot = 0;
		std::vector<FSceneKey> Keys;
	};

	/** A page of a scene: its tracks played together for its length in steps. */
	struct FScenePage
	{
		uint8 Flags = 0;
		uint16 Length = 0;
		/** The view's scale and the screen's tint (its alpha in 128ths), read by the Classic mode's player. */
		float Zoom = 0.0f;
		std::array<uint8, 4> Tint{};
		/** The scene's sound (-1: none). */
		int32 Sound = -1;
		std::vector<FSceneTrack> Tracks;
	};

	/** A scene script (.odb): one page, or a second one a scene plays when met again. */
	struct FSceneScript
	{
		std::vector<FScenePage> Pages;
	};

	/**
	 * Reads a scene script (.odb), the same bytes on both consoles: little-endian chunks, each a tag, the size of its
	 * body, the size of its header and its children's count. "ODB0" (a 0x20-byte header) holds its pages; a page,
	 * "ODBP" (0x30 bytes), its tracks; a track, "ODBT", a 0x40-byte header (its key count at 0x10, its actor's name at
	 * 0x28) and its keys of 0x80 bytes, counted in its header's size. A chunk that runs past its parent, a track whose
	 * keys do not fill it, or a page or file not ending with its last child, make the file an error.
	 */
	PSYPHERCORE_API TResult<FSceneScript> ReadSceneScript(std::span<const uint8> Bytes);
}

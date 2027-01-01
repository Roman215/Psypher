#pragma once

#include "Foundation/Types.h"

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace Psypher
{
	/** The books of Alice's attic, by the game's numbers: the five stories by whom they are of, then the two that close
	 * them. */
	namespace AtticBooks
	{
		constexpr int32 Stories = 5, LastBattles = 5, Endings = 6, Count = 7;
	}

	/** How far a book has been read, as its plate tells it. */
	struct FBookStanding
	{
		/** The chapter it has been read to and the furthest it ever was, the act of the last title shown, and the line
		 * that names the place it was left at (none: -1). */
		int32 Played = 0, Furthest = 0, Act = 0, Place = -1;
		/** Its character's level (from 0) and gold, and the frames it has been read for. */
		int32 Level = 0, Gold = 0;
		uint32 Frames = 0;
	};

	/** The line that names a stage for a book's plate, by its file's number (none: -1). */
	PSYPHERCORE_API int32 PlaceLine(int32 StageNumber);

	/** A book lying on the attic's floor: where across it, and the way it faces. */
	struct FLyingBook
	{
		float Across = 0.0f, Facing = -1.0f;

		/** How far it reaches to its left and to its right. */
		float Leftward() const { return Facing <= 0.0f ? 50.0f : 23.0f; }
		float Rightward() const { return Facing <= 0.0f ? 23.0f : 50.0f; }
	};

	/** Where the books of a row (in order across the floor) slide to once one of them has been put down among them: each clear
	 * of it and of one another, kept within the stage's sides as the game does it. */
	PSYPHERCORE_API std::vector<float> MakeRoom(std::span<const FLyingBook> Row, std::size_t PutDown, float Left, float Right);

	/** The screens the attic opens for itself. */
	enum class EAtticScreen : uint8 { None, Archive, Bookshelf };

	/**
	 * Alice's attic, where every game begins and every book ends: what its scene lays in it, and what Alice tells each frame
	 * of what she does there.
	 */
	struct FAttic
	{
		// What its scene lays in it.
		/** How far each book with a plate has been read. */
		std::array<FBookStanding, AtticBooks::Endings> Standing;
		/** How many books lie here: the first ones, by their numbers. */
		int32 Lying = 1;
		/** The book she comes out of (none: she comes in by the door). */
		std::optional<int32> ComesOutOf;
		/** The order the stories' last battles are being fought in (none: -1), a book of which is not taken up unasked. */
		std::array<int32, AtticBooks::Stories> Order{-1, -1, -1, -1, -1};
		/** The last book asks which of its two endings is wanted. */
		bool bAsksEnding = false;
		/** The books the shelf holds. */
		int32 Shelved = 0;
		/** She speaks. */
		bool bSpeaks = false;

		// What she tells.
		/** The name over the thing she may take: its line, where, and which thing (none: no line). */
		struct FName
		{
			int32 Line = -1;
			std::array<float, 2> Place{};
			const void* Thing = nullptr;
		};
		FName Name;
		/** The names of the chair and of the shelf may stand over them; where the chair is. */
		bool bNamesPlaces = false;
		std::array<float, 2> Chair{};
		/** The book whose plate is up (none: none is). */
		std::optional<int32> Plate;
		/** The help at the picture's foot (none: -1); put away at once. */
		int32 Help = -1;
		bool bHelpGone = false;
		/** A screen she has gone to: none once it has closed. */
		EAtticScreen Asked = EAtticScreen::None;
		/** The book she has opened, and the last one's ending asked for (0: neither). */
		std::optional<int32> Opened;
		int32 Ending = 0;

		bool InOrder(int32 Book) const;
	};
}

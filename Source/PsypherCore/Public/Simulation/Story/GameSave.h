#pragma once

#include "Foundation/Result.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Player/PlayerRecord.h"
#include "Simulation/RoundMemory.h"
#include "Simulation/Story/LastBattles.h"
#include "Simulation/Story/SaveDate.h"
#include "Simulation/Story/Story.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace Psypher
{
	/** The game's own flags, kept before those of its stages (FStageProgress::PrefixFlags). */
	namespace GameFlag
	{
		/** The roll that ends the second ending has been seen. */
		constexpr std::size_t WholeRollSeen = 0;
		/** A book lies in the attic (the first always does); it has been seen there; it has been picked up once. */
		constexpr std::size_t BookLies = 1, BookSeen = 8, BookPickedUp = 15;
		/** The last battles' scenes that have been seen, by who was sent to each: the second ending is there for whoever has
		 * seen the first LastScenesAsked of them. Then the scenes of the two endings. */
		constexpr std::size_t LastScenes = 29, LastScenesAsked = 55, EndingScenes = 86, EndingScenesCount = 4;
		/** A book's plate has been shown, as it is when it is first opened. */
		constexpr std::size_t PlateShown = 100;
		/** The game has been played to its end; it was begun from one that had been, its foes tougher. */
		constexpr std::size_t Cleared = 107, Tough = 108;
		/** How far the story has come, by its parts. */
		constexpr std::size_t FirstPart = 200, LastPart = 206;
	}

	/**
	 * A game as it is kept: each character's book as it was left, what the books have in common, and when it was saved. The
	 * game in play keeps one too, where a book put down waits for being taken up again.
	 */
	struct FGameSave
	{
		/** The stories' books; the battles' and the endings' come after them. */
		static constexpr std::size_t BookCount = 5;
		/** The most times a game's saves are counted. */
		static constexpr int32 MostSaves = 10000;

		/** Where she stood: the round, its stage by its place in it, and the place on that. */
		struct FPlace
		{
			int32 Round = 0;
			std::size_t Stage = 0;
			std::array<float, 2> Position{};
			float Facing = 1.0f;
		};
		struct FBook
		{
			/** It has been opened. */
			bool bPlayed = false;
			FStory::FStanding Story;
			/** None: at the round of the chapter, on its home stage. */
			std::optional<FPlace> Place;
			/** What is her own of it counts: what the books share is the game's. */
			FPlayerRecord Player;
			FRoundMemory Memory;
			/** Her own of the flags the books else share (FStageProgress::OwnFlag). */
			bool bOwnFlag = false;
			/** The time spent in it, in frames. */
			uint64 Frames = 0;
		};

		std::array<FBook, BookCount> Books;
		FLastBattles LastBattles;
		/** What the characters have found and learned, all but what is each one's own. */
		FInventoryProgress Progress;
		std::array<FBoxInventory, BookCount> ItemBoxes;
		/** The game's flags and its stages', and the battles' grades. */
		std::bitset<65536> StageFlags;
		decltype(FStageProgress::PrefixFlags) Flags;
		FStageGrades Grades;
		/** The book last played (-1 none yet). */
		int32 LastBook = -1;
		EDifficulty Difficulty = EDifficulty::Normal;

		/** The time played, in frames. */
		uint64 Frames = 0;
		FSaveDate Saved;
		int32 TimesSaved = 0;
		/** Its place in the order in which all the games were saved. */
		uint32 Order = 0;

		/** A frame played, in a story's book or the battles' (none: in the attic), up to a thousand hours. */
		PSYPHERCORE_API void CountFrame(std::optional<int32> Book);
		bool bCleared() const { return Flags.test(GameFlag::Cleared); }
		bool bTough() const { return Flags.test(GameFlag::Tough); }
		/** Every scene of the last battles has been seen, whoever was sent to them. */
		PSYPHERCORE_API bool SawLastScenes() const;
		/** The story's parts behind it, 0 to 7. */
		PSYPHERCORE_API int32 Parts() const;

		/** A book put down: how she and her round stand, where she stands, and what the books share. */
		PSYPHERCORE_API void Keep(int32 Book, const FPlayerRecord& Player, const FStory& Story, const FRoundMemory& Memory,
			std::optional<FPlace> Place);
		/** The flags and the grades of her round alone are kept, as they are of a last battle: nothing of it stays with her. */
		PSYPHERCORE_API void KeepFlags(const FRoundMemory& Memory);
		/** A book taken up again, with what the others have changed since. */
		PSYPHERCORE_API FPlayerRecord PlayerOf(int32 Book) const;
		PSYPHERCORE_API FRoundMemory MemoryOf(int32 Book) const;

		/** A game played to its end begun again, its foes tougher: the characters keep what they have learned and own, and the
		 * story, its rounds, the text pages and the dishes eaten begin anew. */
		PSYPHERCORE_API void BeginAgain();

		/** Its file's bytes, with a seal that tells a broken one; and a game of them, or why they are none. */
		PSYPHERCORE_API std::vector<uint8> Write() const;
		PSYPHERCORE_API static TResult<std::unique_ptr<FGameSave>> Read(std::span<const uint8> Bytes);
	};
}

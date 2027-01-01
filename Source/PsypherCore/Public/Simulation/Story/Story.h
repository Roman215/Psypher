#pragma once

#include "Formats/RefinedTables.h"
#include "Simulation/ArrangementDrops.h"

#include <array>
#include <compare>
#include <optional>
#include <utility>
#include <vector>

namespace Psypher
{
	/** How an area of the world stands at a chapter: not to be gone to, to be gone to, or where the story is. */
	enum class EAreaStands : uint32 { Closed, Open, Story };

	/** How far a book has been told: the chapter and the act of the scenes that have been seen. */
	struct FStoryTold
	{
		int32 Chapter = 0, Act = 0;

		auto operator<=>(const FStoryTold&) const = default;
	};

	/**
	 * A book's story as its player has brought it on: the chapter played (0 the prologue, 1 to 7), how far into it she is, and
	 * the chapter reached. What moves it on are its events, each a scene and what follows it. A chapter gone back to is
	 * played without moving the story on.
	 */
	class FStory
	{
	public:
		/** How far into its chapter the story is: begun, a round of it entered, its area entered, its boss gone to, and
		 * past the end of the last. */
		enum class EAct : uint8 { Begun, Entered, InArea, AtBoss, Over };
		/** The game's list of the rounds: each character's nine in turn, by chapter. */
		using FRounds = std::vector<std::array<FRoundInfoEntry, 9>>;

		static constexpr int32 LastChapter = 7;
		/** How a story stands, as a saved game keeps it. */
		struct FStanding
		{
			int32 Played = 0, Furthest = 0;
			EAct Act = EAct::Begun;
			/** The act of the last title shown, and the place come to last, which tell where the book was left. */
			int32 ActShown = 0, PlaceShown = 0;
			/** How far it has been told, which a game begun again keeps. */
			FStoryTold Told;
		};
		/** The story's areas are its rounds' numbers, 1 to 8; the travellers' town's; none; the Churning Rift's, where every
		 * boss is fought one after another; and the last battles' round. */
		static constexpr int32 Town = 9, NoArea = 8, Rift = 10, LastBattles = 11;

		FStory() = default;
		/** A book at the beginning of a chapter, reached for the first time. */
		FStory(int32 InBook, int32 InChapter, FRounds InRounds)
			: Book(InBook), Played(InChapter), Furthest(InChapter), Rounds(std::move(InRounds)) {}

		/** How it stands, and gone on with as it stood. */
		FStanding Standing() const { return {Played, Furthest, Stands, ActShown, PlaceShown, UpTo}; }
		void Resume(const FStanding& Stood)
		{
			Played = Stood.Played;
			Furthest = Stood.Furthest;
			Stands = Stood.Act;
			ActShown = Stood.ActShown;
			PlaceShown = Stood.PlaceShown;
			UpTo = Stood.Told;
		}

		/** Past the stories, whoever this one is of is sent to one of the last battles, by its number from 1: that counts as the
		 * chapter, the story is whole and nothing moves it on. */
		void GoToLastBattle(int32 Battle, int32 InActShown)
		{
			Played = Battle;
			Furthest = LastChapter;
			Stands = EAct::Over;
			ActShown = InActShown;
			bLastBattles = true;
		}

		/** The game has been told whole: the Churning Rift opens in a last chapter. */
		void OpenRift(bool bWhole) { bRiftOpens = bWhole; }

		int32 Chapter() const { return Played; }
		int32 Reached() const { return Furthest; }
		EAct Act() const { return Stands; }
		/** The chapter played is the one the story has come to, and is not over: only then does anything move the story on. */
		bool StandsHere() const { return Played == Furthest && !(Played == LastChapter && Stands == EAct::Over); }

		/** A round's entry at the chapter played, by its number (none: the list has no such). */
		const FRoundInfoEntry* Round(int32 Number) const
		{
			if (Number == Rift)
			{
				return &RiftStands[bRiftOpens && Played == LastChapter ? 1 : 0];
			}
			// The last battles' is the one past the last chapter's, with the character's first round.
			return Number == LastBattles ? EntryAt(1, LastChapter + 1) : EntryAt(Number, Played);
		}
		PSYPHERCORE_API EAreaStands Area(int32 Number) const;
		/** The area the story is in at a chapter; at the one played. */
		PSYPHERCORE_API int32 AreaOf(int32 InChapter) const;
		int32 StoryArea() const { return AreaOf(Played); }
		bool TownOpen() const { return Area(Town) != EAreaStands::Closed; }
		/** The travellers' village is where the story's base is. */
		PSYPHERCORE_API bool TownIsBase() const;
		/** Valentine is its capital, as the story has come to it. */
		PSYPHERCORE_API bool ValentineIsCapital() const;

		/** Another of the chapters reached played from now on. */
		void GoToChapter(int32 InChapter) { Played = InChapter; }
		/** A stage is entered: the chapter begun is under way. */
		PSYPHERCORE_API void EnterStage();
		/** A title is shown, of an act; a stage is come to, by its round and its file's number. */
		void ShowAct(int32 Act) { ActShown = Act; }
		PSYPHERCORE_API void ComeToPlace(int32 Number, int32 StageNumber);
		/** A scene of a chapter's act has been told. */
		PSYPHERCORE_API void Tell(const FStoryTold& Scene);
		const FStoryTold& Told() const { return UpTo; }

		/** The event that comes as the story's area is entered from the world, as its boss is gone to, and as that is won
		 * over; by the chapter played. */
		PSYPHERCORE_API int32 AreaEvent() const;
		PSYPHERCORE_API int32 BossEvent() const;
		PSYPHERCORE_API int32 WonEvent() const;
		/** What follows an event: the story moved on, unless it stands elsewhere; but a chapter's end leads to the next even
		 * so. True when she is made whole again by it. */
		PSYPHERCORE_API bool Run(int32 Event);

		/** The skill a chapter reached brings her that she might have missed, by the item that teaches it: the first of
		 * those she has yet to learn, the latest chapter's first. */
		PSYPHERCORE_API std::optional<int32> BringsSkill(const FEncounterAcquisitions& Learned) const;

	private:
		/** The Churning Rift is on no list: closed and open, its level and its drops the same. */
		static constexpr FRoundInfoEntry RiftStands[]{{0, 50, 7}, {1, 50, 7}};

		PSYPHERCORE_API const FRoundInfoEntry* EntryAt(int32 Number, int32 InChapter) const;

		int32 Book = 0, Played = 0, Furthest = 0;
		EAct Stands = EAct::Begun;
		int32 ActShown = 0, PlaceShown = 0;
		FStoryTold UpTo;
		bool bLastBattles = false, bRiftOpens = false;
		FRounds Rounds;
	};
}

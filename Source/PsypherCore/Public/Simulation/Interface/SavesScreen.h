#pragma once

#include "Foundation/ByteSource.h"
#include "Simulation/Interface/InterfaceScreen.h"
#include "Simulation/Story/SaveDate.h"
#include "Simulation/Story/SavedGame.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	struct FGameSave;

	/** What there is of the games saved on a console: how many are not among the saved ones yet; else whether they all are, or
	 * are there but cannot be read. Or a copy of saved games was there instead, which is among the others now. */
	struct FConsoleGames
	{
		enum class EFound : uint8 { None, Locked, Known, New, Backup };

		EFound Found = EFound::None;
		int32 New = 0;
	};

	/** What came of bringing those in: how many were, how many found no empty place, and whether the rest could not be written. */
	struct FBroughtGames
	{
		int32 Added = 0, NoPlace = 0;
		bool bFailed = false;
	};

	/** What came of making a copy of the saved games: there may be none yet. */
	enum class EBackedUp : uint8 { Done, Nothing, Failed };

	/** A copy of the saved games as a file to be put elsewhere, and a name for it (empty: there is none). */
	struct FPackedGames
	{
		EBackedUp Made = EBackedUp::Nothing;
		std::string Name;
		std::vector<uint8> Bytes;
	};

	/** The places saved games lie in, as the screens know them: what is asked of one is done at once. */
	class ISavePlaces
	{
	public:
		/** As many as there can be, and as many as the original has. */
		static constexpr int32 Count = 100, OfOriginal = 10;

		virtual ~ISavePlaces() = default;
		/** The game saved in a place, or none; and whether something lies there that is no whole one. */
		virtual const FGameSave* At(int32 Place) const = 0;
		virtual bool IsBroken(int32 Place) const = 0;
		/** The place last saved to or loaded from, and the one of the game in play (-1 none). */
		virtual int32 Last() const = 0;
		virtual int32 InPlay() const = 0;
		/** What there is to go on with, the game saved last first: those saved on their own and at once, which lie in none of the places,
		 * and the last of those in them. And one of them taken up: whether it could be. */
		virtual std::vector<TSavedGame<FGameSave>> Latest() const = 0;
		virtual bool GoOnWith(const TSavedGame<FGameSave>& Saved) = 0;
		/** One of the games has been played to its end. */
		virtual bool HasCleared() const = 0;
		/** The game in play saved to a place; the one saved there taken up in its stead; a place emptied. Whether it could
		 * be. */
		virtual bool Save(int32 Place) = 0;
		virtual bool Load(int32 Place) = 0;
		virtual bool Delete(int32 Place) = 0;
		/** The trophies earned in any of them let go, to be earned anew. */
		virtual void ForgetTrophies() = 0;
		/** The games saved on a console that the player has put beside the game's files, looked for anew; and those of them that
		 * are not here yet, each saved in an empty place. */
		virtual FConsoleGames FindConsoleGames() = 0;
		/** The same among files the player has picked, or a copy that was made to be put elsewhere. */
		virtual FConsoleGames LookIn(std::span<const FGivenFile> Picked) = 0;
		virtual FBroughtGames BringConsoleGames() = 0;
		/** When each copy of them all was made, the newest first; one made now; and the games as they are in one again, those there
		 * are now copied first. Whether they are: else nothing has changed. */
		virtual std::vector<FSaveDate> Backups() const = 0;
		virtual EBackedUp BackUp() = 0;
		/** One made now, to be put elsewhere as well. */
		virtual FPackedGames PackUp() = 0;
		virtual bool GoBackTo(const FSaveDate& Backup) = 0;
	};

	/**
	 * The list of the saved games: to save the game in play to a place, to take up one that was saved, or to choose a
	 * cleared one that a new story begins from. It stays open after a save and after one is deleted, and closes once a
	 * game is loaded or chosen, or as it is left. Or that of the games to go on with, the last one first, which are taken up
	 * unasked.
	 */
	class PSYPHERCORE_API FSavesScreen final : public FInterfaceScreen
	{
	public:
		enum class EKind : uint8 { Save, Load, Cleared, Latest };
		/** The places seen at once. */
		static constexpr int32 Rows = 5;
		/** The frames its list comes up over. */
		static constexpr uint32 ComesIn = 5;

		/** Over the places, which outlast it: with a game in play, or from the title, where nothing is lost by loading. It
		 * may ask first whether to save at all. */
		FSavesScreen(EKind InKind, bool bInFromTitle, ISavePlaces& InPlaces, bool bInAsksFirst = false);

		EKind Kind() const { return Shown; }
		const ISavePlaces& Places() const { return Saved; }
		/** How many rows there are, and the game of one: a place's, or the next of those to go on with, of which it is told how it was saved. */
		int32 Count() const { return Shown == EKind::Latest ? static_cast<int32>(Latest.size()) : Listed; }
		const FGameSave* GameAt(int32 Row) const;
		const TSavedGame<FGameSave>& LatestAt(int32 Row) const { return Latest[static_cast<std::size_t>(Row)]; }
		/** The place chosen, and the first of those seen. */
		int32 Choice() const { return Chosen; }
		int32 Top() const { return WindowTop; }
		/** Counted up each time what lies in the places may have changed. */
		uint32 Reads() const { return ReadCount; }
		/** Its list has come up, and as it is chosen from. */
		bool ListShown() const { return Running() && First != Sequence.Steps()[1]; }
		bool Chooses() const { return Running() && Choosing == Sequence.Steps()[1]; }
		/** A place may be loaded from, or a new story begun from it. */
		bool CanTake(int32 Place) const;
		/** Once it has closed: something was saved, loaded or chosen. */
		bool Answered() const { return bAnswered; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;

	private:
		/** Its steps as it runs: whether to save asked, the list coming up, chosen from. */
		static constexpr uint16 First = 0;
		static constexpr uint16 ComesUp = 1;
		static constexpr uint16 Choosing = 2;

		void Choose(FScreenFrame& Frame);
		/** A question about the place chosen, then the step its yes leads to; anything else leads back to the choosing. */
		void Ask(FScreenFrame& Frame, int32 Message, uint16 Then, bool bNoFirst = false);
		/** What was done told for a moment; true once it has been. */
		bool Told(FScreenFrame& Frame, int32 Message, bool bNumbered = true);
		/** What was asked has been done, which is told next; or it could not be, which another step tells. */
		void Done(bool bDone, uint16 Otherwise);
		void Select(int32 Place);
		/** The places there are to show by now. */
		int32 PlacesNow() const { return PlacesListed(Saved, ISavePlaces::OfOriginal, ISavePlaces::Count, Shown == EKind::Save); }
		int32 StartsAt() const;

		ISavePlaces& Saved;
		EKind Shown;
		bool bFromTitle, bAsksFirst;
		bool bAnswered = false;
		/** The games to go on with, as they were when it was opened. */
		std::vector<TSavedGame<FGameSave>> Latest;
		/** The places shown: more as they are filled, and no fewer until it is opened anew. */
		int32 Listed = 0;
		int32 Chosen = 0, WindowTop = 0;
		uint32 ReadCount = 1;
	};
}

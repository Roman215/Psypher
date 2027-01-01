#pragma once

#include "Games/AsideSaves.h"
#include "Games/ClassicSaves.h"
#include "Games/TrophyRecord.h"
#include "Simulation/GameOptions.h"
#include "Simulation/Interface/SavesScreen.h"
#include "Simulation/Story/GameSave.h"

#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace Psypher
{
	struct FConsoleSave;
	struct FConsoleSaveSearch;

	/** What has been done in any of the games, whether one that is saved tells of it or not: one was played to its end, and the
	 * first ending's staff roll has been seen, and the second's. */
	struct FGamesRecord
	{
		bool bCleared = false;
		std::array<bool, 2> RollSeen{};

		/** What another tells of besides. */
		PSYPHERCORE_API void Join(const FGamesRecord& Other);
		bool operator==(const FGamesRecord&) const = default;
	};

	/** The places for saved games, each a file of its own in a folder, and the options, the games' record and the trophies
	 * beside them. */
	class FGameSaves
	{
	public:
		static constexpr int32 Places = ISavePlaces::Count;

		/** The games in a folder, read (no folder: none yet). */
		PSYPHERCORE_API explicit FGameSaves(std::filesystem::path Folder);

		/** The game saved in a place, or none; and whether a file is there that is no whole one. */
		const FGameSave* At(int32 Place) const { return Games[static_cast<std::size_t>(Place)].Game.get(); }
		bool IsBroken(int32 Place) const { return Games[static_cast<std::size_t>(Place)].bBroken; }
		/** A game saved in a place, as of now: it counts one save more. Why not, when it could not be; what was saved there
		 * before is then there still. */
		PSYPHERCORE_API std::optional<FError> Save(int32 Place, FGameSave& Game, const FSaveDate& Now);
		/** The game saved at once, apart from the places, as of now, in its book or in the attic; and as it lies there (none: null). */
		struct FQuick
		{
			std::unique_ptr<FGameSave> Game;
			bool bInBook = false;
		};
		PSYPHERCORE_API std::optional<FError> SaveQuick(const FGameSave& Game, bool bInBook, const FSaveDate& Now);
		FQuick Quick() const { return Aside(FAside::AtOnce); }
		/** The same saved on its own, as she goes on: whether a battle was won since the last time. */
		PSYPHERCORE_API std::optional<FError> SaveOnItsOwn(const FGameSave& Game, bool bInBook, const FSaveDate& Now, bool bWon);
		/** Another game is in play from now on. */
		void LastStays() { Asides.LastStays(); }
		/** What there is to go on with, the game saved last first; and one of them that lies apart from the places. */
		std::vector<TSavedGame<FGameSave>> Latest() const { return Asides.Latest(*this); }
		PSYPHERCORE_API FQuick Aside(int32 Which) const;
		/** A place emptied. */
		PSYPHERCORE_API std::optional<FError> Delete(int32 Place);

		/** The folder where the player puts the games, and with them what a console has saved of one (none: none is looked for). */
		void LookIn(std::filesystem::path InFolder) { PlayersFolder = std::move(InFolder); }
		const std::filesystem::path& GamesFolder() const { return PlayersFolder; }
		/** How many games of the consoles' save data are not among these yet; and those put into empty places as they are, with
		 * what has been done in any of them. What was last played here is so still. */
		PSYPHERCORE_API int32 CountNew(std::span<const FConsoleSave> Saves) const;
		PSYPHERCORE_API FBroughtGames Bring(std::span<const FConsoleSave> Saves);

		/** Copies of all the games of both modes, with the options, the record and the trophies: when each was made, by which its
		 * folder is named, the newest first; and one made now. */
		PSYPHERCORE_API std::vector<FSaveDate> Backups() const;
		PSYPHERCORE_API TResult<EBackedUp> BackUp(const FSaveDate& Now) const;
		/** A copy as a zip file; and the copies in one made so, or of a folder of saved games, put among the others: how many. One of its
		 * folders without a date in its name is a copy as of now, and one with a game that cannot be read is none. */
		PSYPHERCORE_API FPackedGames Pack(const FSaveDate& Backup) const;
		PSYPHERCORE_API TResult<int32> Unpack(FByteSourcePtr Zip, const FSaveDate& Now) const;
		/** The games again as they are in a copy, once those there are now have been copied as of now. What has been done and earned
		 * since stays so, and the options stay. Why not, when it could not be: nothing has changed then. */
		PSYPHERCORE_API std::optional<FError> GoBackTo(const FSaveDate& Backup, const FSaveDate& Now);

		/** The place last saved to or loaded from, or -1. */
		int32 Last() const { return LastPlace; }
		void Loaded(int32 Place) { LastPlace = Place; }
		/** One of the games has been played to its end. */
		PSYPHERCORE_API bool HasCleared() const;

		/** The options all its games are played by, as last kept (none yet, or none that can be read: as a new game has them);
		 * and kept as they are now set. Kept in memory even when the file cannot be written, which the error tells. */
		const FGameOptions& Options() const { return Chosen; }
		PSYPHERCORE_API std::optional<FError> KeepOptions(const FGameOptions& Options);
		/** The same of the games' record. */
		const FGamesRecord& Record() const { return Done; }
		PSYPHERCORE_API std::optional<FError> KeepRecord(const FGamesRecord& Record);
		/** The trophies of a mode; and kept as they are now. */
		const FTrophyRecord& Trophies(EArchiveSet Of = EArchiveSet::Refined) const { return Of == EArchiveSet::Classic ? WonInClassic : Won; }
		PSYPHERCORE_API std::optional<FError> KeepTrophies(const FTrophyRecord& Trophies, EArchiveSet Of = EArchiveSet::Refined);
		/** Those of them asked for that are not held yet are earned as of now, and kept: which. */
		PSYPHERCORE_API std::vector<int32> EarnTrophies(const FTrophySet& Asked, EArchiveSet Of);

		/** The saved games of the Classic mode, in places of their own. */
		FClassicSaves& Classic() { return ClassicGames; }
		const FClassicSaves& Classic() const { return ClassicGames; }

		/** The clock on the wall. */
		PSYPHERCORE_API static FSaveDate Now();

	private:
		struct FHeld
		{
			std::unique_ptr<FGameSave> Game;
			bool bBroken = false;
		};
		static std::string NameOf(int32 Place);
		/** The names of all the games' files, those of both modes. */
		static std::vector<std::string> GameNames();
		/** Those, and what is copied with them. */
		static std::vector<std::string> CopiedNames();
		std::filesystem::path FileOf(int32 Place) const { return Folder / NameOf(Place); }
		std::filesystem::path BackupOf(const FSaveDate& Made) const;
		/** A game put into a place, the last of all in the order they were saved in. */
		std::optional<FError> Put(int32 Place, std::unique_ptr<FGameSave> Game);
		/** A game from elsewhere put as it is into the place it had there, or the first empty one (false: there is none). */
		TResult<bool> Add(const FGameSave& Game, int32 Wanted);
		using FAside = TAsideSaves<FGameSave>;
		static constexpr const char *OptionsName = "Options.dat", *RecordName = "Record.dat", *TrophiesName = "Trophies.dat", *ClassicTrophiesName = "ClassicTrophies.dat";
		std::filesystem::path OptionsFile() const { return Folder / OptionsName; }
		std::filesystem::path RecordFile() const { return Folder / RecordName; }

		std::filesystem::path Folder, PlayersFolder;
		FAside Asides;
		std::array<FHeld, Places> Games;
		FClassicSaves ClassicGames;
		FGameOptions Chosen;
		FGamesRecord Done;
		FTrophyRecord Won, WonInClassic;
		int32 LastPlace = -1;
	};

	/** The saved games as the screens know them, with the game in play; both outlast it. */
	class FSavePlaces final : public ISavePlaces
	{
	public:
		PSYPHERCORE_API FSavePlaces(FGameSaves& InSaves, std::unique_ptr<FGameSave>& InGame);
		PSYPHERCORE_API ~FSavePlaces() override;

		const FGameSave* At(int32 Place) const override { return Saves.At(Place); }
		bool IsBroken(int32 Place) const override { return Saves.IsBroken(Place); }
		int32 Last() const override { return Saves.Last(); }
		int32 InPlay() const override { return Own; }
		std::vector<TSavedGame<FGameSave>> Latest() const override { return Saves.Latest(); }
		PSYPHERCORE_API bool GoOnWith(const TSavedGame<FGameSave>& Saved) override;
		/** The game gone on with so was in its book, not in the attic. */
		bool GoesOnInBook() const { return bInBook; }
		bool HasCleared() const override { return Saves.HasCleared(); }
		PSYPHERCORE_API bool Save(int32 Place) override;
		PSYPHERCORE_API bool Load(int32 Place) override;
		PSYPHERCORE_API bool Delete(int32 Place) override;
		PSYPHERCORE_API void ForgetTrophies() override;
		PSYPHERCORE_API FConsoleGames FindConsoleGames() override;
		PSYPHERCORE_API FConsoleGames LookIn(std::span<const FGivenFile> Picked) override;
		PSYPHERCORE_API FBroughtGames BringConsoleGames() override;
		std::vector<FSaveDate> Backups() const override { return Saves.Backups(); }
		PSYPHERCORE_API EBackedUp BackUp() override;
		PSYPHERCORE_API FPackedGames PackUp() override;
		PSYPHERCORE_API bool GoBackTo(const FSaveDate& Backup) override;

		/** The game saved at once as it stands, in its book or in the attic: the game in play goes on as if it had not been. */
		PSYPHERCORE_API bool SaveQuick(bool bInItsBook);
		/** The same on its own, as she goes on: whether a battle was won since the last time. */
		PSYPHERCORE_API bool SaveOnItsOwn(bool bInItsBook, bool bWon);
		/** The last one saved so stays, whatever is saved next. */
		void LastStays() { Saves.LastStays(); }
		/** The game saved so is the one in play. */
		PSYPHERCORE_API void TakeUp(std::unique_ptr<FGameSave> Taken);

		/** A new game in play; or one saved in a place, played to its end, begun again. */
		PSYPHERCORE_API void Begin();
		PSYPHERCORE_API void BeginAgain(int32 Place);
		/** The game in play as it was last saved, loaded or begun: what has been done since is lost but for which book was
		 * played last. */
		PSYPHERCORE_API void PutBack();
		/** Done before a save: the book that is played put down in the game as it stands. */
		std::function<void()> KeepsBook;

	private:
		/** The game in play is what it is put back to from now on. */
		void Remember();
		/** What `Writes` does with the game as it stands, its book put down in it: it goes on as if it had not been. */
		bool WriteAside(const std::function<std::optional<FError>(const FGameSave&)>& Writes);
		/** What there is of the consoles' games that were found last. */
		FConsoleGames Told() const;

		FGameSaves& Saves;
		std::unique_ptr<FGameSave>& Game;
		std::unique_ptr<FGameSave> Before;
		int32 Own = -1;
		bool bInBook = true;
		/** What was found when it was last looked for. */
		std::unique_ptr<FConsoleSaveSearch> OfConsoles;
	};
}

#pragma once

#include "Games/AsideSaves.h"
#include "Simulation/Classic/ClassicSave.h"

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Psypher
{
	/** The places for saved games of the Classic mode, each a file of its own in the folder of the others. */
	class FClassicSaves
	{
	public:
		/** As many as there can be, and as many as the original has. */
		static constexpr int32 Places = 100, OfOriginal = 5;

		/** The games in a folder, read (no folder: none yet). */
		PSYPHERCORE_API explicit FClassicSaves(std::filesystem::path Folder);

		/** The game saved in a place, or none; and whether a file is there that is no whole one. */
		const Simulation::FClassicSave* At(int32 Place) const { return Games[static_cast<std::size_t>(Place)].Game.get(); }
		bool IsBroken(int32 Place) const { return Games[static_cast<std::size_t>(Place)].bBroken; }
		PSYPHERCORE_API bool HasAny() const;
		/** One of them has been played to its whole end. */
		PSYPHERCORE_API bool HasEnded() const;

		/** A game saved in a place, as of now; why not, when it could not be: what was saved there before is then there still. */
		PSYPHERCORE_API std::optional<FError> Save(int32 Place, Simulation::FClassicSave& Game, const FSaveDate& Now);

		/** The game saved at once, apart from the places, as of now, in a book or in the room; and as it lies there (none: null). */
		struct FQuick
		{
			std::unique_ptr<Simulation::FClassicSave> Game;
			std::optional<int32> Book;
		};
		PSYPHERCORE_API std::optional<FError> SaveQuick(const Simulation::FClassicSave& Game, std::optional<int32> Book, const FSaveDate& Now);
		FQuick Quick() const { return Aside(FAside::AtOnce); }
		/** The same saved on its own, as she goes on: whether a battle was won since the last time. */
		PSYPHERCORE_API std::optional<FError> SaveOnItsOwn(const Simulation::FClassicSave& Game, std::optional<int32> Book, const FSaveDate& Now, bool bWon);
		/** Another game is in play from now on. */
		void LastStays() { Asides.LastStays(); }
		/** What there is to go on with, the game saved last first; and one of them that lies apart from the places. */
		std::vector<TSavedGame<Simulation::FClassicSave>> Latest() const { return Asides.Latest(*this); }
		PSYPHERCORE_API FQuick Aside(int32 Which) const;

		/** The files' names of those that lie apart begin with it. */
		using FAside = TAsideSaves<Simulation::FClassicSave>;
		static constexpr const char* Prefix = "Classic";

		/** A game from elsewhere put as it is into the place it had there, or the first empty one, or why it could not be written;
		 * false: none is empty. What was last played here is so still. */
		PSYPHERCORE_API TResult<bool> Add(const Simulation::FClassicSave& Game, int32 Wanted);

		/** The place last saved to or loaded from (none yet: the first). */
		int32 Last() const { return LastPlace; }
		void Loaded(int32 Place) { LastPlace = Place; }
		/** The name of a place's file. */
		PSYPHERCORE_API static std::string NameOf(int32 Place);

	private:
		struct FHeld
		{
			std::unique_ptr<Simulation::FClassicSave> Game;
			bool bBroken = false;
		};
		std::filesystem::path FileOf(int32 Place) const { return Folder / NameOf(Place); }
		/** A game put into a place, the last of all in the order they were saved in. */
		std::optional<FError> Put(int32 Place, std::unique_ptr<Simulation::FClassicSave> Game);

		std::filesystem::path Folder;
		FAside Asides;
		std::array<FHeld, Places> Games;
		int32 LastPlace = 0;
	};
}

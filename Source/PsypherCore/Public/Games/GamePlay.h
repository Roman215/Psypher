#pragma once

#include "Foundation/Result.h"
#include "Games/Achievements.h"
#include "Games/GameLibrary.h"
#include "Games/GameRun.h"
#include "Games/GameSaves.h"
#include "Games/PlayersMods.h"
#include "Games/UpdateCheck.h"

#include <atomic>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace Psypher
{
	/** Where the player's files lie: their copies of the game; their mods, and what mods are made from; their saved games with the
	 * options and trophies. */
	struct FPlayersFolders
	{
		std::filesystem::path Games, Mods, Exports, Saves;
	};

	class IGameTyping;
	class IWebPages;

	/** The program a game is played in, as the game asks for things of it. */
	class IGameProgram
	{
	public:
		virtual ~IGameProgram() = default;
		/** A new shelf for the pictures of a game that begins; it stays until the next is asked for. */
		virtual IPictureShelf& NewShelf() = 0;
		/** What is to be heard from now on (null: nothing). */
		virtual void Hear(std::shared_ptr<FSoundQueue> Sound) = 0;
		/** The window, whose shape may be set among the options (none: it may not). */
		virtual IGameWindow* Window() = 0;
		/** The web, which the port's newest version is asked for on (none: it is not). */
		virtual IWebPages* Web() = 0;
		/** It was started by a launcher that brings the port's new versions itself: the game asks for none. */
		virtual bool IsKeptUpToDate() const { return false; }
		/** What the player types into the menus is taken by it (none: nothing can be typed, and nobody signs in to RetroAchievements). */
		virtual IGameTyping* Typing() { return nullptr; }
		/** The files of their copies the player has picked, on a device whose folders cannot be looked through (any other: none, and they put
		 * them in the games' folder). */
		virtual std::optional<std::vector<FGivenFile>> PickedFiles() { return std::nullopt; }
		/** The port's own version ("0.1.0"). */
		virtual std::string Version() const = 0;
		/** The player leaves the program. */
		virtual void Quit() = 0;
		/** The computer's own language ("de-AT"). */
		virtual std::string ComputersLanguage() const = 0;

		enum class ETold : uint8 { Note, Warning, Trouble };
		/** For the log. */
		virtual void Tell(ETold What, const std::string& Line) = 0;
	};

	/** The game being played from the player's own copy: found in their folder, begun at the title of the mode played last, left for its
	 * other mode and back. While
	 * another window is in front it stands still and is silent, or not, as the player has chosen. */
	class FGamePlay
	{
	public:
		/** The program outlasts it. */
		PSYPHERCORE_API FGamePlay(FPlayersFolders InFolders, IGameProgram& InProgram);
		PSYPHERCORE_API ~FGamePlay();
		FGamePlay(const FGamePlay&) = delete;
		FGamePlay& operator=(const FGamePlay&) = delete;

		/** Looks through the games' folder and begins to play; false when no release is there, or none that plays. */
		PSYPHERCORE_API bool Begin();
		/** A game is played, or is about to be again. */
		bool IsPlaying() const { return Run != nullptr || bResets; }
		/** Null while none is. */
		const FGameRun* Playing() const { return Run.get(); }

		/** Why a release that is there does not play (empty: none is there). */
		const std::string& Problem() const { return Trouble; }
		/** What lies in the games' folder and is no release that plays, a sentence each. */
		const std::vector<std::string>& NotPlayed() const { return Remarks; }
		/** What the player is told while no game is played: what plays, where it goes, and what is there. */
		PSYPHERCORE_API std::string Notice() const;

		/** A display frame's time passes, for a window so many times as wide as it is high (0: there is none). */
		PSYPHERCORE_API void Advance(double Seconds, FPlayersPad& Pad, float WindowShape);
		/** Another window has come in front of the game's, or the game's has come back. */
		void SetInBackground(bool bBehind) { bInBackground = bBehind; }
		/** How strongly the pad's large motor turns now, of 255. */
		PSYPHERCORE_API uint8 Shakes() const;
		/** It is to be heard now, whichever window is in front. */
		PSYPHERCORE_API bool IsHeard() const;
		/** The game that is played is left as it stands. */
		PSYPHERCORE_API void Leave();

	private:
		using FDress = std::shared_ptr<const Presentation::FNoticeDress>;

		/** The game at its title, from the first release that plays. */
		void BeginTitle();
		/** The same of the Classic game; Refined's, when none plays. */
		void BeginClassic();
		/** One of the two games from the first release that plays it; or why none does, a line for each (no release: none). */
		std::string BeginFirst(EArchiveSet Mode);
		/** One of a release's games is played from its title on, or why it is not. */
		std::optional<FError> BeginGame(const FFoundRelease& Release, EArchiveSet Mode);
		/** The title of the game that is played, or was. */
		void BeginAgain();
		/** The PS3's system files looked for beside the games, on a thread of their own, for they may lie packed; and the dress they give
		 * the trophies' notices in the game's language, once it is there, handed to the game. */
		void LookForDress();
		void DressNotices();

		const FPlayersFolders Folders;
		IGameProgram& Program;
		/** They outlast the game that is played over them. */
		FGameSaves Saves;
		FPlayersMods Mods;
		FUpdateCheck Updates;
		/** RetroAchievements' for the Classic mode (none: null). */
		std::unique_ptr<FAchievements> Achievements;
		std::vector<FFoundRelease> Releases;
		std::unique_ptr<FGameRun> Run;
		/** The release that is played (none yet: null), and which of its games. */
		const FFoundRelease* Chosen = nullptr;
		bool bClassic = false;
		bool bInBackground = false;
		/** The player has asked for the title with the reset's buttons: it comes after a dark frame. Or for the quick save, which is gone
		 * on with from there at once. */
		bool bResets = false, bToQuickSave = false;
		std::thread DressComing;
		std::atomic<bool> bDressCame{false};
		FDress ComingDress, NoticeDress;
		/** The language it is in, or comes in (none: it was not looked for yet). */
		std::optional<ELanguage> DressLanguage;
		std::string Trouble;
		std::vector<std::string> Remarks;
		bool bPicked = false;
	};
}

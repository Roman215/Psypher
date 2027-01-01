#pragma once

#include "Foundation/Result.h"
#include "Games/GameFiles.h"
#include "Games/GameLibrary.h"
#include "Games/PictureShelf.h"
#include "Games/PlayedGame.h"
#include "Presentation/FrameMotion.h"
#include "Presentation/FramePlan.h"
#include "Simulation/StepClock.h"
#include "Sound/SoundQueue.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>
#include <thread>

namespace Psypher
{
	class FClassicGame;
	class FGameSaves;
	class FPlayersMods;
	enum class EPadButton : uint8;
	class FPlayersPad;
	class FRefinedStageScene;

	/**
	 * A game that runs, Refined or Classic: the player's files it reads, advanced in the game's own steps as the display's frames
	 * pass, the frame the last step drew, and the sound of them all.
	 */
	class FGameRun
	{
	public:
		/** One of the two games of a release of the player's begun at its title, over the saved games, the mods and the shelf its pictures
		 * go to, which outlast it; in the language the player has chosen, or the computer's own ("de-AT"). */
		PSYPHERCORE_API static TResult<std::unique_ptr<FGameRun>> Begin(const FFoundRelease& Release, EArchiveSet Mode, FGameSaves& Saves,
			FPlayersMods& Mods, IPictureShelf& Shelf, std::string_view ComputersLanguage);
		PSYPHERCORE_API ~FGameRun();
		FGameRun(const FGameRun&) = delete;
		FGameRun& operator=(const FGameRun&) = delete;

		/** A display frame's time passes, the steps due in it each taking what the pad then holds; what went wrong, if anything
		 * did. */
		PSYPHERCORE_API std::optional<FError> Advance(double Seconds, FPlayersPad& Pad);
		/** The game stands still; its music plays on when it is heard, once for every frame of the display that passes. */
		PSYPHERCORE_API void Stand(bool bMusic);

		const IPlayedGame& Game() const { return *Played; }
		/** The one of the two that is played (the other: null). */
		const FRefinedStageScene* Refined() const { return RefinedGame; }
		const FClassicGame* Classic() const { return ClassicGame; }
		const FGameOptions& Options() const { return Played->Options(); }
		/** A button of the pad does something in the game that is played, as the player has given them; Classic has something for each. */
		PSYPHERCORE_API bool Uses(EPadButton Button) const;
		/** What is seen is told: there is nothing to play. */
		bool TellsStory() const { return Played->TellsStory(); }
		/** The language its texts are in. */
		ELanguage Language() const { return Files.Language(); }
		/** The options as they stand are kept, before the game is left. */
		void KeepOptions()
		{
			const std::scoped_lock Lock(Sounding);
			Played->KeepOptions();
		}
		/** The game saved at once; whether there is one saved so; and that one gone on with, from its title. */
		void QuickSave()
		{
			const std::scoped_lock Lock(Sounding);
			Played->QuickSave();
		}
		bool MayQuickLoad()
		{
			const std::scoped_lock Lock(Sounding);
			return Played->MayQuickLoad();
		}
		void GoToQuickSave() { Played->GoToQuickSave(); }
		/** The window whose shape may be set among the options, which outlasts the game. */
		void SetGameWindow(IGameWindow* Window) { Played->SetGameWindow(Window); }
		/** The port's versions, which outlast the game. */
		void SetGameUpdates(IGameUpdates* Updates) { Played->SetGameUpdates(Updates); }
		/** RetroAchievements', and what the player types their account in, which outlast the game (none: null). */
		void SetGameAchievements(IGameAchievements* Achievements, IGameTyping* Typing) { Played->SetGameAchievements(Achievements, Typing); }
		/** How wide the window the game is drawn in is for its height: the stage may fill it. */
		void SetWindow(float Shape) { Played->SetWindow(Shape); }
		/** What the trophies' notices are shown in from now on (none: plainly). */
		void DressNotices(std::shared_ptr<const Presentation::FNoticeDress> Dress) { Played->DressNotices(std::move(Dress)); }

		/** What is to be seen (none before the first step): what the last step drew, or on a display faster than the steps a picture on
		 * the way to it. */
		const std::shared_ptr<const Presentation::FFramePlan>& Shown() const { return Plan; }
		/** The steps' sound, for whoever plays it: kept alive by them. */
		const std::shared_ptr<FSoundQueue>& Sound() const { return Heard; }

	private:
		/** The sound kept ahead of the device: two steps of the game and what the device takes at a time. */
		static constexpr int32 SoundLead = 2048;
		/** A step's length of sound, and the most that is mixed on while the steps do not come, for as long as a moment's holding up takes: it is
		 * once less than half the lead waits. */
		static constexpr int32 StepFrames = 800, MostMixedOn = 12 * StepFrames;

		FGameRun(FGameFiles&& InFiles, std::unique_ptr<IPlayedGame> InPlayed, IPictureShelf& InShelf);

		/** A step of the game: its frame taken, and what it has come to read loaded before it. */
		std::optional<FError> Step(FPlayersPad& Pad, bool& bLoaded);
		/** What plays goes on, mixed beside whatever holds the steps up: a stage that is read, pictures on their way, a frame that is drawn. */
		void KeepSoundUp();
		bool WantsSound() const;
		/** Told by the game and its files: what sounds may be mixed on meanwhile, or no more. */
		void LetMix(bool bReads);

		FGameFiles Files;
		std::unique_ptr<IPlayedGame> Played;
		const FRefinedStageScene* RefinedGame = nullptr;
		const FClassicGame* ClassicGame = nullptr;
		IPictureShelf& Shelf;
		FKnownOpacities Opacities;
		std::shared_ptr<const Presentation::FFramePlan> Plan;
		Presentation::FFrameMotion Motion;
		Simulation::FStepClock Clock;
		/** Steps due that were put off until what the last one drew has been seen. */
		int32 Owed = 0;
		std::shared_ptr<FSoundQueue> Heard;
		/** Whoever has it may touch what sounds: the steps, but while something is read, or what mixes on beside them. */
		std::mutex Sounding;
		std::atomic<int32> Readings{0};
		bool bInStep = false;
		/** What is heard goes on by itself; and the program is over with it. */
		std::atomic<bool> bGoesOn{false}, bEnds{false};
		/** The frames mixed on since the last step, and those mixed ahead of the steps, which these leave out again. */
		int32 MixedOn = 0, MixedAhead = 0;
		/** Something was read at length since the last step. */
		bool bHasRead = false;
		std::thread KeepsUp;
	};
}

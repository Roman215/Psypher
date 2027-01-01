#pragma once

#include "Foundation/Result.h"
#include "Presentation/DisplayList.h"

#include <functional>
#include <memory>
#include <optional>
#include <span>

namespace Psypher
{
	class FGameFiles;
	class IGameAchievements;
	class IGameMods;
	class IGameTyping;
	class IGameUpdates;
	class IGameWindow;
	struct FGameOptions;
	struct FPadState;
	struct FScenePictures;

	namespace Presentation
	{
		struct FNoticeDress;
	}

	/** Where a game is left for from its title: the release's other game, its own again in another language, or nowhere, the program being
	 * over. */
	enum class ELeftFor : uint8 { Refined, Classic, Nowhere };

	/**
	 * Either game of a release as the program plays it, over saved games that outlast it: what has come to be read is read between
	 * two steps, then a step is taken by the pad as it is held. What only one of them looks to, the other leaves aside.
	 */
	class IPlayedGame
	{
	public:
		virtual ~IPlayedGame() = default;

		/** Between two steps: what has come to be read is. */
		virtual std::optional<FError> GoOn(const FGameFiles& Files) = 0;
		/** A step, and what it draws. */
		virtual Presentation::FDisplayFrame Step(const FPadState& Held) = 0;
		/** Counted up each time another place is come to. */
		virtual uint32 Entries() const = 0;
		virtual const FScenePictures& Pictures() const = 0;

		/** The last step's length of sound, left and right by turns; and what plays mixed on by as much again. */
		virtual std::span<const float> Mixed() const = 0;
		virtual std::span<const float> MixOn() = 0;
		/** Told as a longer reading begins and as it ends: within a step or the time before it, only then may what plays be mixed on from
		 * another thread. */
		std::function<void(bool)> WhileReading;
		/** A step mixes its length of sound: not where what plays has been mixed on ahead of the steps. */
		bool bMixes = true;
		/** How strongly the pad's large motor turns now, of 255. */
		virtual uint8 Shakes() const = 0;

		virtual const FGameOptions& Options() const = 0;
		/** The options as they stand are kept, though they may be being set still. */
		virtual void KeepOptions() = 0;
		/** What is seen is told, as a scene of the story is: there is nothing to play, nor to answer. */
		virtual bool TellsStory() const = 0;
		/** It has been left (none: it is played). */
		virtual std::optional<ELeftFor> LeftFor() const = 0;

		/** The game saved at once as it stands, apart from the places for saved games: the player is told how that went. */
		virtual void QuickSave() = 0;
		/** There is one saved so, to be gone back to now; where there is none the player is told. */
		virtual bool MayQuickLoad() = 0;
		/** On its title: that one is gone on with at once. */
		virtual void GoToQuickSave() = 0;

		/** How wide the window is for its height. */
		virtual void SetWindow(float) {}
		/** The window whose shape may be set among the options (none: it may not). */
		virtual void SetGameWindow(IGameWindow*) {}
		/** The player's mods, to be switched among the options on its title (none: there is no page of them). */
		virtual void SetGameMods(IGameMods*) {}
		/** The port's versions, told of on its title and among the options (none: they are not). */
		virtual void SetGameUpdates(IGameUpdates*) {}
		/** RetroAchievements', and what the player types their account in; they outlast it (none: it has no page of them, and follows none). */
		virtual void SetGameAchievements(IGameAchievements*, IGameTyping*) {}
		/** What the notices of trophies are shown in from the next on (none: plainly). */
		virtual void DressNotices(std::shared_ptr<const Presentation::FNoticeDress>) {}
	};
}

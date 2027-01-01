#pragma once

#include "Foundation/Types.h"

#include <optional>
#include <string_view>

namespace Psypher
{
	class FRefinedSound;
	struct FRefinedParameters;

	/** Refined has pieces for the ways between battles and for the last chapter; Classic one to an area all through. */
	enum class EMusicStyle : uint8 { Refined, Classic };

	/** Where the story stands as a stage is played, which its music is chosen by. */
	struct FStageMusicPlace
	{
		/** The round (by its area of the world: 1 to 8; 9 the travellers' town; 10 the Churning Rift), and the player's
		 * character and how far the story has come (0 the prologue, 1 to 7 its chapters). */
		int32 Round = 0, Character = 0, Chapter = 0;
		/** The map stage among its round's, and the number its stage's file is named with. */
		int32 Stage = 0, StageNumber = -1;
		/** The map stage's type and its battle. */
		int32 StageType = 0, StageBattle = 0;
		/** It is joined to the round's home. */
		bool bJoinsHome = false;
		/** It loops, or is a battle's; and that battle has been won. */
		bool bBattleground = false, bWon = false;
		/** The story's last chapter has come to the round, which then has a music of its own. */
		bool bLastBattle = false;
		/** In the last of the last battles: everyone has been sent to the one that is theirs. */
		bool bRightOrder = false;
	};

	/** The battle of the stage played: whether it is on, and its boss's character type (-1 none). */
	struct FStageMusicBattle
	{
		bool bOn = false;
		int32 BossType = -1;
	};

	/** A stage's music, and whether it goes on from where it was left as another stage was entered. */
	struct FStageMusicChoice
	{
		int32 Cue = -1;
		bool bContinues = false;
	};
	PSYPHERCORE_API FStageMusicChoice ChooseStageMusic(const FStageMusicPlace& Place, const FStageMusicBattle& Battle,
		EMusicStyle Style = EMusicStyle::Refined);

	/** What Refined has in the place of a music of Classic's battles: on the way once one is won, in the last chapter, another. */
	PSYPHERCORE_API int32 RefinedMusicFor(int32 Cue, bool bWon, bool bLastChapter);

	/**
	 * The music of the stages she goes through: chosen as each is entered, and begun a moment into its play; a round's own
	 * goes on from where a battle's cut into it. A battle held back until her coming brings its own as it begins. In Classic's
	 * style an area has one theme, which its battles do not cut into.
	 */
	class FStageMusic
	{
	public:
		PSYPHERCORE_API FStageMusic(FRefinedSound& Owner, const FRefinedParameters& Parameters);

		/** Whose music it is from now on; what is playing gives way to the other's at once. */
		PSYPHERCORE_API void TakeStyle(EMusicStyle Style);

		/** The stage is left for another: a music still awaited does not begin. */
		void Leave() { Countdown = 0; }
		/** The round is left for another: no music is gone on with. */
		void BeginRound()
		{
			bContinued = false;
			LeftAt = 0;
		}
		/** All music falls silent at once, as she leaves for the world. */
		PSYPHERCORE_API void Silence();
		/** A stage is entered: what is heard all through it, and its music, which another's gives way to. */
		PSYPHERCORE_API void Enter(std::string_view StageName, const FStageMusicPlace& Place, const FStageMusicBattle& Battle);
		/** A frame of its play. */
		PSYPHERCORE_API void Step(const FStageMusicBattle& Battle);
		/** The stage's battle begins, having been held back. */
		PSYPHERCORE_API void BeginBattle(const FStageMusicBattle& Battle);
		/** The battle is won. */
		PSYPHERCORE_API void Win();
		/** She sits down at a table; and the stage's own music once more. */
		PSYPHERCORE_API void Dine();
		/** The world map is up, no stage under it. */
		PSYPHERCORE_API void OverTheWorld();
		/** A book is opened for the first time. */
		PSYPHERCORE_API void OpenBook();
		/** Her shelf of books is gone to. */
		PSYPHERCORE_API void OpenShelf();
		PSYPHERCORE_API void Resume(const FStageMusicBattle& Battle);
		/** The title's picture comes up, or stands already: its music plays from here, and again a moment after each time it
		 * has played out, until it is ended. */
		PSYPHERCORE_API void BeginTitle(bool bStands);
		PSYPHERCORE_API void StepTitle();
		PSYPHERCORE_API void EndTitle();
		/** The title's music has played out once, or there is none to be heard. */
		bool TitlePlayedOut() const { return bTitlePlayedOut; }

		const FStageMusicPlace& Place() const { return Current; }

	private:
		/** What the music playing is of, where it differs by its style. */
		enum class EOccasion : uint8 { Other, Stage, Table, Shelf };

		void Play(EOccasion For, int32 Cue, uint32 StartTime = 0);

		FRefinedSound& Owner;
		EMusicStyle Style = EMusicStyle::Refined;
		EOccasion Occasion = EOccasion::Other;
		/** The battle as the stage's music was last chosen. */
		FStageMusicBattle Fought;
		int32 FadeOut = 0, StartFrames = 1;
		FStageMusicPlace Current;
		/** The frames until the music begins (0: none awaited). */
		int32 Countdown = 0;
		/** Whether the music playing is one gone on with, and where the last of those was left, in milliseconds. */
		bool bContinued = false;
		uint32 LeftAt = 0;
		/** The title's music (0: none), and the frames before it plays again. */
		int32 TitleCue = 0, TitleWaits = 0;
		bool bTitlePlayedOut = false;
	};
}

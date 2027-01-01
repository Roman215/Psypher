#pragma once

#include "Foundation/Types.h"
#include "Games/GameId.h"
#include "Input/ButtonStyle.h"
#include "Input/KeyBindings.h"
#include "Input/PadButtons.h"
#include "Simulation/RewardRates.h"

#include <bitset>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace Psypher
{
	/** How long Belial's defeat may take in the boss rush before the score's time runs against the player: the PS3 release
	 * gives a minute and a half, the PS4's two minutes. */
	enum class EBelialScoreTime : uint8 { NinetySeconds, TwoMinutes };

	/** How fast Oswald's berserk drains in a lesson: the PS3 release slows it there, the PS4's does not. */
	enum class ELessonBerserk : uint8 { Slowed, Full };

	/** What the releases have each in their own way, and the player as they choose. */
	struct FReleaseWays
	{
		EBelialScoreTime BelialTime = EBelialScoreTime::TwoMinutes;
		ELessonBerserk LessonBerserk = ELessonBerserk::Full;
		/** Cross takes and circle cancels in the menus and in what the stage takes. */
		bool bCrossTakes = true;
	};

	/** The original's slips that the port mends without changing how play goes, as their list has them. */
	enum class EPortFix : uint8
	{
		SureDrops, ElfHealing, RunningCharge, BerserkVoid, FlameRoad, HomingChains, AccessoryRise, ShotLuck, WarriorBarehand,
		SalamanderLimit, MealBlessing, MarchTime, LeftThings, RetrySparks, BalorBall, BalloonEdges, ShortLines, LateKeys,
		WinterhornSpeech, SteadyShadows, FullFlashes, OnePressLines, PhozonsToEye, RadarReturns, WholePages,
		MenuPresses, CooksCoins, TalkHints, OswaldAura, BagBoard, ArchiveSounds, DemosEnd, ChestKeyholes, RingAtEdges, Count
	};

	/** The rows of the Balance page: the mended slips that change how play goes. */
	enum class EPortBalance : uint8
	{
		UnlimitedAmmo, VelvetAirPillars, CurseLeftover, FruitTime, OdetteSummons, BeholderBeam, SorsalSwords, DrunkDash,
		OswaldFireWave, OnyxFists, LeavanthanPause, DropBonuses, Count
	};

	/** Such a row names a character or an enemy a player new to the game may not have met as one. */
	constexpr bool TellsAhead(EPortBalance Row)
	{
		return Row != EPortBalance::CurseLeftover && Row != EPortBalance::FruitTime && Row != EPortBalance::DropBonuses;
	}

	/** Which of the fixes are in: all, none, or those chosen one by one. */
	enum class EFixesPreset : uint8 { PortEnhancements, Original, Custom, Count };

	/** How far out the gauges at the sides stand on a picture wider than the original's. */
	enum class EHudArea : uint8 { Usual, Ultrawide, Screen, Count };

	/** Whose gauges or whose music there are: those of the mode that is played, or one mode's in both. */
	enum class EStyle : uint8 { OfMode, Refined, Classic, Count };
	constexpr bool IsOfClassic(EStyle Style, bool bPlaysClassic) { return Style == EStyle::OfMode ? bPlaysClassic : Style == EStyle::Classic; }

	/** The same of all of them at once, or each by itself. */
	enum class EStylePreset : uint8 { OfMode, Refined, Classic, Custom, Count };

	/** Whose notice tells of a trophy where the player's games bring the PS3's system files: that console's, or the port's. */
	enum class ETrophyStyle : uint8 { PlayStation3, Psypher, Count };

	/** What one moves with on a touched screen. */
	enum class ETouchWays : uint8 { Stick, DirectionalPad, Count };

	/** How many of an item that is spent as it is used may share a place in a bag or a box, where the original gives each its own. */
	enum class EItemStacks : uint8 { Original, Nine, NinetyNine, Count };
	int32 MostTogether(EItemStacks Stacks);

	/** The player's choices of the port's own. */
	struct FPortOptions
	{
		using FFixes = std::bitset<static_cast<std::size_t>(EPortFix::Count)>;
		using FBalance = std::bitset<static_cast<std::size_t>(EPortBalance::Count)>;

		/** The language of the texts (none chosen: the computer's own, where the player's copy has it). */
		std::optional<ELanguage> Language;
		EFixesPreset Fixes = EFixesPreset::PortEnhancements;
		/** The fixes that are in under Custom. */
		FFixes CustomFixes = FFixes().set();
		/** The Balance page's rows that are mended, each chosen by itself whatever the fixes: all as a new game has them but
		 * the sorsal's swords, whose mending is the port's own guess. */
		FBalance Balance = FBalance().set().reset(static_cast<std::size_t>(EPortBalance::SorsalSwords));
		/** Belial's time and the berserk in a lesson (none chosen: as the player's release has them). */
		std::optional<EBelialScoreTime> BelialTime;
		std::optional<ELessonBerserk> LessonBerserk;
		EItemStacks ItemStacks = EItemStacks::Original;
		/** The same in Classic's bags. */
		EItemStacks ClassicStacks = EItemStacks::Original;
		/** How much more there is of what she is given, in both games. */
		FRewardRates Rewards;
		/** A window wider than the original's picture shows more of the stage. */
		bool bWideView = true;
		EHudArea HudArea = EHudArea::Usual;
		/** A display faster than the game's steps shows what moves on its way between two of them. */
		bool bSmoothMotion = true;
		/** Where Classic's view jumps the picture glides. */
		bool bSmoothCamera = true;
		/** The art is read by the display's own pixels, crisper than the original's sampler has it. */
		bool bSharpArt = true;
		/** Cross takes and circle cancels in menus, questions and talks; it begins the talks too, and opens the doors (none chosen: as
		 * the player's release has it). */
		std::optional<bool> CrossTakes;
		bool TakesByCross(const FReleaseWays& Own) const { return CrossTakes.value_or(Own.bCrossTakes); }
		/** Whose buttons the pictures show (none chosen: those of the device that is played with). */
		std::optional<EButtonStyle> ButtonStyle;
		FKeyBindings Keys;
		FPadButtons PadButtons;
		/** While another window is in front the game stands still, and it is heard all the same: its music alone while it stands. */
		bool bPausesInBackground = true, bSoundInBackground = false;
		/** How many pictures a second there are is shown over the game. */
		bool bFrameCounter = false;
		/** The port's newest version is asked for each time the game starts. */
		bool bAsksForUpdates = true;
		/** Which of the two games was played last, whose title the next start leads to: nothing the player sets themselves. */
		bool bPlaysClassic = false;
		EStylePreset Style = EStylePreset::OfMode;
		/** Those under Custom. */
		EStyle CustomInterface = EStyle::OfMode, CustomMusic = EStyle::OfMode;
		ETrophyStyle TrophyStyle = ETrophyStyle::PlayStation3;
		/** Gwendolyn is played in her dress wherever she wears her armour. */
		bool bGwendolynsDress = false;
		/** Refined shakes the pad after Classic's pattern, which the original does not. */
		bool bVibration = false;
		/** How strongly the controls show that a touched screen is played with, of a hundred. */
		static constexpr uint8 TouchStep = 20, StrongestTouch = 100;
		uint8 TouchStrength = 80;
		ETouchWays TouchWays = ETouchWays::DirectionalPad;
		/** The names of the mods that are switched off: any other that is there is on. */
		std::vector<std::string> ModsOff;

		EStyle InterfaceStyle() const { return Style == EStylePreset::Custom ? CustomInterface : static_cast<EStyle>(Style); }
		EStyle MusicStyle() const { return Style == EStylePreset::Custom ? CustomMusic : static_cast<EStyle>(Style); }

		bool Mends(EPortFix Fix) const
		{
			return Fixes == EFixesPreset::PortEnhancements
				|| (Fixes == EFixesPreset::Custom && CustomFixes.test(static_cast<std::size_t>(Fix)));
		}
		bool Mends(EPortBalance Row) const { return Balance.test(static_cast<std::size_t>(Row)); }

		bool operator==(const FPortOptions&) const = default;
	};
}

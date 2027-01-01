#include "Simulation/GameOptions.h"

#include "Foundation/SaveArchive.h"

#include <algorithm>
#include <string>
#include <string_view>

namespace Psypher
{
	namespace
	{
		/** A file begins with its name and the version of its fields. */
		constexpr std::string_view Name = "PSYPHEROPTIONS";
		constexpr uint32 Version = 33;
		/** The first version that is still read, and those the background's choices, the styles, the vibration, the last of the
		 * fixes, the items' stacks, the interface's style, the language, the pad's buttons, the mods, the berserk in a lesson, the
		 * updates, the touched controls, their ways, the game played last, the smooth camera, the release's own button that takes,
		 * the demos' ending, Gwendolyn's dress, the chests' keyholes, the ring at the edges, the rewards' rates with
		 * the last of the balance rows, and that of the most hit points came with. */
		constexpr uint32 Oldest = 6, WithBackground = 7, WithStyles = 8, WithVibration = 9, WithSteadyShadows = 10,
			WithFullFlashes = 11, WithOnePressLines = 12, WithPhozonsToEye = 13, WithRadarReturns = 14, WithMenuPresses = 15,
			WithItemStacks = 15, WithClassicStacks = 16, WithInterfaceStyle = 17, WithLanguage = 18, WithPadButtons = 19, WithMods = 20,
			WithLessonBerserk = 21, WithUpdates = 22, WithTouch = 23, WithTouchWays = 24, WithLastMode = 25,
			WithSmoothCamera = 26, WithOwnTake = 27, WithDemosEnd = 28, WithGwendolynsDress = 29, WithChestKeyholes = 30,
			WithRingAtEdges = 31, WithRewardRates = 32, WithMostHitPoints = 33;

		void Exchange(FSaveArchive& Archive, FGameOptions& Options, uint32 Written)
		{
			constexpr uint8 None = 0, LastKind = 7, LastGauges = 3, LastZoom = 2;
			for (uint8* Volume : {&Options.Music, &Options.Effects, &Options.Voices, &Options.SceneVoices})
			{
				Archive.Within(*Volume, None, FGameOptions::Loudest);
			}
			Archive.Within(Options.Balloons, uint8{1}, FGameOptions::VoiceOnly);
			Archive.Within(Options.MixingOpensAt, None, LastKind);
			Archive.Within(Options.SmallGauges, None, LastGauges);
			Archive.Within(Options.BossZoom, None, LastZoom);
			for (bool* Choice : {&Options.bMono, &Options.bTapDropsThrough, &Options.bMapByStick, &Options.bEnglishVoices,
				&Options.bNoRadar, &Options.bNoSmallMap, &Options.bNoExperience, &Options.bNoTips, &Options.bCameraFixed})
			{
				Archive.Value(*Choice);
			}
			for (std::size_t Action = 0; Action < Options.Buttons.size(); ++Action)
			{
				Archive.Value(Options.Buttons[Action]);
				if (!MayPress(Action, Options.Buttons[Action]))
				{
					Archive.Fail();
				}
			}
			FPortOptions& Port = Options.Port;
			Archive.Within(Port.Fixes, EFixesPreset::PortEnhancements, EFixesPreset::Custom);
			if (Written < WithChestKeyholes)
			{
				// Until it, they filled four bytes.
				constexpr std::size_t Keyholes = static_cast<std::size_t>(EPortFix::ChestKeyholes);
				std::bitset<Keyholes> Before;
				Archive.Value(Before);
				Port.CustomFixes = FPortOptions::FFixes(Before.to_ullong()).set(Keyholes);
			}
			else { Archive.Value(Port.CustomFixes); }
			if (Written < WithSteadyShadows) { Port.CustomFixes.set(static_cast<std::size_t>(EPortFix::SteadyShadows)); }
			if (Written < WithFullFlashes) { Port.CustomFixes.set(static_cast<std::size_t>(EPortFix::FullFlashes)); }
			if (Written < WithOnePressLines) { Port.CustomFixes.set(static_cast<std::size_t>(EPortFix::OnePressLines)); }
			if (Written < WithPhozonsToEye) { Port.CustomFixes.set(static_cast<std::size_t>(EPortFix::PhozonsToEye)); }
			if (Written < WithRadarReturns) { Port.CustomFixes.set(static_cast<std::size_t>(EPortFix::RadarReturns)); }
			if (Written < WithMenuPresses)
			{
				Port.CustomFixes.set(static_cast<std::size_t>(EPortFix::WholePages)).set(static_cast<std::size_t>(EPortFix::MenuPresses));
			}
			if (Written < WithClassicStacks)
			{
				for (const EPortFix Fix : {EPortFix::CooksCoins, EPortFix::TalkHints, EPortFix::OswaldAura, EPortFix::BagBoard}) { Port.CustomFixes.set(static_cast<std::size_t>(Fix)); }
			}
			if (Written < WithSmoothCamera) { Port.CustomFixes.set(static_cast<std::size_t>(EPortFix::ArchiveSounds)); }
			if (Written < WithDemosEnd) { Port.CustomFixes.set(static_cast<std::size_t>(EPortFix::DemosEnd)); }
			if (Written < WithRingAtEdges) { Port.CustomFixes.set(static_cast<std::size_t>(EPortFix::RingAtEdges)); }
			Archive.Value(Port.Balance);
			if (Written < WithClassicStacks)
			{
				for (const EPortBalance Row : {EPortBalance::OnyxFists, EPortBalance::LeavanthanPause}) { Port.Balance.set(static_cast<std::size_t>(Row)); }
			}
			if (Written < WithRewardRates) { Port.Balance.set(static_cast<std::size_t>(EPortBalance::DropBonuses)); }
			Archive.Maybe(Port.BelialTime, [&Archive](EBelialScoreTime& Time)
			{
				Archive.Within(Time, EBelialScoreTime::NinetySeconds, EBelialScoreTime::TwoMinutes);
			});
			Archive.Value(Port.bWideView);
			Archive.Within(Port.HudArea, EHudArea::Usual, EHudArea::Screen);
			Archive.Value(Port.bSmoothMotion);
			Archive.Value(Port.bSharpArt);
			if (Written < WithOwnTake)
			{
				// Circle took unless cross was chosen, whatever the release.
				bool bCross = false;
				Archive.Value(bCross);
				if (bCross) { Port.CrossTakes = true; }
			}
			else
			{
				Archive.Maybe(Port.CrossTakes, [&Archive](bool& bCross) { Archive.Value(bCross); });
			}
			Archive.Maybe(Port.ButtonStyle, [&Archive](EButtonStyle& Style)
			{
				Archive.Within(Style, EButtonStyle::PlayStation, EButtonStyle::Keyboard);
			});
			for (auto& Keys : Port.Keys.Keys)
			{
				for (FKeyNumber& Key : Keys)
				{
					Archive.Value(Key);
				}
			}
			if (!Port.Keys.Fits())
			{
				Archive.Fail();
			}
			if (WithBackground <= Written)
			{
				Archive.Value(Port.bPausesInBackground);
				Archive.Value(Port.bSoundInBackground);
			}
			if (WithStyles <= Written)
			{
				if (Written < WithInterfaceStyle)
				{
					// The music alone had one, and in Refined alone.
					bool bClassicMusic = false;
					Archive.Value(bClassicMusic);
					Port.Style = bClassicMusic ? EStylePreset::Custom : EStylePreset::OfMode;
					Port.CustomMusic = bClassicMusic ? EStyle::Classic : EStyle::OfMode;
				}
				Archive.Within(Port.TrophyStyle, ETrophyStyle::PlayStation3, ETrophyStyle::Psypher);
			}
			if (WithVibration <= Written) { Archive.Value(Port.bVibration); }
			if (WithItemStacks <= Written) { Archive.Within(Port.ItemStacks, EItemStacks::Original, EItemStacks::NinetyNine); }
			if (WithClassicStacks <= Written) { Archive.Within(Port.ClassicStacks, EItemStacks::Original, EItemStacks::NinetyNine); }
			if (WithInterfaceStyle <= Written)
			{
				Archive.Within(Port.Style, EStylePreset::OfMode, EStylePreset::Custom);
				Archive.Within(Port.CustomInterface, EStyle::OfMode, EStyle::Classic);
				Archive.Within(Port.CustomMusic, EStyle::OfMode, EStyle::Classic);
			}
			if (WithLanguage <= Written)
			{
				Archive.Maybe(Port.Language, [&Archive](ELanguage& Language)
				{
					Archive.Within(Language, ELanguage::English, ELanguage::Chinese);
				});
			}
			if (WithPadButtons <= Written)
			{
				Archive.Value(Port.bFrameCounter);
				for (EPadButton& Button : Port.PadButtons.Pressed) { Archive.Within(Button, EPadButton::Up, EPadButton::R2); }
				if (!Port.PadButtons.Fits()) { Archive.Fail(); }
			}
			if (WithMods <= Written)
			{
				constexpr std::size_t MostMods = 4096, LongestName = 1024;
				Archive.List(Port.ModsOff, MostMods, [&Archive](std::string& Mod)
				{
					Archive.List(Mod, LongestName, [&Archive](char& Letter) { Archive.Value(Letter); });
				});
			}
			if (WithLessonBerserk <= Written)
			{
				Archive.Maybe(Port.LessonBerserk, [&Archive](ELessonBerserk& Drain)
				{
					Archive.Within(Drain, ELessonBerserk::Slowed, ELessonBerserk::Full);
				});
			}
			if (WithUpdates <= Written) { Archive.Value(Port.bAsksForUpdates); }
			if (WithTouch <= Written) { Archive.Within(Port.TouchStrength, FPortOptions::TouchStep, FPortOptions::StrongestTouch); }
			if (WithTouchWays <= Written) { Archive.Within(Port.TouchWays, ETouchWays::Stick, ETouchWays::DirectionalPad); }
			if (WithLastMode <= Written) { Archive.Value(Port.bPlaysClassic); }
			if (WithSmoothCamera <= Written) { Archive.Value(Port.bSmoothCamera); }
			if (WithGwendolynsDress <= Written) { Archive.Value(Port.bGwendolynsDress); }
			if (WithRewardRates <= Written)
			{
				for (std::size_t Row = 0; Row < Port.Rewards.Rates.size(); ++Row)
				{
					if (Written < WithMostHitPoints && static_cast<EReward>(Row) == EReward::MostHitPoints) { continue; }
					Archive.Within(Port.Rewards.Rates[Row], ERewardRate::Original, ERewardRate::Quadruple);
				}
			}
		}
	}

	bool MayPress(std::size_t Action, uint8 Code)
	{
		// The codes each may have, a bit a code.
		constexpr std::array<uint32, ButtonAction::Count> Allowed{0x3F, 0x3F, 0xFF, 0x5FE000, 0x1E1F00, 0xF0, 0x9FE000, 0x11FE000,
			0x2000FF, 0x2000FF, 0x2000F0};
		return Action < Allowed.size() && Code < ButtonCodes && (Allowed[Action] >> Code & 1u) != 0;
	}

	bool FGameOptions::Uses(EPadButton Button) const
	{
		constexpr uint8 L2Code = 6, R2Code = 7, WhileHeld = 13;
		const auto Asked = static_cast<EPadButton>(std::ranges::find(Port.PadButtons.Pressed, Button) - Port.PadButtons.Pressed.begin());
		if (Asked != EPadButton::L2 && Asked != EPadButton::R2)
		{
			return true;
		}
		const uint8 Code = Asked == EPadButton::L2 ? L2Code : R2Code;
		return std::ranges::any_of(Buttons, [Code](uint8 Each) { return Each == Code || Each == Code + WhileHeld; });
	}

	std::vector<uint8> FGameOptions::Write() const
	{
		FSaveArchive Archive;
		for (char Letter : Name)
		{
			Archive.Value(Letter);
		}
		uint32 Written = Version;
		Archive.Value(Written);
		FGameOptions Kept = *this;
		Exchange(Archive, Kept, Version);
		return Archive.TakeWritten();
	}

	TResult<FGameOptions> FGameOptions::Read(std::span<const uint8> Bytes)
	{
		if (Bytes.size() < Name.size()
			|| !std::equal(Name.begin(), Name.end(), Bytes.begin(), [](char Letter, uint8 Byte) { return Letter == static_cast<char>(Byte); }))
		{
			return MakeError("not the options");
		}
		FSaveArchive Archive(Bytes.subspan(Name.size()));
		uint32 Written = 0;
		Archive.Value(Written);
		if (Written < Oldest || Version < Written)
		{
			return MakeError("options of another version, " + std::to_string(Written));
		}
		FGameOptions Read;
		Exchange(Archive, Read, Written);
		if (!Archive.IsThrough())
		{
			return MakeError("options whose fields do not fit");
		}
		return Read;
	}
}

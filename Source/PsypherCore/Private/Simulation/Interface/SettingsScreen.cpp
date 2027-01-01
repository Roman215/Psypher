#include "Simulation/Interface/SettingsScreen.h"

#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/LogicalInputs.h"

#include <algorithm>
#include <span>

namespace Psypher
{
	namespace
	{
		constexpr int32 ListRows = 7;
		constexpr int32 GameTitle = 0x27E, DisplayTitle = 0x27F;

		/** What is told of the difficulty where it may not be changed: in a battle, in a lesson, once it is the hardest. */
		constexpr int32 HeldInBattle = 0x276, HeldInLesson = 0x277, HeldAtHardest = 0x278;

		using enum ESetting;
		constexpr std::array GameSettings = {Difficulty, Output, Music, Effects, Voices, SceneVoices, Balloons, MixingOpens,
			DropsThrough, MapByStick, Language, Defaults};
		constexpr std::array AtticSettings = {Output, Music, Effects, Voices, SceneVoices, Balloons, Language, Defaults};
		constexpr std::array DisplaySettings = {Radar, SmallMap, SmallGauges, Experience, Tips, CameraFixed, BossZoom, Defaults};

		/** A setting's item: its line, its first value's and how many there are (a bar's animation), and its help, of which each
		 * value may have its own. */
		struct FSettingLines
		{
			int32 Line, Count, First, Help;
			FListValue::EShown Shown = FListValue::EShown::Words;
			bool bHelpEach = false;
		};
		constexpr int32 VolumeSteps = FGameOptions::Loudest + 1;
		constexpr std::array<FSettingLines, static_cast<std::size_t>(ESetting::Count)> Lines = {{
			{0x218, 4, 0x230, 0x24E, FListValue::EShown::Words, true},
			{0x219, 2, 0x234, 0x225},
			{0x21A, VolumeSteps, 0x3A2, 0x254, FListValue::EShown::Bar},
			{0x21B, VolumeSteps, 0x3A2, 0x255, FListValue::EShown::Bar},
			{0x21C, VolumeSteps, 0x3A1, 0x256, FListValue::EShown::Bar},
			{0x21D, VolumeSteps, 0x3A1, 0x229, FListValue::EShown::Bar},
			{0x21E, 5, 0x23D, 0x257, FListValue::EShown::Balloon, true},
			{0x21F, 8, 0x242, 0x22B},
			{0x222, 2, 0x236, 0x22E},
			{0x262, 2, 0x24A, 0x269},
			{0x223, 2, 0x23B, 0x22F},
			{0x25D, 2, 0x26A, 0x264},
			{0x25E, 2, 0x26A, 0x265},
			{0x25F, 4, 0x26C, 0x266},
			{0x260, 2, 0x26A, 0x267},
			{0x261, 2, 0x26A, 0x268},
			{0x220, 2, 0x236, 0x22C},
			{0x221, 3, 0x238, 0x22D},
			{0x28C, 0, -1, 0x298, FListValue::EShown::Nothing},
		}};
		const FSettingLines& LinesOf(ESetting Setting) { return Lines[static_cast<std::size_t>(Setting)]; }

		std::span<const ESetting> SettingsOf(FSettingsScreen::EKind Kind)
		{
			switch (Kind)
			{
			case FSettingsScreen::EKind::Attic: return AtticSettings;
			case FSettingsScreen::EKind::Display: return DisplaySettings;
			default: return GameSettings;
			}
		}

		/** Both ways between the options and the items' values. */
		struct FReadOptions
		{
			template <typename T>
			void operator()(int32& Value, const T& Option) const { Value = static_cast<int32>(Option); }
		};
		struct FGiveOptions
		{
			template <typename T>
			void operator()(const int32& Value, T& Option) const { Option = static_cast<T>(Value); }
		};

		template <typename FValues, typename FOptions, typename FExchange>
		void ExchangeOption(ESetting Setting, FValues& Values, FOptions& Options, const FExchange& Exchange)
		{
			auto& Value = Values[static_cast<std::size_t>(Setting)];
			switch (Setting)
			{
			case Output: Exchange(Value, Options.bMono); break;
			case Music: Exchange(Value, Options.Music); break;
			case Effects: Exchange(Value, Options.Effects); break;
			case Voices: Exchange(Value, Options.Voices); break;
			case SceneVoices: Exchange(Value, Options.SceneVoices); break;
			case Balloons: Exchange(Value, Options.Balloons); break;
			case MixingOpens: Exchange(Value, Options.MixingOpensAt); break;
			case DropsThrough: Exchange(Value, Options.bTapDropsThrough); break;
			case MapByStick: Exchange(Value, Options.bMapByStick); break;
			case Language: Exchange(Value, Options.bEnglishVoices); break;
			case Radar: Exchange(Value, Options.bNoRadar); break;
			case SmallMap: Exchange(Value, Options.bNoSmallMap); break;
			case SmallGauges: Exchange(Value, Options.SmallGauges); break;
			case Experience: Exchange(Value, Options.bNoExperience); break;
			case Tips: Exchange(Value, Options.bNoTips); break;
			case CameraFixed: Exchange(Value, Options.bCameraFixed); break;
			case BossZoom: Exchange(Value, Options.BossZoom); break;
			default: break;
			}
		}
	}

	FSettingsScreen::FSettingsScreen(EKind InKind)
		: FListScreen(ListRows, InKind == EKind::Display ? DisplayTitle : GameTitle), Which(InKind)
	{
	}

	void FSettingsScreen::SetUp(const FScreenFrame& Frame)
	{
		const FCombatSettings& Settings = Frame.Objects.Settings;
		const std::span<const ESetting> All = SettingsOf(Which);
		Listed.assign(All.begin(), All.end());
		if (Frame.Screens.Title != nullptr)
		{
			// On the title no game is in play whose difficulty it could be.
			std::erase(Listed, Difficulty);
		}
		if (!Settings.bHasEnglishVoices) { std::erase(Listed, Language); }
		for (ESetting Setting : Listed)
		{
			ExchangeOption(Setting, Values, Settings.Options, FReadOptions{});
		}
		ValueOf(Difficulty) = static_cast<int32>(Settings.Difficulty);
		DifficultyHeld = Settings.Difficulty == EDifficulty::Hardest ? HeldAtHardest
			: Frame.Objects.Lessons.Running() != nullptr ? HeldInLesson
			: Frame.Objects.Encounter != nullptr && Frame.Objects.Encounter->State().HoldsDoors() ? HeldInBattle : -1;
		List(static_cast<int32>(Listed.size()));
	}

	int32 FSettingsScreen::LineOf(int32 Place) const { return LinesOf(Setting(Place)).Line; }

	FListValue FSettingsScreen::Value(int32 Place) const
	{
		const ESetting Of = Setting(Place);
		const FSettingLines& Told = LinesOf(Of);
		const int32 Now = ValueOf(Of) - (Of == Balloons ? 1 : 0);
		// The hardest is named where it was chosen as the game began; none can go to it.
		const int32 Choices = Of == Difficulty && DifficultyHeld != HeldAtHardest ? Told.Count - 1 : Told.Count;
		return {.Shown = Told.Shown, .Value = Now, .Count = Choices,
			.Line = Told.Shown == FListValue::EShown::Bar ? Told.First : Told.First + Now,
			.bHeld = Of == Difficulty && 0 <= DifficultyHeld};
	}

	int32 FSettingsScreen::Help() const
	{
		const FSettingLines& Told = LinesOf(Setting(Choice()));
		return Told.Help + (Told.bHelpEach ? Value(Choice()).Value : 0);
	}

	void FSettingsScreen::Take()
	{
		const FGameOptions AsNew;
		for (ESetting Setting : Listed)
		{
			ExchangeOption(Setting, Values, AsNew, FReadOptions{});
		}
	}

	void FSettingsScreen::Give(FScreenFrame& Frame) const
	{
		FCombatSettings& Settings = Frame.Objects.Settings;
		for (ESetting Setting : Listed)
		{
			ExchangeOption(Setting, Values, Settings.Options, FGiveOptions{});
			if (Setting == Difficulty)
			{
				Settings.Difficulty = static_cast<EDifficulty>(ValueOf(Difficulty));
			}
		}
	}

	void FSettingsScreen::Change(FScreenFrame& Frame, int32 By)
	{
		const FListValue Now = Value(Choice());
		if (Now.Shown == FListValue::EShown::Nothing)
		{
			return;
		}
		if (Now.bHeld)
		{
			if (Frame.Screens.Message.Closed())
			{
				Frame.Refuse(DifficultyHeld);
			}
			return;
		}
		if (Now.Value + By < 0 || Now.Count <= Now.Value + By)
		{
			return;
		}
		Frame.PlaySound(MenuSound::Cursor);
		ValueOf(Setting(Choice())) += By;
	}

	void FSettingsScreen::WhileRunning(FScreenFrame& Frame)
	{
		if (RunList(Frame))
		{
			Give(Frame);
		}
	}
}

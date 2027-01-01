#pragma once

#include "Foundation/Types.h"
#include "Games/GameId.h"
#include "Input/KeyBindings.h"
#include "Simulation/Interface/GameMods.h"
#include "Simulation/Interface/GameUpdates.h"
#include "Simulation/Interface/GameWindow.h"
#include "Simulation/PortOptions.h"
#include "Simulation/Story/SaveDate.h"

#include <string_view>

namespace Psypher
{
	/** The lines that are the port's own, which no release of the game has: numbered past all of the game's. */
	namespace PortLine
	{
		inline constexpr int32 First = 0x10000;
		enum : int32
		{
			TrophyEarned = First, Trophies, TrophiesHelp, HiddenTrophy, HiddenTrophyHelp, NotYetEarned, ForgetTrophies,
			ForgetTrophiesHelp, AsksToForget, PlatinumTrophy, GoldTrophy, SilverTrophy, BronzeTrophy,
			OfClassic, ClassicChain, ClassicDishes, ClassicLevels, ClassicLastBook, ForgetClassicTrophiesHelp, AsksToForgetClassic,
			TitleContinue, TitleOptions, TitleExit,
			FirstSavedAs,
			SavedGames = FirstSavedAs + 3, SavedGamesHelp, BackUp, BackUpHelp, BackupHelp, AsksToGoBack, BackedUp, NothingToBackUp, BackupFailed, WentBack, GoingBackFailed,
			ConsoleGames, ConsoleGamesHelp, AsksToBring, NoConsoleGames, LockedConsoleGames, KnownConsoleGames, BroughtConsoleGames,
			NoPlaceForConsoleGames, ConsoleGamesFailed, PickGames, PickGamesHelp, PackUp, PackUpHelp, PickedBackup, NoGamesPicked,
			QuickSaved, QuickSavedBattle, QuickSavedEntrance, NoQuickSaveHere, NoQuickSave, QuickSaveFailed, AutoSaveFailed,
			Mods, ModsHelp, ModHelp, NoMods, NoModsHelp, AddMod, AddModHelp, AddedModHelp, AddModsHelp, AsksToDeleteMod, NoModPicked, AddModFailed, FirstExport,
			ExportHelp = FirstExport + static_cast<int32>(EExport::Count), ExportRunsHelp, ExportDone, ExportDoneHelp, ExportFailed, ExportFailedHelp,
			Updates, UpdatesHelp, UpdateAvailable, UpdateAvailableHelp, NewestVersion, AsksNowHelp, OpensPageHelp, AsksAtStart, AsksAtStartHelp,
			FirstUpdateState,
			Achievements = FirstUpdateState + static_cast<int32>(EUpdateState::Newer), AchievementsHelp, AchievementUnlocked,
			AccountName, AccountNameHelp, AccountPassword, AccountPasswordHelp, TypingHelp,
			SignIn, SignInHelp, SigningIn, SignInFailed, SignInRefused, SignInUnanswered,
			SignedInAs, SignedInAsHelp, Unlocked, UnlockedHelp, AchievementsLoading, NoAnswer, AchievementsUnreachableHelp, NotAvailable, AchievementsUnknownHelp,
			AchievementPoints, AchievementHad, SignOut, SignOutHelp, AsksToSignOut,
			PortSettings, PortSettingsHelp, Defaults, DefaultsHelp,
			Window, WindowHelp, Language, LanguageHelp, FirstLanguage,
			GameFiles = FirstLanguage + LanguageCount, GameFilesHelp, SaveLog, SaveLogHelp, Display, DisplayHelp, WindowMode, WindowModeHelp, FirstWindowMode,
			WindowSize = FirstWindowMode + static_cast<int32>(EWindowMode::Count), WindowSizeHelp, PictureSizeHelp,
			VerticalSync, VerticalSyncHelp, FrameLimit, FrameLimitHelp, FrameCounter, FrameCounterHelp, GraphicsApi, GraphicsApiHelp, FirstGraphicsApi,
			PausesInBackground = FirstGraphicsApi + static_cast<int32>(EGraphicsApi::Count), PausesInBackgroundHelp, SoundInBackground, SoundInBackgroundHelp,
			Controls, ControlsHelp, TakesBy, TakesByHelp, CircleTakes, CrossTakes, ButtonStyle, ButtonStyleHelp, AnyStyle, FirstStyle,
			Keyboard = FirstStyle + static_cast<int32>(EButtonStyle::Count), KeyboardHelp, KeysHelp, StrikeKey, StrikeKeyHelp,
			PadButtons, PadButtonsHelp, PadButtonHelp, StrikeButton, StrikeButtonHelp, TouchStrength, TouchStrengthHelp, TouchWays, TouchWaysHelp, FirstTouchWays,
			FirstControl = FirstTouchWays + static_cast<int32>(ETouchWays::Count),
			Enhancements = FirstControl + static_cast<int32>(PadControl::Count), EnhancementsHelp, Balance, BalanceHelp, Characters, CharactersHelp, AsksToTellAhead,
			Off, On, WideView, WideViewHelp, HudArea, HudAreaHelp, UsualHud, UltrawideHud, ScreenHud, SmoothMotion, SmoothMotionHelp, SmoothCamera, SmoothCameraHelp,
			SharpArt, SharpArtHelp, Style, StyleHelp, FirstStylePreset,
			InterfaceStyle = FirstStylePreset + static_cast<int32>(EStylePreset::Count), InterfaceStyleHelp, MusicStyle, MusicStyleHelp,
			Outfit, OutfitHelp, InArmour, InDress,
			TrophyStyle, TrophyStyleHelp, FirstTrophyStyle,
			Vibration = FirstTrophyStyle + static_cast<int32>(ETrophyStyle::Count), VibrationHelp,
			BelialTime, BelialTimeHelp, NinetySeconds, TwoMinutes, LessonBerserk, LessonBerserkHelp, SlowedDrain, FullDrain,
			FirstReward, FirstRewardRate = FirstReward + 2 * static_cast<int32>(EReward::Count),
			ItemStacks = FirstRewardRate + static_cast<int32>(ERewardRate::Count), ItemStacksHelp, ClassicStacks, ClassicStacksHelp, FirstItemStacks,
			Fixes = FirstItemStacks + static_cast<int32>(EItemStacks::Count), PortEnhancements, AsTheOriginal, Custom, AllFixesHelp, NoFixesHelp, CustomFixesHelp, FixList, Original, Fixed, FirstFix,
			FirstBalance = FirstFix + 2 * static_cast<int32>(EPortFix::Count),
			End = FirstBalance + 2 * static_cast<int32>(EPortBalance::Count)
		};
		/** A fix's name and its help, and those of a row of the Balance page and of a reward's. */
		constexpr int32 NameOf(EPortFix Fix) { return FirstFix + 2 * static_cast<int32>(Fix); }
		constexpr int32 HelpOf(EPortFix Fix) { return NameOf(Fix) + 1; }
		constexpr int32 NameOf(EPortBalance Row) { return FirstBalance + 2 * static_cast<int32>(Row); }
		constexpr int32 HelpOf(EPortBalance Row) { return NameOf(Row) + 1; }
		constexpr int32 NameOf(EReward Of) { return FirstReward + 2 * static_cast<int32>(Of); }
		constexpr int32 HelpOf(EReward Of) { return NameOf(Of) + 1; }
	}

	/** The lines that show a control's keys, its first alone or both. */
	namespace KeyLine
	{
		inline constexpr int32 First = 0x30000;
		constexpr int32 Of(std::size_t Control, bool bBoth) { return First + static_cast<int32>(Control) * 2 + (bBoth ? 1 : 0); }
		inline constexpr int32 End = First + static_cast<int32>(PadControl::Count) * 2;
	}

	/** The lines that show the pad's button for each one the game asks for. */
	namespace ButtonLine
	{
		inline constexpr int32 First = 0x38000;
		constexpr int32 Of(EPadButton Asked) { return First + static_cast<int32>(Asked); }
		inline constexpr int32 End = First + static_cast<int32>(EPadButton::Count);
	}

	/** The lines that are words given while the game runs, a mod's name or how far something is: each is there from then on. */
	namespace GivenLine
	{
		inline constexpr int32 First = 0x3FFE0000, Most = 0xFFFF;
		PSYPHERCORE_API int32 Of(std::string_view Words);
	}

	/** The lines that are a number alone. */
	namespace NumberLine
	{
		inline constexpr int32 First = 0x3FFF0000, Most = 0xFFFF;
		constexpr int32 Of(int32 Number) { return First + Number; }
	}

	/** The lines that are a size of the window's. */
	namespace SizeLine
	{
		inline constexpr int32 First = 0x40000000, Most = 0x3FFF;
		constexpr int32 Of(const FWindowSize& Size) { return First + (Size.Width & Most) * (Most + 1) + (Size.Height & Most); }
		constexpr FWindowSize SizeOf(int32 Line) { return {(Line - First) / (Most + 1), (Line - First) % (Most + 1)}; }
	}

	/** The lines that are a date, to the minute. */
	namespace DateLine
	{
		inline constexpr int32 First = 0x50000000, FirstYear = 2000, Years = 128;
		constexpr int32 Of(const FSaveDate& Date)
		{
			return First + ((((Date.Year - FirstYear) % Years * 13 + Date.Month) * 32 + Date.Day) * 24 + Date.Hour) * 60 + Date.Minute;
		}
		constexpr FSaveDate DateOf(int32 Line)
		{
			const int32 Minutes = Line - First, Hours = Minutes / 60, Days = Hours / 24, Months = Days / 32;
			return {FirstYear + Months / 13, Months % 13, Days % 32, Hours % 24, Minutes % 60, 0};
		}
	}

	/** The lines of the trophies' list, made anew as they are earned: its title's, then three to a trophy. */
	namespace TrophyLine
	{
		inline constexpr int32 First = 0x20000, Title = First, EachHas = 3;
		constexpr int32 NameOf(int32 Trophy) { return Title + 1 + Trophy * EachHas; }
		constexpr int32 DetailOf(int32 Trophy) { return NameOf(Trophy) + 1; }
		constexpr int32 EarnedOf(int32 Trophy) { return NameOf(Trophy) + 2; }
	}

	/** One of them in a language. */
	PSYPHERCORE_API std::string_view PortLineIn(ELanguage Language, int32 Line);
}

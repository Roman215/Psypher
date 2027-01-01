#include "Formats/MessageSheet.h"
#include "Formats/ZipArchive.h"
#include "Foundation/WholeFiles.h"
#include "Games/ConsoleSaves.h"
#include "Games/RefinedSpriteResource.h"
#include "Games/UpdateCheck.h"
#include "Simulation/Enemies/Brigand.h"
#include "Simulation/Enemies/ElfCaster.h"
#include "Simulation/Enemies/Mage.h"
#include "Simulation/Enemies/Salamander.h"
#include "Simulation/Enemies/WizardEye.h"
#include "Simulation/Interface/PauseMenu.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Support/InterfaceTexts.h"
#include "Support/TestWeb.h"
#include "Support/TitleWalk.h"
#include "Text/PortLines.h"

#include <algorithm>
#include <numeric>
#include <tuple>
#include <utility>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using enum ELogicalInput;

	/** The options' items. */
	constexpr int32 SettingsItem = 0, ButtonsItem = 1, DisplayItem = 2, ManualItem = 3, WindowItem = 4, ControlsItem = 5, EnhancementsItem = 6, BalanceItem = 7,
		TrophiesItem = 8, SavedGamesItem = 9, ModsItem = 10;

	/** A press, and the frames a list needs to see the next. */
	void Press(FRoundWalk& Walk, ELogicalInput Input, int32 Times = 1)
	{
		for (int32 Each = 0; Each < Times; ++Each)
		{
			Walk.Run(1, {Input});
			Walk.Run(3);
		}
	}

	/** The dialogs of a device whose folders nobody can reach: what a test answers is what the player has chosen in them. */
	struct FTestFiles final : IDeviceFiles
	{
		void PickGames() override { ++Games; }
		void Pick() override { ++Picks; }
		std::optional<std::vector<FGivenFile>> TakePicked() override { return std::exchange(Chosen, std::nullopt); }
		void Put(const std::string& InName, std::vector<uint8> Bytes) override
		{
			Name = InName;
			Given = std::move(Bytes);
		}
		void PutLog() override { ++Logs; }
		std::optional<EPutFile> TakePut() override { return std::exchange(Came, std::nullopt); }

		int32 Games = 0, Picks = 0, Logs = 0;
		std::optional<std::vector<FGivenFile>> Chosen;
		std::string Name;
		std::vector<uint8> Given;
		std::optional<EPutFile> Came;
	};

	/** A window that takes any shape at once, on a display of 2560 x 1440 of which a bar takes some, and which has a size of the player's own. */
	struct FTestWindow final : IGameWindow
	{
		FWindowShape Stands{EWindowMode::FullScreen, {2560, 1440}};

		FWindowShape Shape() const override { return Stands; }
		int32 Displays() const override { return Others + 1; }
		/** Beside the first there is only a small one. */
		std::vector<FWindowSize> Sizes(EWindowMode Mode, int32 Display) const override
		{
			const FWindowSize Whole = DisplayOf(Display);
			return Mode == EWindowMode::FullScreen ? std::vector{Whole} : WindowSizes(Whole, {{2560, 1400}});
		}
		FWindowSize Free(int32 Display) const override { return {DisplayOf(Display).Width, DisplayOf(Display).Height - 40}; }
		FWindowSize DisplayOf(int32 Display) const { return Display == 0 ? Main : FWindowSize{1280, 800}; }
		void Take(const FWindowShape& Shape) override { Stands = Shape; }
		FWindowPace Pace() const override { return Runs; }
		void Take(const FWindowPace& Pace) override { Runs = Pace; }

		FWindowPace PaceAsNew() const override { return AsNew; }
		bool Enlarges() const override { return bEnlarges; }
		bool HasFrame() const override { return bHasFrame; }
		bool IsTouched() const override { return !bHasFrame; }
		IDeviceFiles* Files() override { return bHasFrame ? nullptr : &Dialogs; }
		std::optional<EGraphicsApi> Graphics() const override { return DrawnBy; }
		void DrawBy(EGraphicsApi Api) override { DrawnBy = Api; }

		FTestFiles Dialogs;
		FWindowSize Main{2560, 1440};
		int32 Others = 0;
		FWindowPace Runs, AsNew;
		std::optional<EGraphicsApi> DrawnBy;
		bool bEnlarges = false, bHasFrame = true;
	};

	/** The options over the title. */
	FRoundWalk AtOptions(const FFoundRelease& Found, FGameSaves& Saves)
	{
		FRoundWalk Walk = AtTitle(Found, Saves);
		ToMenu(Walk);
		Take(Walk, ETitleItem::Options);
		REQUIRE(Walk.Until([&] { return Walk.Screens().OptionsMenu.Running(); }, 200));
		return Walk;
	}

	/** One of their items taken, what it opens up. */
	void TakeOption(FRoundWalk& Walk, int32 Item)
	{
		const FSimpleMenu& Menu = Walk.Screens().OptionsMenu;
		REQUIRE(Item < Menu.Rows());
		while (Menu.Choice() != Item)
		{
			Press(Walk, MenuDown);
		}
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&]
		{
			const FStageScreens& Screens = Walk.Screens();
			return (Screens.OptionsList() != nullptr && Screens.OptionsList()->Running())
				|| (Screens.Manual != nullptr && Screens.Manual->Running());
		}, 120));
		CHECK(Menu.Hidden());
		Walk.Run(2);
	}

	/** What was opened left again: the options' menu runs. */
	bool ComesBack(FRoundWalk& Walk)
	{
		return Walk.Until([&] { return !Walk.Screens().OptionsUp() && Walk.Screens().OptionsMenu.Running(); }, 120);
	}

	const FGameOptions& Options(const FRoundWalk& Walk) { return Walk.Scene->PlayedRound().Options; }

	std::vector<ESetting> Listed(const FSettingsScreen& Screen)
	{
		std::vector<ESetting> Out;
		for (int32 Place = 0; Place < Screen.ItemCount(); ++Place)
		{
			Out.push_back(Screen.Setting(Place));
		}
		return Out;
	}
}

TEST_CASE("The options are kept beside the saved games; what cannot be read of them is as a new game has it", "[Games][Options]")
{
	const FSavesFolder Folder("OptionsKept");
	FGameOptions Wanted;
	Wanted.Music = 3;
	Wanted.Balloons = FGameOptions::VoiceOnly;
	Wanted.bMapByStick = false;
	Wanted.SmallGauges = 2;
	Wanted.Buttons[ButtonAction::Jump] = 2;
	Wanted.Buttons[ButtonAction::Attack] = 1;
	Wanted.Port.Fixes = EFixesPreset::Custom;
	Wanted.Port.CustomFixes.reset(3).reset(18);
	Wanted.Port.Balance.reset(8);
	Wanted.Port.BelialTime = EBelialScoreTime::NinetySeconds;
	Wanted.Port.LessonBerserk = ELessonBerserk::Slowed;
	Wanted.Port.bWideView = false;
	Wanted.Port.HudArea = EHudArea::Ultrawide;
	Wanted.Port.bSmoothMotion = false;
	Wanted.Port.bSharpArt = false;
	Wanted.Port.CrossTakes = false;
	Wanted.Port.ButtonStyle = EButtonStyle::Nintendo;
	Wanted.Port.Keys.Give(PadControl::Of(EPadButton::Square), KeyNamed("LeftMouseButton"));
	Wanted.Port.bPausesInBackground = false;
	Wanted.Port.bSoundInBackground = true;
	Wanted.Port.Style = EStylePreset::Custom;
	Wanted.Port.CustomMusic = EStyle::Classic;
	Wanted.Port.TrophyStyle = ETrophyStyle::Psypher;
	Wanted.Port.bVibration = true;
	Wanted.Port.ItemStacks = EItemStacks::NinetyNine;
	Wanted.Port.ClassicStacks = EItemStacks::Nine;
	Wanted.Port.Language = ELanguage::Italian;
	Wanted.Port.bFrameCounter = true;
	Wanted.Port.PadButtons.Give(EPadButton::R1, EPadButton::Square);
	Wanted.Port.ModsOff = {"One", "Two"};
	Wanted.Port.bAsksForUpdates = false;
	Wanted.Port.TouchStrength = 40;
	Wanted.Port.TouchWays = ETouchWays::Stick;
	Wanted.Port.bPlaysClassic = true;
	Wanted.Port.bSmoothCamera = false;
	Wanted.Port.bGwendolynsDress = true;
	Wanted.Port.Rewards.Rates = {ERewardRate::Double, ERewardRate::Quadruple, ERewardRate::OneAndAHalf, ERewardRate::Triple, ERewardRate::Quadruple, ERewardRate::Double};
	{
		FGameSaves Saves(Folder.Path);
		CHECK(Saves.Options() == FGameOptions());
		REQUIRE_FALSE(Saves.KeepOptions(Wanted));
		CHECK(Saves.Options() == Wanted);
	}
	const FGameSaves Again(Folder.Path);
	CHECK(Again.Options() == Wanted);
	CHECK(Again.Last() == -1);

	std::vector<uint8> Bytes = Wanted.Write();
	REQUIRE(FGameOptions::Read(Bytes));
	for (std::size_t Cut : {std::size_t{0}, Bytes.size() / 2, Bytes.size() - 1})
	{
		CHECK_FALSE(FGameOptions::Read(std::span(Bytes).first(Cut)));
	}
	// Those of the versions before know nothing of the rewards' rates; before those, of the ring at the edges; before those, of the chests' keyholes; before those, of the dress; before those, of the demos' ending; before those, they have circle take unless cross was chosen, which is the release's own now; before those, they know nothing of the smooth camera; before those, of the ways of touched controls; before those, of the controls; before those, of updates; before those, of the berserk in a lesson; before those they name no mods; before those they have no buttons of the pad at their end, nor a frame counter; no language before those, nor a style but the music's, which stood before the trophies'; and know nothing of Classic's stacks at their end, nor before those of the items' stacks nor of the last fixes, nor before those of the vibration, the styles before it
	// and the background's choices: they are as a new game has them.
	constexpr std::size_t AtVersion = std::string_view("PSYPHEROPTIONS").size();
	REQUIRE(Bytes[AtVersion] == 33);
	FGameOptions WithoutThem = Wanted;
	constexpr std::size_t NoRates = static_cast<std::size_t>(EReward::Count);
	WithoutThem.Port.Rewards.Set(EReward::MostHitPoints, ERewardRate::Original);
	std::vector<uint8> Unfed = Wanted.Write();
	Unfed.erase(Unfed.end() - static_cast<std::ptrdiff_t>(NoRates - static_cast<std::size_t>(EReward::MostHitPoints)));
	Unfed[AtVersion] = 32;
	const auto WithoutFood = FGameOptions::Read(Unfed);
	REQUIRE(WithoutFood);
	CHECK(*WithoutFood == WithoutThem);
	WithoutThem.Port.Rewards = {};
	constexpr std::size_t DropBonuses = static_cast<std::size_t>(EPortBalance::DropBonuses);
	WithoutThem.Port.Balance.reset(DropBonuses);
	std::vector<uint8> Unrated = WithoutThem.Write();
	Unrated.resize(Unrated.size() - NoRates);
	Unrated[AtVersion] = 31;
	const auto WithoutRates = FGameOptions::Read(Unrated);
	REQUIRE(WithoutRates);
	WithoutThem.Port.Balance.set(DropBonuses);
	CHECK(*WithoutRates == WithoutThem);
	constexpr std::size_t Edges = static_cast<std::size_t>(EPortFix::RingAtEdges);
	WithoutThem.Port.CustomFixes.reset(Edges);
	std::vector<uint8> CutOff = WithoutThem.Write();
	CutOff.resize(CutOff.size() - NoRates);
	CutOff[AtVersion] = 30;
	const auto WithoutEdges = FGameOptions::Read(CutOff);
	REQUIRE(WithoutEdges);
	WithoutThem.Port.CustomFixes.set(Edges);
	CHECK(*WithoutEdges == WithoutThem);
	constexpr std::size_t Keyholes = static_cast<std::size_t>(EPortFix::ChestKeyholes);
	WithoutThem.Port.CustomFixes.flip(Keyholes);
	const auto AtFifth = std::ranges::mismatch(WithoutThem.Write(), Bytes).in2 - Bytes.begin();
	WithoutThem.Port.CustomFixes.set(Keyholes);
	constexpr std::size_t NoDress = 1;
	const auto Before = [AtFifth](const FGameOptions& Options, std::size_t Without)
	{
		std::vector<uint8> Older = Options.Write();
		Older.resize(Older.size() - Without - NoRates);
		// The fixes filled four bytes.
		Older.erase(Older.begin() + AtFifth);
		return Older;
	};
	std::vector<uint8> Speaking = Before(WithoutThem, 0);
	Speaking[AtVersion] = 29;
	const auto WithoutKeyholes = FGameOptions::Read(Speaking);
	REQUIRE(WithoutKeyholes);
	CHECK(*WithoutKeyholes == WithoutThem);
	WithoutThem.Port.bGwendolynsDress = false;
	std::vector<uint8> Armoured = Before(WithoutThem, NoDress);
	Armoured[AtVersion] = 28;
	const auto WithoutDress = FGameOptions::Read(Armoured);
	REQUIRE(WithoutDress);
	CHECK(*WithoutDress == WithoutThem);
	constexpr std::size_t Demos = static_cast<std::size_t>(EPortFix::DemosEnd);
	WithoutThem.Port.CustomFixes.reset(Demos);
	std::vector<uint8> Asking = Before(WithoutThem, NoDress);
	Asking[AtVersion] = 27;
	const auto WithoutDemos = FGameOptions::Read(Asking);
	REQUIRE(WithoutDemos);
	WithoutThem.Port.CustomFixes.set(Demos);
	CHECK(*WithoutDemos == WithoutThem);
	const std::vector<uint8> Chosen = Before(WithoutThem, NoDress);
	WithoutThem.Port.CrossTakes.reset();
	std::vector<uint8> Circle = Before(WithoutThem, NoDress);
	const auto AtTake = std::ranges::mismatch(Circle, Chosen).in1;
	Circle[AtVersion] = 26;
	const auto WithCircle = FGameOptions::Read(Circle);
	REQUIRE(WithCircle);
	CHECK(*WithCircle == WithoutThem);
	*AtTake = 1;
	const auto WithCross = FGameOptions::Read(Circle);
	REQUIRE(WithCross);
	CHECK(WithCross->Port.CrossTakes == true);
	WithoutThem.Port.bSmoothCamera = true;
	constexpr std::size_t NoSmooth = 1 + NoDress, Sounds = static_cast<std::size_t>(EPortFix::ArchiveSounds);
	WithoutThem.Port.CustomFixes.reset(Sounds);
	std::vector<uint8> Silent = Before(WithoutThem, NoSmooth);
	Silent[AtVersion] = 25;
	const auto WithoutSmooth = FGameOptions::Read(Silent);
	REQUIRE(WithoutSmooth);
	WithoutThem.Port.CustomFixes.set(Sounds);
	CHECK(*WithoutSmooth == WithoutThem);
	WithoutThem.Port.bPlaysClassic = false;
	constexpr std::size_t NoLast = 1 + NoSmooth, NoWays = 1 + NoLast, NoTouch = 1 + NoWays, NoUpdates = 1 + NoTouch, NoBerserk = 1 + NoUpdates, NoMods = 4 + NoBerserk;
	std::vector<uint8> Older = Before(WithoutThem, NoLast);
	Older[AtVersion] = 24;
	const auto WithoutLast = FGameOptions::Read(Older);
	REQUIRE(WithoutLast);
	CHECK(*WithoutLast == WithoutThem);
	WithoutThem.Port.TouchWays = FPortOptions().TouchWays;
	Older = Before(WithoutThem, NoWays);
	Older[AtVersion] = 23;
	const auto WithoutWays = FGameOptions::Read(Older);
	REQUIRE(WithoutWays);
	CHECK(*WithoutWays == WithoutThem);
	WithoutThem.Port.TouchStrength = FPortOptions().TouchStrength;
	Older = Before(WithoutThem, NoTouch);
	Older[AtVersion] = 22;
	const auto WithoutTouch = FGameOptions::Read(Older);
	REQUIRE(WithoutTouch);
	CHECK(*WithoutTouch == WithoutThem);
	WithoutThem.Port.bAsksForUpdates = true;
	Older = Before(WithoutThem, NoUpdates);
	Older[AtVersion] = 21;
	const auto WithoutUpdates = FGameOptions::Read(Older);
	REQUIRE(WithoutUpdates);
	CHECK(*WithoutUpdates == WithoutThem);
	WithoutThem.Port.LessonBerserk.reset();
	Older = Before(WithoutThem, NoBerserk);
	Older[AtVersion] = 20;
	const auto WithoutBerserk = FGameOptions::Read(Older);
	REQUIRE(WithoutBerserk);
	CHECK(*WithoutBerserk == WithoutThem);
	constexpr std::size_t Steady = static_cast<std::size_t>(EPortFix::SteadyShadows), Flashes = static_cast<std::size_t>(EPortFix::FullFlashes),
		OnePress = static_cast<std::size_t>(EPortFix::OnePressLines), ToEye = static_cast<std::size_t>(EPortFix::PhozonsToEye),
		Radar = static_cast<std::size_t>(EPortFix::RadarReturns), Pages = static_cast<std::size_t>(EPortFix::WholePages),
		Presses = static_cast<std::size_t>(EPortFix::MenuPresses);
	constexpr std::array NewestFixes{EPortFix::CooksCoins, EPortFix::TalkHints, EPortFix::OswaldAura, EPortFix::BagBoard};
	constexpr std::array NewestRows{EPortBalance::OnyxFists, EPortBalance::LeavanthanPause};
	WithoutThem.Port.CustomFixes.reset(Steady).reset(Flashes).reset(OnePress).reset(ToEye).reset(Radar).reset(Pages).reset(Presses);
	for (const EPortFix Fix : NewestFixes) { WithoutThem.Port.CustomFixes.reset(static_cast<std::size_t>(Fix)); }
	for (const EPortBalance Row : NewestRows) { WithoutThem.Port.Balance.reset(static_cast<std::size_t>(Row)); }
	WithoutThem.Port.ModsOff.clear();
	Older = Before(WithoutThem, NoMods);
	Older[AtVersion] = 19;
	const auto WithoutMods = FGameOptions::Read(Older);
	REQUIRE(WithoutMods);
	CHECK(*WithoutMods == WithoutThem);
	WithoutThem.Port.bFrameCounter = false;
	WithoutThem.Port.PadButtons = {};
	Older = Before(WithoutThem, NoMods + 1 + FPadButtons::Count);
	Older[AtVersion] = 18;
	const auto WithoutButtons = FGameOptions::Read(Older);
	REQUIRE(WithoutButtons);
	CHECK(*WithoutButtons == WithoutThem);
	WithoutThem.Port.Language.reset();
	Older.resize(Older.size() - 2);
	Older[AtVersion] = 17;
	const auto WithoutLanguage = FGameOptions::Read(Older);
	REQUIRE(WithoutLanguage);
	CHECK(*WithoutLanguage == WithoutThem);
	constexpr std::size_t Styles = 3, FromTrophyStyle = 4;
	Older.resize(Older.size() - Styles);
	for (const uint8 Music : {uint8{0}, uint8{1}})
	{
		std::vector<uint8> WithMusic = Older;
		WithMusic.insert(WithMusic.end() - FromTrophyStyle, Music);
		WithMusic[AtVersion] = 16;
		const auto ReadBefore = FGameOptions::Read(WithMusic);
		REQUIRE(ReadBefore);
		CHECK(ReadBefore->Port.MusicStyle() == (Music != 0 ? EStyle::Classic : EStyle::OfMode));
		CHECK(ReadBefore->Port.InterfaceStyle() == EStyle::OfMode);
		CHECK(ReadBefore->Port.ClassicStacks == Wanted.Port.ClassicStacks);
	}
	Older.insert(Older.end() - FromTrophyStyle, uint8{1});
	for (const EPortFix Fix : NewestFixes) { WithoutThem.Port.CustomFixes.set(static_cast<std::size_t>(Fix)); }
	for (const EPortBalance Row : NewestRows) { WithoutThem.Port.Balance.set(static_cast<std::size_t>(Row)); }
	Older.resize(Older.size() - 1);
	WithoutThem.Port.ClassicStacks = EItemStacks::Original;
	for (const uint8 Version : {uint8{15}, uint8{14}, uint8{13}, uint8{12}, uint8{11}, uint8{10}, uint8{9}, uint8{8}, uint8{7}, uint8{6}})
	{
		if (Version == 14)
		{
			Older.resize(Older.size() - 1);
			WithoutThem.Port.CustomFixes.set(Pages).set(Presses);
			WithoutThem.Port.ItemStacks = EItemStacks::Original;
		}
		if (Version == 13) { WithoutThem.Port.CustomFixes.set(Radar); }
		if (Version == 12) { WithoutThem.Port.CustomFixes.set(ToEye); }
		if (Version == 11) { WithoutThem.Port.CustomFixes.set(OnePress); }
		if (Version == 10) { WithoutThem.Port.CustomFixes.set(Flashes); }
		if (Version == 9) { WithoutThem.Port.CustomFixes.set(Steady); }
		if (Version == 8)
		{
			Older.resize(Older.size() - 1);
			WithoutThem.Port.bVibration = false;
		}
		if (Version == 7)
		{
			Older.resize(Older.size() - 2);
			WithoutThem.Port.Style = EStylePreset::OfMode;
			WithoutThem.Port.CustomMusic = EStyle::OfMode;
			WithoutThem.Port.TrophyStyle = ETrophyStyle::PlayStation3;
		}
		if (Version == 6)
		{
			Older.resize(Older.size() - 2);
			WithoutThem.Port.bPausesInBackground = true;
			WithoutThem.Port.bSoundInBackground = false;
		}
		Older[AtVersion] = Version;
		const auto ReadOlder = FGameOptions::Read(Older);
		REQUIRE(ReadOlder);
		CHECK(*ReadOlder == WithoutThem);
	}
	for (const uint8 Version : {uint8{5}, uint8{25}})
	{
		Older[AtVersion] = Version;
		CHECK_FALSE(FGameOptions::Read(Older));
	}
	// A byte turned over is refused, or, where it holds eight choices or a letter, read as exactly what it says.
	int32 Choices = 0;
	for (std::size_t Byte = 0; Byte < Bytes.size(); ++Byte)
	{
		std::vector<uint8> Broken = Bytes;
		Broken[Byte] ^= 0xFF;
		const auto Read = FGameOptions::Read(Broken);
		CHECK((!Read || Read->Write() == Broken));
		Choices += Read ? 1 : 0;
	}
	CHECK(Choices == 5 + 6);
	Bytes.pop_back();
	REQUIRE_FALSE(ReplaceWholeFile(Folder.Path / "Options.dat", Bytes));
	CHECK(FGameSaves(Folder.Path).Options() == FGameOptions());
}

TEST_CASE("L2 and R2 are used where the player has given something to them", "[Options]")
{
	using enum EPadButton;
	FGameOptions Given;
	CHECK((Given.Uses(L1) && Given.Uses(Square) && Given.Uses(L3)));
	CHECK((!Given.Uses(L2) && !Given.Uses(R2)));
	// The item ring on L2, the guard on R2 held.
	constexpr uint8 LeftTrigger = 6, RightTriggerHeld = 20;
	Given.Buttons[ButtonAction::ItemRing] = LeftTrigger;
	Given.Buttons[ButtonAction::Guard] = RightTriggerHeld;
	CHECK((MayPress(ButtonAction::ItemRing, LeftTrigger) && MayPress(ButtonAction::Guard, RightTriggerHeld)));
	CHECK((Given.Uses(L2) && Given.Uses(R2)));
	// The pad's own L2 does what circle does, and circle what it does.
	Given = {};
	Given.Port.PadButtons.Give(Circle, L2);
	CHECK((Given.Uses(L2) && !Given.Uses(Circle) && !Given.Uses(R2)));
	Given.Buttons[ButtonAction::ItemRing] = LeftTrigger;
	CHECK(Given.Uses(Circle));
}

TEST_CASE("Buttons clash where a press would mean two things", "[Interface][Options]")
{
	namespace Act = ButtonAction;
	std::array<std::size_t, Act::Count> All{};
	std::iota(All.begin(), All.end(), std::size_t{0});
	const auto Clash = [&All](std::initializer_list<std::pair<std::size_t, uint8>> Changes, std::size_t Of)
	{
		FButtonCodes Codes = DefaultButtons;
		for (const auto& [Action, Code] : Changes)
		{
			CHECK(MayPress(Action, Code));
			Codes[Action] = Code;
		}
		return FButtonsScreen::Clash(Codes, All, Of);
	};
	for (std::size_t Action = 0; Action < Act::Count; ++Action)
	{
		CHECK(MayPress(Action, DefaultButtons[Action]));
		CHECK_FALSE(Clash({}, Action));
	}
	// The attack's button given to another, told of at it as the guard's, held; a button held clashes with some and not with others.
	constexpr uint8 Square = 2, CrossHeld = 14, SquareHeld = 15, R1 = 5, R1Held = 18;
	CHECK(Clash({{Act::Jump, Square}}, Act::Jump) == 5);
	CHECK(Clash({{Act::Jump, Square}}, Act::Attack) == 6);
	CHECK(Clash({{Act::Guard, CrossHeld}}, Act::Guard) == 0);
	CHECK(Clash({{Act::Guard, CrossHeld}}, Act::Jump) == 0);
	CHECK(Clash({{Act::Absorb, CrossHeld}}, Act::Jump) == 1);
	CHECK(Clash({{Act::Release, CrossHeld}}, Act::Release) == 2);
	CHECK(Clash({{Act::Attack, R1}, {Act::Guard, SquareHeld}, {Act::Evade, 4}, {Act::SkillMenu, 6}}, Act::Attack) == 3);
	CHECK(Clash({{Act::Release, SquareHeld}, {Act::Guard, 19}}, Act::Attack) == 4);
	CHECK_FALSE(Clash({{Act::Guard, 19}, {Act::Evade, 4}, {Act::SkillMenu, 6}}, Act::Evade));
	CHECK(Clash({{Act::Release, R1Held}}, Act::Absorb) == 6);
}

TEST_CASE("The options over the title: a setting is the game's at once and kept as its list closes", "[Games][GameData][Title][Options]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America})
	{
		PSYPHER_REQUIRE_RELEASE(Found, Id);
		const FSavesFolder Folder("OptionsTitle");
		FGameSaves Saves(Folder.Path);
		FRoundWalk Walk = AtOptions(Found, Saves);
		CHECK(Walk.Screens().OptionsMenu.ItemsShown() == 10);
		TakeOption(Walk, SettingsItem);
		const FSettingsScreen& Screen = *Walk.Screens().Settings;
		// No game is in play whose difficulty it would be.
		using enum ESetting;
		CHECK(Listed(Screen) == std::vector{Output, Music, Effects, Voices, SceneVoices, Balloons, MixingOpens, DropsThrough,
			MapByStick, Language, Defaults});
		CHECK(Screen.ItemsShown() == 7);

		Press(Walk, MenuLeft);
		CHECK_FALSE(Options(Walk).bMono);
		Press(Walk, MenuRight, 2);
		CHECK(Options(Walk).bMono);
		Press(Walk, MenuDown);
		Press(Walk, MenuLeft, 4);
		CHECK(Options(Walk).Music == 6);
		CHECK(Screen.Value(1).Value == 6);
		CHECK(Saves.Options() == FGameOptions());
		// The balloons' colours are counted from 1; their last choice has none drawn.
		Press(Walk, MenuDown, 4);
		Press(Walk, MenuRight, 5);
		CHECK(Screen.Setting(Screen.Choice()) == Balloons);
		CHECK(Options(Walk).Balloons == FGameOptions::VoiceOnly);

		// The list keeps a row of margin, and goes round.
		CHECK(Screen.Top() == 0);
		Press(Walk, MenuDown);
		CHECK(Screen.Top() == 1);
		Press(Walk, MenuDown, 4);
		CHECK(Screen.Choice() == 10);
		CHECK(Screen.Top() == 4);
		Press(Walk, MenuDown);
		CHECK(Screen.Choice() == 0);
		CHECK(Screen.Top() == 0);
		Press(Walk, MenuConfirm);
		CHECK(Options(Walk).bMono);
		Press(Walk, MenuCancel);
		REQUIRE(ComesBack(Walk));
		CHECK(Options(Walk).Music == 6);
		CHECK(Saves.Options() == Options(Walk));
		CHECK(FGameSaves(Folder.Path).Options() == Options(Walk));

		// The last item has the list's own settings as a new game has them.
		TakeOption(Walk, DisplayItem);
		const FSettingsScreen& Display = *Walk.Screens().Settings;
		CHECK(Listed(Display) == std::vector{Radar, SmallMap, SmallGauges, Experience, Tips, CameraFixed, BossZoom, Defaults});
		Press(Walk, MenuRight);
		CHECK(Options(Walk).bNoRadar);
		Press(Walk, MenuUp);
		CHECK(Display.Setting(Display.Choice()) == Defaults);
		Press(Walk, MenuConfirm);
		CHECK_FALSE(Options(Walk).bNoRadar);
		CHECK(Options(Walk).Music == 6);
		Press(Walk, MenuCancel);
		REQUIRE(ComesBack(Walk));

		// The options left, the title's menu stands on its item.
		Press(Walk, MenuCancel);
		REQUIRE(Walk.Until([&] { return !Title(Walk).IsTaken(); }, 120));
		CHECK(Title(Walk).Items()[Title(Walk).Choice()] == ETitleItem::Options);
		CHECK(Walk.Screens().OptionsMenu.Closed());
	}
}

TEST_CASE("The buttons' list works on a copy, which is taken once it is confirmed and clashes with nothing", "[Games][GameData][Title][Options]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("OptionsButtons");
	FGameSaves Saves(Folder.Path);
	FRoundWalk Walk = AtOptions(Found, Saves);
	const FQuestionDialog& Question = Walk.Screens().Question;
	TakeOption(Walk, ButtonsItem);
	// Each action but the one only Oswald has, and the default's item.
	CHECK(Walk.Screens().Buttons->ItemCount() == 11);
	CHECK(Walk.Screens().Buttons->ItemsShown() == 6);
	CHECK(Walk.Screens().Buttons->Action(0) == ButtonAction::Attack);
	CHECK(Walk.Screens().Buttons->Action(4) == ButtonAction::Evade);
	CHECK_FALSE(Walk.Screens().Buttons->Action(10));

	// The jump given the attack's button: both are told, and it is not left without a question.
	Press(Walk, MenuDown);
	Press(Walk, MenuRight);
	CHECK(Walk.Screens().Buttons->Codes()[ButtonAction::Jump] == 2);
	CHECK(Walk.Screens().Buttons->Value(0).bClashes);
	CHECK(Walk.Screens().Buttons->Value(1).bClashes);
	CHECK_FALSE(Walk.Screens().Buttons->Value(2).bClashes);
	CHECK(Options(Walk).Buttons == DefaultButtons);
	Press(Walk, MenuCancel);
	REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
	constexpr int32 AsksToTake = 0x2BB, AsksOfClash = 0x2BD, SameButton = 6;
	CHECK(Question.Message() == AsksOfClash + SameButton);
	Walk.Answer(FQuestionDialog::EAnswer::No);
	REQUIRE(Walk.Until([&] { return !Walk.AsksByQuestion(); }, 60));
	Walk.Run(5);
	REQUIRE(Walk.Screens().Buttons != nullptr);

	// The attack goes round past the first button and takes the jump's: nothing clashes.
	Press(Walk, MenuUp);
	Press(Walk, MenuLeft, 1);
	CHECK(Walk.Screens().Buttons->Codes()[ButtonAction::Attack] == 1);
	CHECK_FALSE(Walk.Screens().Buttons->Value(0).bClashes);
	Press(Walk, MenuCancel);
	REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
	CHECK(Question.Message() == AsksToTake);
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	REQUIRE(ComesBack(Walk));
	CHECK(Options(Walk).Buttons[ButtonAction::Attack] == 1);
	CHECK(Options(Walk).Buttons[ButtonAction::Jump] == 2);
	CHECK(FGameSaves(Folder.Path).Options() == Options(Walk));

	// The pad is read by them from the next frame on.
	const auto Heard = [&Walk](EPadButton Button, ELogicalInput Input)
	{
		FPadState Pad;
		Walk.Play(3, Pad);
		Pad.Hold(Button);
		Walk.Play(1, Pad);
		const bool bPressed = Walk.Scene->Objects()->Heard().Pressed(Input);
		Walk.Play(3, FPadState());
		return bPressed;
	};
	CHECK(Heard(EPadButton::Square, Jump));
	CHECK_FALSE(Heard(EPadButton::Triangle, Jump));

	// The default taken, and then thrown away.
	TakeOption(Walk, ButtonsItem);
	Press(Walk, MenuUp);
	Press(Walk, MenuConfirm);
	CHECK(Walk.Screens().Buttons->Codes() == DefaultButtons);
	Press(Walk, MenuCancel);
	REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
	CHECK(Question.Message() == AsksToTake);
	Walk.Answer(FQuestionDialog::EAnswer::No);
	REQUIRE(ComesBack(Walk));
	CHECK(Options(Walk).Buttons[ButtonAction::Attack] == 1);
	// Left as it was, nothing is asked.
	TakeOption(Walk, ButtonsItem);
	Press(Walk, MenuCancel);
	REQUIRE(ComesBack(Walk));
	CHECK_FALSE(Walk.AsksByQuestion());
}

TEST_CASE("The manual's pages pass while left or right is held, rest on one, and stop at both ends", "[Games][GameData][Title][Options]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America})
	{
		PSYPHER_REQUIRE_RELEASE(Found, Id);
		const FSavesFolder Folder("OptionsManual");
		FGameSaves Saves(Folder.Path);
		FRoundWalk Walk = AtOptions(Found, Saves);
		TakeOption(Walk, ManualItem);
		const FManualScreen& Manual = *Walk.Screens().Manual;
		const int32 Pages = Id == EReleaseId::PlayStation4Europe ? 44 : 46;
		CHECK(Manual.Pages() == Pages);
		CHECK(Manual.Page() == 0);
		Walk.Run(30, {MenuLeft});
		CHECK(Manual.Page() == 0);
		CHECK(Manual.Passed() == 0.0f);

		// A tap turns one page.
		Walk.Run(1, {MenuRight});
		Walk.Run(5);
		CHECK(0.0f < Manual.Passed());
		CHECK(Manual.Passed() < 1.0f);
		REQUIRE(Walk.Until([&] { return Manual.Page() == 1 && Manual.Passed() == 0.0f; }, 200));
		// Turned back before it has come to the next, it stays where it was.
		Walk.Run(4, {MenuRight});
		Walk.Run(3, {MenuLeft});
		REQUIRE(Walk.Until([&] { return Manual.Passed() == 0.0f; }, 200));
		CHECK(Manual.Page() == 1);

		// Held, it goes on to the last and no further.
		REQUIRE(Walk.Until([&] { return Manual.Page() == Pages - 1; }, Pages * 20, {MenuRight}));
		Walk.Run(60, {MenuRight});
		CHECK(Manual.Page() == Pages - 1);
		CHECK(Manual.Passed() == 0.0f);
		Walk.Run(1, {MenuLeft});
		REQUIRE(Walk.Until([&] { return Manual.Page() == Pages - 2 && Manual.Passed() == 0.0f; }, 200));
		Walk.Run(1, {MenuCancel});
		REQUIRE(ComesBack(Walk));
		CHECK(Walk.Screens().OptionsMenu.Choice() == ManualItem);
	}
}

TEST_CASE("The attic's menu offers its settings, the options and the title, and holds her still under them", "[Games][GameData][Attic][Options]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("OptionsAttic");
	FGameSaves Saves(Folder.Path);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
	Walk.Scene->Play(std::make_unique<FGameSave>(), &Saves);
	Walk.bWatchesScenes = true;
	REQUIRE_FALSE(Walk.Scene->OpenAttic(*Walk.Files, Walk.Platform, false));
	Walk.ToAttic();
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == PlayerAction::Idle; }, 400));
	Walk.Run(1, {MenuEquip});
	const FSimpleMenu& Menu = Walk.Screens().AtticMenu;
	REQUIRE(Walk.Until([&] { return Menu.Running(); }, 60));
	CHECK(Menu.ItemsShown() == 10);
	// The original's backdrops are for seven rows at most.
	CHECK(Menu.Backdrop().Playing() == 7 * 3 + 0x36D - 1);
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Settings != nullptr && Walk.Screens().Settings->Running(); }, 60));
	using enum ESetting;
	CHECK(Listed(*Walk.Screens().Settings) == std::vector{Output, Music, Effects, Voices, SceneVoices, Balloons, Language, Defaults});
	const float Stood = Walk.Player().Body.Motion.Position[0];
	Walk.Run(40, {Right, MenuRight});
	CHECK(Walk.Player().Body.Motion.Position[0] == Stood);
	CHECK(Options(Walk).bMono);
	Walk.Run(2);
	Press(Walk, MenuCancel);
	REQUIRE(Walk.Until([&] { return Walk.Screens().Settings == nullptr && Menu.Running(); }, 60));
	Walk.Run(2);
	CHECK(Saves.Options().bMono);
	// The port's own lists are behind the items after the game's.
	for (int32 Down = 0; Down < WindowItem; ++Down)
	{
		Press(Walk, MenuDown);
	}
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Walk.Screens().WindowSettings != nullptr && Walk.Screens().WindowSettings->Running(); }, 60));
	// Without a window of its own the game has nothing to set but its language and what it does behind another.
	CHECK(Walk.Screens().WindowSettings->ItemCount() == 4);
	Press(Walk, MenuCancel);
	REQUIRE(Walk.Until([&] { return Menu.Running(); }, 60));
	Press(Walk, MenuCancel);
	REQUIRE(Walk.Until([&] { return Menu.Closed(); }, 60));
	Walk.Run(40, {Right});
	CHECK(Stood < Walk.Player().Body.Motion.Position[0]);

	// Its last item goes to the title.
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == PlayerAction::Idle; }, 400));
	Walk.Run(1, {MenuEquip});
	REQUIRE(Walk.Until([&] { return Menu.Running(); }, 60));
	Walk.TakeAnswered(Menu, Menu.ItemsShown() - 1, 0x81);
	REQUIRE(Walk.Until([&] { return Walk.Screens().Title != nullptr; }, 600));
	CHECK(Walk.Scene->PlayedGame() == nullptr);
}

TEST_CASE("A window's sizes are the usual ones and the display's, as far as there is room", "[Options]")
{
	CHECK(WindowSizes({960, 540}, {}) == std::vector<FWindowSize>{{960, 540}});
	CHECK(WindowSizes({800, 600}, {{800, 600}, {640, 480}}).empty());
	// Of a wide display, with one the player has given it so that the taskbar stays free; what it has at several rates stands there once.
	const std::vector<FWindowSize> Wide = WindowSizes({5120, 1440}, {{640, 480}, {2560, 1440}, {2560, 1400}, {5120, 1440}, {5120, 1440}, {5120, 2160}});
	CHECK(std::ranges::is_sorted(Wide));
	CHECK(std::ranges::adjacent_find(Wide) == Wide.end());
	CHECK(std::ranges::count(Wide, FWindowSize{2560, 1400}) == 1);
	CHECK(std::ranges::count(Wide, FWindowSize{2560, 1440}) == 1);
	CHECK(Wide.front() == FWindowSize{960, 540});
	CHECK(Wide.back() == FWindowSize{5120, 1440});
	const FWindowSize Odd{16383, 701};
	CHECK(SizeLine::SizeOf(SizeLine::Of(Odd)) == Odd);
	CHECK(PortLineIn(ELanguage::English, SizeLine::Of({1920, 1080})) == "1920 x 1080");
	CHECK(PortLineIn(ELanguage::English, NumberLine::Of(144)) == "144");
	const FSaveDate Date{2027, 12, 31, 23, 59, 0};
	CHECK(DateLine::DateOf(DateLine::Of(Date)) == Date);
	CHECK(PortLineIn(ELanguage::German, DateLine::Of({2026, 1, 2, 3, 4, 5})) == "2026-01-02  03:04");
}

TEST_CASE("The window takes the shape chosen at once, and the list follows one changed by hand", "[Games][GameData][Title][Options]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation3America);
	const FSavesFolder Folder("OptionsWindow");
	FGameSaves Saves(Folder.Path);
	FTestWindow Window;
	FRoundWalk Walk = AtOptions(Found, Saves);
	Walk.Scene->SetGameWindow(&Window);
	TakeOption(Walk, WindowItem);
	const FWindowScreen& Screen = *Walk.Screens().WindowSettings;
	const FWindowShape Whole = Window.Stands;
	const int32 Usual = static_cast<int32>(Window.Sizes(EWindowMode::Windowed, 0).size());
	enum { Language, Mode, Size, Sync, Limit, Counter, Pauses, Sounds, Defaults };
	const auto GoTo = [&](int32 Place)
	{
		while (Screen.Choice() != Place)
		{
			Press(Walk, MenuDown);
		}
	};

	// The release has its texts in one language alone, and offers those of the player's other copies.
	CHECK(Screen.ItemCount() == 9);
	CHECK(Screen.Value(Language).Count == static_cast<int32>(1 + Found.Elsewhere.size()));
	CHECK(Screen.Value(Language).Line == PortLine::FirstLanguage);
	// In full screen its size is the display's; in a frame it begins with the game's own.
	GoTo(Mode);
	CHECK(Screen.Value(Size).Shown == FListValue::EShown::Told);
	CHECK(Screen.Value(Size).Line == SizeLine::Of({2560, 1440}));
	Press(Walk, MenuLeft);
	CHECK(Window.Stands == FWindowShape{EWindowMode::Windowed, {1920, 1080}});
	CHECK(Screen.Value(Size).Count == Usual);
	GoTo(Size);
	Press(Walk, MenuRight);
	CHECK(Window.Stands.Size == FWindowSize{1920, 1200});
	Press(Walk, MenuLeft, 10);
	CHECK(Window.Stands.Size == FWindowSize{960, 540});
	Press(Walk, MenuRight, Usual - 1);
	CHECK(Window.Stands.Size == FWindowSize{2560, 1440});
	Press(Walk, MenuLeft);
	CHECK(Window.Stands.Size == FWindowSize{2560, 1400});
	// On a display of the game's own size the first one leaves the desktop's bar free.
	GoTo(Mode);
	Press(Walk, MenuRight);
	Window.Main = {1920, 1080};
	Press(Walk, MenuLeft);
	CHECK(Window.Stands.Size == FWindowSize{1600, 900});
	Window.Main = {2560, 1440};

	// Drawn by hand to a size of its own, the list has that one too; put away, it has none, and the list stays as it was.
	Window.Stands.Size = {1000, 700};
	Walk.Run(2);
	CHECK(Screen.Value(Size).Line == SizeLine::Of({1000, 700}));
	CHECK(Screen.Value(Size).Value == 1);
	CHECK(Screen.Value(Size).Count == Usual + 1);
	Window.Stands.Size = {};
	Walk.Run(2);
	CHECK(Screen.Value(Size).Line == SizeLine::Of({1000, 700}));
	Window.Stands = Whole;
	Walk.Run(2);
	CHECK(Screen.Shape() == Whole);
	GoTo(Mode);
	Press(Walk, MenuLeft);

	// How often it is drawn: the window's at once too, a limit of its own among the usual ones.
	GoTo(Sync);
	CHECK(Screen.Value(Sync).Line == PortLine::On);
	Press(Walk, MenuLeft);
	CHECK(Window.Runs == FWindowPace{false, 0});
	GoTo(Limit);
	CHECK(Screen.Value(Limit).Line == PortLine::Off);
	Press(Walk, MenuRight, 2);
	CHECK(Window.Runs == FWindowPace{false, 60});
	CHECK(Screen.Value(Limit).Line == NumberLine::Of(60));
	GoTo(Counter);
	CHECK_FALSE(Options(Walk).Port.bFrameCounter);
	Press(Walk, MenuRight);
	CHECK(Options(Walk).Port.bFrameCounter);

	// What goes on behind another window is the game's at once; the last item sets everything back.
	GoTo(Pauses);
	CHECK(Options(Walk).Port.bPausesInBackground);
	Press(Walk, MenuLeft);
	CHECK_FALSE(Options(Walk).Port.bPausesInBackground);
	GoTo(Sounds);
	Press(Walk, MenuRight);
	CHECK(Options(Walk).Port.bSoundInBackground);
	GoTo(Defaults);
	CHECK(Window.Stands.Mode == EWindowMode::Windowed);
	Press(Walk, MenuConfirm);
	CHECK(Window.Stands == Whole);
	CHECK(Window.Runs == FWindowPace());
	CHECK(Options(Walk).Port == FPortOptions());
	Press(Walk, MenuCancel);
	REQUIRE(ComesBack(Walk));
	CHECK(Saves.Options().Port == FPortOptions());
}

TEST_CASE("How one moves on a touched screen, and how clearly its controls show, is chosen where there is one", "[Options]")
{
	FPortOptions Options;
	FPortList List(FPortList::EPage::Controls);
	List.Read(Options, {}, false, false, false);
	const int32 Without = List.Count();
	List.Read(Options, {}, false, true, false);
	REQUIRE(List.Count() == Without + 2);
	const int32 Ways = Without - 1, Touch = Without;
	REQUIRE(List.ItemAt(Touch).Kind == FPortItem::EKind::TouchStrength);
	REQUIRE(List.ItemAt(Ways).Kind == FPortItem::EKind::TouchWays);
	CHECK(PortLineIn(ELanguage::English, List.Value(Ways).Line) == "D-Pad");
	List.Change(Ways, -1);
	CHECK(PortLineIn(ELanguage::English, List.Value(Ways).Line) == "Stick");
	const auto Shown = [&] { return PortLineIn(ELanguage::English, List.Value(Touch).Line); };
	CHECK(Shown() == "80%");
	for (int32 Press = 0; Press < 6; ++Press) { List.Change(Touch, -1); }
	CHECK(Shown() == "20%");
	for (int32 Press = 0; Press < 6; ++Press) { List.Change(Touch, 1); }
	CHECK(Shown() == "100%");
	List.Hand(Options);
	CHECK(Options.TouchStrength == 100);
	CHECK(Options.TouchWays == ETouchWays::Stick);
	List.SetBack();
	CHECK(PortLineIn(ELanguage::English, List.Value(Ways).Line) == "D-Pad");
	CHECK(Shown() == "80%");
}

TEST_CASE("How much she is given goes from the original's to four times as much, of coins that come singly by whole steps", "[Options][Rewards]")
{
	FPortOptions Options;
	FPortList List(FPortList::EPage::Balance);
	List.Read(Options, {}, false, false, false);
	const auto Stands = [&List](int32 Place)
	{
		std::vector<std::string_view> Told;
		for (int32 Press = 0; Press < 6; ++Press) { List.Change(Place, -1); }
		for (int32 Before = -1; Before != List.Value(Place).Value; List.Change(Place, 1))
		{
			Before = List.Value(Place).Value;
			CHECK(Before == static_cast<int32>(Told.size()));
			Told.push_back(PortLineIn(ELanguage::English, List.Value(Place).Line));
			if (!List.Value(Place).HasOn(1)) { break; }
		}
		return Told;
	};
	for (int32 Row = 0; Row < static_cast<int32>(EReward::Count); ++Row)
	{
		CAPTURE(Row);
		REQUIRE(List.ItemAt(Row).Kind == FPortItem::EKind::Reward);
		const EReward Of = List.ItemAt(Row).Reward;
		CHECK(Of == static_cast<EReward>(Row));
		if (Of == EReward::Coins) { CHECK(Stands(Row) == std::vector<std::string_view>{"Original", "2x", "3x", "4x"}); }
		else { CHECK(Stands(Row) == std::vector<std::string_view>{"Original", "1.5x", "2x", "3x", "4x"}); }
		List.Hand(Options);
		CHECK(Options.Rewards.Of(Of) == ERewardRate::Quadruple);
	}
	List.SetBack();
	List.Hand(Options);
	CHECK(Options == FPortOptions());
}

TEST_CASE("What Gwendolyn wears is chosen once her dress is there, and is left alone before", "[Options]")
{
	using EItem = FPortItem::EKind;
	FPortOptions Options;
	Options.bGwendolynsDress = true;
	FPortList List(FPortList::EPage::Enhancements);
	const auto Place = [&List]() -> std::optional<int32>
	{
		for (int32 At = 0; At < List.Count(); ++At)
		{
			if (List.ItemAt(At).Kind == EItem::Outfit) { return At; }
		}
		return std::nullopt;
	};
	List.Read(Options, {}, false, false, false);
	CHECK_FALSE(Place());
	List.SetBack();
	List.Hand(Options);
	CHECK(Options.bGwendolynsDress);

	List.Read(Options, {}, false, false, true);
	const std::optional<int32> Outfit = Place();
	REQUIRE(Outfit);
	CHECK(PortLineIn(ELanguage::English, List.Value(*Outfit).Line) == "Dress");
	List.Change(*Outfit, -1);
	CHECK(PortLineIn(ELanguage::English, List.Value(*Outfit).Line) == "Armor");
	List.Change(*Outfit, 1);
	List.SetBack();
	List.Hand(Options);
	CHECK_FALSE(Options.bGwendolynsDress);
}

TEST_CASE("In full screen the picture's size is chosen where the window enlarges it, and a phone has no rows of a window's", "[Options]")
{
	FTestWindow Window;
	FTextLanguages Languages;
	FWindowList List;
	Window.bEnlarges = true;
	List.Read(&Window, {}, Languages);
	enum { Language, Mode, Size };
	CHECK(List.Value(Size).Line == SizeLine::Of({2560, 1440}));
	CHECK(List.Value(Size).Count == 5);
	CHECK(List.HelpOf(Size) == PortLine::PictureSizeHelp);
	List.Change(Size, 1);
	CHECK(Window.Runs == FWindowPace());
	List.Change(Size, -1);
	CHECK(Window.Runs == FWindowPace{true, 0, 1080});
	CHECK(List.Value(Size).Line == SizeLine::Of({1920, 1080}));
	List.Change(Size, 1);
	CHECK(Window.Runs == FWindowPace());
	List.Change(Mode, -1);
	CHECK(List.HelpOf(Size) == PortLine::WindowSizeHelp);

	// A phone's: the whole of a narrow screen, begun with fewer lines than it has and not as often drawn.
	Window.Stands = {EWindowMode::FullScreen, {3088, 1440}};
	Window.bHasFrame = false;
	Window.AsNew = {true, 60, 1080};
	Window.Runs = {true, 0, 1000};
	List.Read(&Window, {}, Languages);
	enum { GameFiles = 1, Log, Picture, Sync, Limit, Counter, Defaults };
	REQUIRE(List.Count() == Defaults + 1);
	CHECK(List.ItemAt(Picture) == FWindowList::EItem::Size);
	CHECK(List.ItemAt(Counter) == FWindowList::EItem::FrameCounter);
	CHECK(List.Value(Picture).Line == SizeLine::Of({2144, 1000}));
	CHECK(List.Value(Picture).Count == 6);
	REQUIRE(List.MayTake(Defaults));
	List.Take(Defaults);
	CHECK(Window.Runs == Window.AsNew);
	CHECK(List.Value(Picture).Line == SizeLine::Of({2316, 1080}));
	CHECK(List.Value(Picture).Count == 5);
	// Nor can its folders be looked through: the player picks their copies' files.
	REQUIRE(List.ItemAt(GameFiles) == FWindowList::EItem::GameFiles);
	REQUIRE(List.MayTake(GameFiles));
	CHECK_FALSE(List.MayTake(Picture));
	List.Take(GameFiles);
	CHECK(Window.Dialogs.Games == 1);
	// The log is saved where they like, and how that went stands beside it.
	REQUIRE(List.MayTake(Log));
	CHECK(List.Value(Log).Shown == FListValue::EShown::Nothing);
	List.Take(Log);
	CHECK(Window.Dialogs.Logs == 1);
	for (const auto& [Came, Line] : {std::pair{EPutFile::Failed, PortLine::ExportFailed}, {EPutFile::Done, PortLine::ExportDone}})
	{
		Window.Dialogs.Came = Came;
		List.Follow();
		CHECK(List.Value(Log).Line == Line);
	}
	Window.Dialogs.Came = EPutFile::Left;
	List.Follow();
	CHECK(List.Value(Log).Shown == FListValue::EShown::Nothing);
}

TEST_CASE("With several displays the window goes to the one chosen, in a size that has room there", "[Options]")
{
	FTestWindow Window;
	FTextLanguages Languages;
	FWindowList List;
	Window.Runs.Most = 100;
	List.Read(&Window, {}, Languages);
	CHECK(List.ItemAt(1) == FWindowList::EItem::Mode);
	Window.Others = 1;
	List.Read(&Window, {}, Languages);
	enum { Language, Display, Mode, Size, Sync, Limit };
	REQUIRE(List.ItemAt(Display) == FWindowList::EItem::Display);
	CHECK(List.Value(Display).Count == 2);
	CHECK(List.Value(Display).Line == NumberLine::Of(1));
	List.Change(Display, -1);
	CHECK(Window.Stands.Display == 0);

	// In full screen it is as large as that display.
	List.Change(Display, 1);
	CHECK(Window.Stands == FWindowShape{EWindowMode::FullScreen, {1280, 800}, 1});
	CHECK(List.Value(Display).Line == NumberLine::Of(2));
	List.Follow();
	List.Change(Display, 1);
	CHECK(Window.Stands.Display == 1);

	// In a frame a size stays where the other display has room for it, and is another where it has none.
	List.Change(Mode, -1);
	CHECK(Window.Stands == FWindowShape{EWindowMode::Windowed, {1280, 720}, 1});
	List.Follow();
	List.Change(Display, -1);
	CHECK(Window.Stands == FWindowShape{EWindowMode::Windowed, {1280, 720}, 0});
	List.Follow();
	for (int32 Larger = 0; Larger < 3; ++Larger) { List.Change(Size, 1); }
	List.Follow();
	CHECK(1280 < Window.Stands.Size.Width);
	List.Change(Display, 1);
	CHECK(Window.Stands == FWindowShape{EWindowMode::Windowed, {1280, 720}, 1});

	// A limit that is none of the usual stands among them; the defaults leave the display.
	CHECK(List.Value(Limit).Line == NumberLine::Of(100));
	List.Change(Limit, 1);
	CHECK(Window.Runs.Most == 120);
	List.Change(Limit, -1);
	CHECK(Window.Runs.Most == 100);
	List.Follow();
	List.SetBack();
	CHECK(Window.Stands == FWindowShape{EWindowMode::FullScreen, {1280, 800}, 1});
	CHECK(Window.Runs == FWindowPace());
}

TEST_CASE("What draws the game is chosen where there is a choice, and stays when the page is set back", "[Options]")
{
	FTestWindow Window;
	FWindowList List;
	List.Read(&Window, {}, {});
	const int32 Without = List.Count();
	Window.DrawnBy = EGraphicsApi::DirectX12;
	List.Read(&Window, {}, {});
	REQUIRE(List.Count() == Without + 1);
	int32 Place = 0;
	while (List.ItemAt(Place) != FWindowList::EItem::Graphics) { ++Place; }
	CHECK(List.LineOf(Place) == PortLine::GraphicsApi);
	CHECK(PortLineIn(ELanguage::English, List.Value(Place).Line) == "DirectX 12");
	List.Change(Place, -1);
	CHECK(Window.DrawnBy == EGraphicsApi::DirectX12);
	List.Change(Place, 1);
	CHECK(Window.DrawnBy == EGraphicsApi::DirectX11);
	CHECK(PortLineIn(ELanguage::English, List.Value(Place).Line) == "DirectX 11");
	List.SetBack();
	CHECK(Window.DrawnBy == EGraphicsApi::DirectX11);
}

TEST_CASE("The system menu saves the book as it is played, loads another game, and leaves for the attic or the title", "[Games][GameData][Books][Options]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 SaveItem = 0, LoadItem = 1, TitleItem = 2, AtticItem = 3;
	constexpr int32 AsksTitle = 0x81, AsksAttic = 0x80;
	const FSavesFolder Folder("OptionsSystem");
	FGameSaves Saves(Folder.Path);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
	auto Game = std::make_unique<FGameSave>();
	Game->Flags.set(GameFlag::BookPickedUp);
	Walk.Scene->Play(std::move(Game), &Saves);
	Walk.bWatchesScenes = true;
	Walk.Run(60);
	const auto ToSystem = [&Walk]
	{
		Walk.OpenFromPause(FPauseMenu::System, Walk.Screens().SystemMenu);
		CHECK(Walk.Screens().SystemMenu.ItemsShown() == 4);
	};

	Walk.Player().Inventory.Gold = 123;
	ToSystem();
	CHECK(Walk.Screens().SystemMenu.Choice() == SaveItem);
	Walk.Run(1, {MenuConfirm});
	CHECK(ToSaves(Walk).Kind() == FSavesScreen::EKind::Save);
	CHECK(ToSaves(Walk).Choice() == 0);
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Saves.At(0) != nullptr; }, 10));
	CHECK(Saves.At(0)->Books[0].bPlayed);
	CHECK(Saves.At(0)->Books[0].Player.Inventory.Gold == 123);
	REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Gone() && ToSaves(Walk).Chooses(); }, 300));
	Walk.Run(2);
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Saves == nullptr; }, 60));

	// Back at the pause menu's list, which is left for the stage, where she was.
	const FPauseMenu& Pause = Walk.Screens().Pause;
	REQUIRE(Walk.Until([&] { return Pause.Running() && Pause.Sequence.Steps()[1] == 1; }, 120));
	Walk.Run(1, {Pause.Running() ? MenuCancel : MenuConfirm});
	REQUIRE(Walk.Until([&] { return Pause.Closed(); }, 120));
	CHECK(Walk.Screens().Fade.Over(FScreenFade::EWay::In));
	Walk.Run(30);

	// For the attic the game is put back to what was saved: she comes out of the book.
	Walk.Player().Inventory.Gold = 999;
	ToSystem();
	Walk.TakeAnswered(Walk.Screens().SystemMenu, AtticItem, AsksAttic);
	REQUIRE(Walk.Until([&] { return Walk.Scene->IsAway(); }, 300));
	Walk.ToAttic();
	CHECK(Walk.Objects().Attic->ComesOutOf == PlayerCharacter::Gwendolyn);
	constexpr int32 ComesOutOfBook = 113;
	constexpr float SatReading = 650.0f;
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == ComesOutOfBook; }, 30));
	Walk.Run(2);
	CHECK(SatReading <= Walk.Player().Sprite().TimeUnlooped);
	CHECK(Walk.Objects().Attic->Standing[0].Gold == 123);
	CHECK(Walk.Scene->PlayedGame()->Books[0].Player.Inventory.Gold == 123);

	// The book opened again goes on from there; another game loaded in its stead is come to by the door.
	FGameSave Other;
	Other.Flags.set(GameFlag::BookPickedUp);
	Other.Frames = 777;
	REQUIRE_FALSE(Saves.Save(4, Other, FGameSaves::Now()));
	const auto Reopen = [&Walk]
	{
		REQUIRE_FALSE(Walk.Scene->OpenBook(*Walk.Files, Walk.Platform, PlayerCharacter::Gwendolyn));
		REQUIRE(Walk.Until([&] { return !Walk.Scene->IsAway(); }, 900));
		Walk.Run(120);
		CHECK(Walk.Player().Inventory.Gold == 123);
	};
	Reopen();
	ToSystem();
	Press(Walk, MenuDown);
	CHECK(Walk.Screens().SystemMenu.Choice() == LoadItem);
	Walk.Run(1, {MenuConfirm});
	CHECK(ToSaves(Walk).Kind() == FSavesScreen::EKind::Load);
	while (Walk.Screens().Saves->Choice() != 4)
	{
		Press(Walk, MenuDown);
	}
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	REQUIRE(Walk.Until([&] { return Walk.Objects().Attic != nullptr; }, 900));
	CHECK_FALSE(Walk.Objects().Attic->ComesOutOf);
	CHECK(777 <= Walk.Scene->PlayedGame()->Frames);
	CHECK(Walk.Scene->PlayedGame()->Frames < 777 + 900);
	CHECK_FALSE(Walk.Scene->PlayedGame()->Books[0].bPlayed);

	// And for the title, where the saved games are still what they were. (A book's plate that still passes goes with the book.)
	REQUIRE_FALSE(Walk.Scene->OpenBook(*Walk.Files, Walk.Platform, PlayerCharacter::Gwendolyn));
	Walk.Scene->Play(std::make_unique<FGameSave>(*Saves.At(0)), &Saves);
	Reopen();
	ToSystem();
	Walk.TakeAnswered(Walk.Screens().SystemMenu, TitleItem, AsksTitle);
	REQUIRE(Walk.Until([&] { return Walk.Screens().Title != nullptr; }, 600));
	CHECK(Walk.Scene->PlayedGame() == nullptr);
	ToMenu(Walk);
	CHECK(Title(Walk).Items()[Title(Walk).Choice()] == ETitleItem::Continue);
	CHECK(Saves.At(0)->Books[0].Player.Inventory.Gold == 123);
}

TEST_CASE("The trophies are listed among the options, and let go of only once that is answered yes", "[Games][GameData][Title][Options][Trophies]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America})
	{
		PSYPHER_REQUIRE_RELEASE(Found, Id);
		const FSavesFolder Folder("OptionsTrophies");
		FGameSaves Saves(Folder.Path);
		FTrophyRecord Record;
		(void)Record.Earn(FTrophySet{}.set(3), {2026, 12, 19, 8, 0, 0});
		REQUIRE_FALSE(Saves.KeepTrophies(Record));
		FRoundWalk Walk = AtOptions(Found, Saves);
		TakeOption(Walk, TrophiesItem);
		const FTrophiesScreen& Screen = *Walk.Screens().Trophies;
		constexpr int32 Trophies = static_cast<int32>(Trophy::Count);
		CHECK(Screen.Rows() == 7);
		CHECK(Screen.ItemCount() == Trophies + 1);
		CHECK(Screen.Title().Line == TrophyLine::Title);
		CHECK(Screen.Trophy() == 0);
		CHECK(Screen.Item(3).Line == TrophyLine::NameOf(3));
		CHECK(Screen.Help() == TrophyLine::DetailOf(0));
		CHECK(Screen.Value(3).Shown == FListValue::EShown::Told);
		CHECK(Screen.Value(3).Line == TrophyLine::EarnedOf(3));

		// Confirm does nothing on a trophy; right goes on by the rows there are, as far as the last item.
		Press(Walk, MenuConfirm);
		CHECK_FALSE(Walk.AsksByQuestion());
		Press(Walk, MenuRight);
		CHECK(Screen.Trophy() == 7);
		Press(Walk, MenuLeft, 2);
		CHECK(Screen.Trophy() == 0);
		Press(Walk, MenuUp);
		CHECK_FALSE(Screen.Trophy());
		Press(Walk, MenuRight);
		CHECK_FALSE(Screen.Trophy());
		CHECK(Screen.Help() == PortLine::ForgetTrophiesHelp);
		CHECK(Screen.Value(Trophies).Shown == FListValue::EShown::Nothing);

		// No is what it stands on as it is asked.
		for (const bool bYes : {false, true})
		{
			Walk.Run(1, {MenuConfirm});
			REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
			CHECK(Walk.Screens().Question.Message() == PortLine::AsksToForget);
			CHECK(Walk.Screens().Question.Answer() != FQuestionDialog::EAnswer::Yes);
			CHECK(Saves.Trophies().Count() == 1);
			if (bYes)
			{
				Walk.Answer(FQuestionDialog::EAnswer::Yes);
			}
			else
			{
				Walk.Run(40);
				Walk.Run(1, {MenuConfirm});
			}
			REQUIRE(Walk.Until([&] { return !Walk.AsksByQuestion(); }, 60));
			Walk.Run(30);
			CHECK(Saves.Trophies().Count() == (bYes ? 0 : 1));
			CHECK(FGameSaves(Folder.Path).Trophies().Count() == (bYes ? 0 : 1));
		}
		CHECK(Screen.Running());
		Walk.Run(1, {MenuCancel});
		REQUIRE(ComesBack(Walk));
		CHECK(Walk.Screens().OptionsMenu.Choice() == TrophiesItem);
	}
}

TEST_CASE("The saved games' page among the title's options adds a console's, copies them all and goes back to a copy", "[Games][GameData][Title][Options][ConsoleSaves]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("OptionsConsoleGames"), Players("OptionsConsoleGamesFrom");
	FGameSaves Saves(Folder.Path);
	Saves.LookIn(Players.Path);
	FRoundWalk Walk = AtTitle(Found, Saves);
	ToMenu(Walk);
	const std::vector<ETitleItem> Before(Title(Walk).Items().begin(), Title(Walk).Items().end());
	CHECK(std::ranges::find(Before, ETitleItem::Continue) == Before.end());
	Take(Walk, ETitleItem::Options);
	const FSimpleMenu& Menu = Walk.Screens().OptionsMenu;
	REQUIRE(Walk.Until([&] { return Menu.Running(); }, 200));
	while (Menu.Choice() != SavedGamesItem) { Press(Walk, MenuDown); }
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Walk.Screens().SavedGames != nullptr && Walk.Screens().SavedGames->Running(); }, 60));
	const FSavedGamesScreen& Screen = *Walk.Screens().SavedGames;
	CHECK(Screen.Title().Line == PortLine::SavedGames);
	CHECK(Screen.ItemCount() == 2);
	int32 Stands = FSavedGamesScreen::Import;
	const auto Looks = [&]
	{
		while (Screen.Choice() != Stands) { Press(Walk, MenuDown); }
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion() || Walk.Screens().Message.Waits(); }, 60));
	};
	// What it tells, read and closed: the list stands again on the item.
	const auto Tells = [&](int32 Line, int32 First = 0, int32 Second = 0)
	{
		REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Waits(); }, 60));
		CHECK(Walk.Screens().Message.Message() == Line);
		CHECK(Walk.Screens().Message.Figures() == std::array{First, Second});
		Walk.Run(60);
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Gone(); }, 120));
		Walk.Run(3);
		CHECK(Screen.Choice() == Stands);
		CHECK(Screen.Running());
	};
	Stands = FSavedGamesScreen::BackUp;
	Looks();
	Tells(PortLine::NothingToBackUp);
	CHECK(Screen.ItemCount() == 2);
	Stands = FSavedGamesScreen::Import;
	Looks();
	Tells(PortLine::NoConsoleGames);
	REQUIRE_FALSE(ReplaceWholeFile(Players.Path / "SAVE0.DAT", std::vector<uint8>(FConsoleSave::Size, 0x5A)));
	Looks();
	Tells(PortLine::LockedConsoleGames);

	// One game as a console keeps it, the least of it: that it has been saved, and when.
	std::vector<uint8> File(FConsoleSave::Size);
	constexpr std::size_t Refined = 0x20400;
	std::ranges::copy(std::string_view("OSSD"), File.begin() + 4);
	std::ranges::copy(std::string_view("OSD2"), File.begin() + Refined + 4);
	File[8] = 0x2B;
	File[Refined + 8] = 0xF;
	constexpr std::size_t Third = Refined + 0x10 + 2 * 0x18610;
	File[Third + 0x5C] = 1;
	File[Third + 0x44] = 24;
	File[Third + 0x20] = 60;
	// Mercedes's book, begun and played, open on the attic's floor.
	File[Third + 0x1800] = 1;
	File[Third + 0x2000] = 1 << 2 | 1 << 1;
	File[Third + 0x2280 + 0x44E0 + 0x818] = 1;
	File[Third + 0x2280 + 0x44E0 + 0x190] = 5;
	REQUIRE_FALSE(ReplaceWholeFile(Players.Path / "SAVE0.DAT", File));
	Looks();
	REQUIRE(Walk.AsksByQuestion());
	CHECK(Walk.Screens().Question.Message() == PortLine::AsksToBring);
	Walk.Answer(FQuestionDialog::EAnswer::No);
	REQUIRE(Walk.Until([&] { return Walk.Screens().Question.Closed(); }, 120));
	CHECK(Saves.Last() == -1);
	Walk.Run(3);
	Looks();
	REQUIRE(Walk.AsksByQuestion());
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	Tells(PortLine::BroughtConsoleGames, 1);
	REQUIRE(Saves.At(2) != nullptr);
	CHECK(Saves.At(2)->Books[1].Player.Level == 5);
	Looks();
	Tells(PortLine::KnownConsoleGames);

	// A copy of it all, which is gone back to once the game is no longer there; with nothing to copy first there is no other.
	Stands = FSavedGamesScreen::BackUp;
	Looks();
	Tells(PortLine::BackedUp);
	REQUIRE(Screen.ItemCount() == 3);
	REQUIRE_FALSE(Saves.Delete(2));
	Stands = Screen.FirstBackup();
	Looks();
	REQUIRE(Walk.AsksByQuestion());
	CHECK(Walk.Screens().Question.Message() == PortLine::AsksToGoBack);
	Walk.Answer(FQuestionDialog::EAnswer::No);
	REQUIRE(Walk.Until([&] { return Walk.Screens().Question.Closed(); }, 120));
	CHECK(Saves.At(2) == nullptr);
	Walk.Run(3);
	Looks();
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	Tells(PortLine::WentBack);
	CHECK(Screen.ItemCount() == 3);
	REQUIRE(Saves.At(2) != nullptr);
	CHECK(Saves.At(2)->Books[1].Player.Level == 5);

	// The page and the options closed, the title's menu has what a saved game adds to it, and still stands on theirs.
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return !Menu.Hidden() && Menu.Running(); }, 120));
	CHECK(Menu.Choice() == SavedGamesItem);
	Walk.Run(2);
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return !Title(Walk).IsTaken() && !Title(Walk).Items().empty(); }, 200));
	const auto Now = Title(Walk).Items();
	CHECK(std::ranges::find(Now, ETitleItem::Continue) != Now.end());
	CHECK(Now[Title(Walk).Choice()] == ETitleItem::Options);
	Walk.Run(4);
	GoOnWithLast(Walk);
	REQUIRE(Walk.Until([&] { return Walk.Screens().Title == nullptr; }, 600));
}

TEST_CASE("On a device whose folders the player cannot reach saved games come and go by the files they pick", "[Games][GameData][Title][Options][ConsoleSaves]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("OptionsPickedGames"), Other("OptionsPickedGamesElsewhere");
	FGameSaves Saves(Folder.Path), Elsewhere(Other.Path);
	FTestWindow Window;
	Window.bHasFrame = false;
	FRoundWalk Walk = AtTitle(Found, Saves);
	Walk.Scene->SetGameWindow(&Window);
	ToMenu(Walk);
	Take(Walk, ETitleItem::Options);
	REQUIRE(Walk.Until([&] { return Walk.Screens().OptionsMenu.Running(); }, 200));
	TakeOption(Walk, SavedGamesItem);
	const FSavedGamesScreen& Screen = *Walk.Screens().SavedGames;
	REQUIRE(Screen.ItemCount() == 3);
	CHECK(Screen.Help() == PortLine::PickGamesHelp);
	const auto Tells = [&](int32 Line)
	{
		REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Waits(); }, 60));
		CHECK(Walk.Screens().Message.Message() == Line);
		Walk.Run(60);
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Gone(); }, 120));
		Walk.Run(3);
	};
	const auto Picks = [&](std::vector<FGivenFile> Files)
	{
		const int32 Before = Window.Dialogs.Picks;
		Press(Walk, MenuConfirm);
		CHECK(Window.Dialogs.Picks == Before + 1);
		// The game goes on until the dialog has closed.
		Walk.Run(5);
		Window.Dialogs.Chosen = std::move(Files);
		Walk.Run(1);
	};
	Picks({});
	Walk.Run(5);
	CHECK(Screen.Running());
	Picks({{"Notes.txt", MakeHeldSource({1, 2, 3})}});
	Tells(PortLine::NoGamesPicked);
	Picks({{"savedata00", MakeHeldSource({1, 2, 3})}});
	Tells(PortLine::LockedConsoleGames);

	// Nothing is there to be put anywhere yet.
	Press(Walk, MenuDown, 2);
	REQUIRE(Screen.Choice() == FSavedGamesScreen::PackUp);
	Press(Walk, MenuConfirm);
	Tells(PortLine::NothingToBackUp);
	CHECK(Window.Dialogs.Name.empty());

	// A copy from another device is among this one's then, and is gone back to there.
	FGameSave Game;
	Game.Frames = 1234;
	REQUIRE_FALSE(Elsewhere.Save(4, Game, {2026, 12, 25, 11, 30, 5}));
	const auto Made = Elsewhere.BackUp({2026, 12, 25, 12, 0, 7});
	REQUIRE(Made);
	const FPackedGames Packed = Elsewhere.Pack({2026, 12, 25, 12, 0, 7});
	CHECK(Packed.Name == "Psypher saves 2026-12-25 12-00-07.zip");
	Press(Walk, MenuUp, 2);
	Picks({{Packed.Name, MakeHeldSource(Packed.Bytes)}});
	Tells(PortLine::PickedBackup);
	REQUIRE(Screen.ItemCount() == 4);
	Press(Walk, MenuDown, 3);
	REQUIRE(Screen.Choice() == Screen.FirstBackup());
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 60));
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	Tells(PortLine::WentBack);
	REQUIRE(Saves.At(4) != nullptr);
	CHECK(Saves.At(4)->Frames == 1234);

	// And one of these goes where the player puts it, or stays here alone where they leave the dialog.
	for (const EPutFile Came : {EPutFile::Left, EPutFile::Failed, EPutFile::Done})
	{
		while (Screen.Choice() != FSavedGamesScreen::PackUp) { Press(Walk, MenuDown); }
		Window.Dialogs.Name.clear();
		Press(Walk, MenuConfirm);
		CHECK(Window.Dialogs.Name.starts_with("Psypher saves 20"));
		const auto Zip = FZipArchive::Open(MakeHeldSource(Window.Dialogs.Given));
		REQUIRE(Zip);
		CHECK(std::ranges::any_of(Zip->Entries(), [](const FZipEntry& Entry) { return Entry.Path.ends_with("/Game05.save"); }));
		Walk.Run(5);
		Window.Dialogs.Came = Came;
		if (Came != EPutFile::Left) { Tells(Came == EPutFile::Done ? PortLine::BackedUp : PortLine::BackupFailed); }
		Walk.Run(5);
		CHECK(5 <= Screen.ItemCount());
	}
}

namespace
{
	/** Mods and exports that are only told of. */
	struct FTestMods final : IGameMods
	{
		void Look() override { ++Looks; }
		std::vector<std::string> Names() const override { return There; }
		bool Changes(const FPortOptions& Options) const override { return Options.ModsOff != Opened; }
		EAddedMod Add(const FGivenFile& Zip) override
		{
			if (Zip.Bytes == nullptr) { return EAddedMod::NoMod; }
			There.push_back(Zip.Name);
			return EAddedMod::Done;
		}
		bool Delete(const std::string& Name) override { return std::erase(There, Name) != 0; }
		bool Export(EExport What) override
		{
			Runs = What;
			Now = {FExportState::EStage::Runs, 45};
			return true;
		}
		void StopExport() override { Now = {}; }
		FExportState State(EExport What) const override { return Runs == What ? Now : FExportState(); }

		std::vector<std::string> There{"Better @(1) Pictures", "Voices"}, Opened;
		EExport Runs = EExport::Count;
		FExportState Now;
		int32 Looks = 0;
	};
}

TEST_CASE("The mods' page among the title's options switches them, for which the game is opened anew, and exports", "[Games][GameData][Title][Options][Mods]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("OptionsMods");
	FGameSaves Saves(Folder.Path);
	FTestMods Mods;
	FRoundWalk Walk = AtOptions(Found, Saves);
	Walk.Scene->SetGameMods(&Mods);
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return !Title(Walk).IsTaken() && !Title(Walk).Items().empty(); }, 200));
	CHECK_FALSE(Walk.Scene->LeftFor());
	Walk.Run(4);
	Take(Walk, ETitleItem::Options);
	REQUIRE(Walk.Until([&] { return Walk.Screens().OptionsMenu.Running(); }, 200));
	// Eleven items under the title, the last of them clear of the help at the foot.
	Walk.Run(1);
	std::vector<float> Lines;
	constexpr int32 MenuView = 61;
	for (const Presentation::FTextDrawItem& Text : TextsOf(Walk.Frame, MenuView)) { Lines.push_back(Text.World.Rows[3][1]); }
	std::ranges::sort(Lines);
	Lines.erase(std::unique(Lines.begin(), Lines.end(), [](float A, float B) { return std::abs(A - B) < 8.0f; }), Lines.end());
	REQUIRE(Lines.size() == 12);
	constexpr float ItemHeight = 30.0f;
	CHECK(Lines[11] - Lines[1] == Catch::Approx(9.25f * ItemHeight));
	TakeOption(Walk, ModsItem);
	const FModsScreen& Screen = *Walk.Screens().ModsPage;
	CHECK(Screen.Title().Line == PortLine::Mods);
	CHECK(Mods.Looks == 1);
	const auto Shown = [&Screen](int32 Place) { return PortLineIn(ELanguage::English, Screen.Value(Place).Line); };
	REQUIRE(Screen.ItemCount() == 2 + static_cast<int32>(EExport::Count));
	CHECK(Shown(0) == "On");
	CHECK(Shown(1) == "On");
	CHECK(Screen.Help() == PortLine::ModHelp);

	// The second switched off, on and off again.
	Press(Walk, MenuDown);
	Press(Walk, MenuLeft);
	CHECK(Shown(1) == "Off");
	CHECK(Options(Walk).Port.ModsOff == std::vector<std::string>{"Voices"});
	Press(Walk, MenuRight);
	CHECK(Options(Walk).Port.ModsOff.empty());
	Press(Walk, MenuLeft);

	// The first export begun and ended; another done.
	Press(Walk, MenuDown);
	REQUIRE(Screen.ExportAt(Screen.Choice()) == EExport::Pictures);
	CHECK(Screen.Help() == PortLine::ExportHelp);
	CHECK(Screen.Value(2).Shown == FListValue::EShown::Nothing);
	Press(Walk, MenuConfirm);
	CHECK(Mods.Runs == EExport::Pictures);
	CHECK(Shown(2) == "45%");
	CHECK(Screen.Help() == PortLine::ExportRunsHelp);
	Press(Walk, MenuConfirm);
	CHECK(Screen.Value(2).Shown == FListValue::EShown::Nothing);
	Press(Walk, MenuDown, 3);
	Press(Walk, MenuConfirm);
	CHECK(Mods.Runs == EExport::Texts);
	Mods.Now = {FExportState::EStage::Done, 100};
	CHECK(Shown(5) == "Done");
	CHECK(Screen.Help() == PortLine::ExportDoneHelp);

	// The page left, then the options: the title is to be opened anew, with what was chosen kept.
	Walk.Run(1, {MenuCancel});
	REQUIRE(ComesBack(Walk));
	CHECK_FALSE(Walk.Scene->LeftFor());
	Walk.Run(2);
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return Walk.Scene->LeftFor().has_value(); }, 200));
	CHECK(*Walk.Scene->LeftFor() == ELeftFor::Refined);
	CHECK(Saves.Options().Port.ModsOff == std::vector<std::string>{"Voices"});
}

TEST_CASE("On a device whose folders the player cannot reach the mods' page adds those they pick and deletes one", "[Games][GameData][Title][Options][Mods]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("OptionsPickedMods");
	FGameSaves Saves(Folder.Path);
	FTestMods Mods;
	FTestWindow Window;
	Window.bHasFrame = false;
	Mods.There.clear();
	FRoundWalk Walk = AtTitle(Found, Saves);
	Walk.Scene->SetGameMods(&Mods);
	Walk.Scene->SetGameWindow(&Window);
	ToMenu(Walk);
	Take(Walk, ETitleItem::Options);
	REQUIRE(Walk.Until([&] { return Walk.Screens().OptionsMenu.Running(); }, 200));
	while (Walk.Screens().OptionsMenu.Choice() != ModsItem) { Press(Walk, MenuDown); }
	CHECK(Walk.Screens().OptionsMenu.Help() == PortLine::AddModsHelp);
	TakeOption(Walk, ModsItem);
	const FModsScreen& Screen = *Walk.Screens().ModsPage;
	REQUIRE(Screen.ItemCount() == 1);
	CHECK(Screen.Help() == PortLine::AddModHelp);
	// With nothing picked there still is none.
	Press(Walk, MenuConfirm);
	CHECK(Window.Dialogs.Picks == 1);
	Window.Dialogs.Chosen.emplace();
	Walk.Run(3);
	REQUIRE(Screen.ItemCount() == 1);

	Press(Walk, MenuConfirm);
	CHECK(Window.Dialogs.Picks == 2);
	Window.Dialogs.Chosen = std::vector{FGivenFile{"One", MakeHeldSource({1})}, FGivenFile{"none", nullptr}, FGivenFile{"Two", MakeHeldSource({1})}};
	REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Waits(); }, 60));
	CHECK(Walk.Screens().Message.Message() == PortLine::NoModPicked);
	Walk.Run(60);
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Gone(); }, 120));
	Walk.Run(3);
	REQUIRE(Screen.ItemCount() == 3);
	CHECK(Screen.Choice() == 2);

	// One switched off, then deleted once that is meant.
	Press(Walk, MenuUp);
	CHECK(Screen.Help() == PortLine::AddedModHelp);
	Press(Walk, MenuLeft);
	CHECK(Options(Walk).Port.ModsOff == std::vector<std::string>{"Two"});
	for (const auto& [Answer, Left] : {std::pair{FQuestionDialog::EAnswer::No, 3}, {FQuestionDialog::EAnswer::Yes, 2}})
	{
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 60));
		CHECK(Walk.Screens().Question.Message() == PortLine::AsksToDeleteMod);
		Walk.Answer(Answer);
		REQUIRE(Walk.Until([&] { return Walk.Screens().Question.Closed(); }, 120));
		Walk.Run(3);
		CHECK(Screen.ItemCount() == Left);
	}
	CHECK(Mods.There == std::vector<std::string>{"One"});
	CHECK(Screen.Running());
}

TEST_CASE("Without a mod the page tells where one is put", "[Games][GameData][Title][Options][Mods]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("OptionsNoMods");
	FGameSaves Saves(Folder.Path);
	FTestMods Mods;
	Mods.There.clear();
	FRoundWalk Walk = AtTitle(Found, Saves);
	Walk.Scene->SetGameMods(&Mods);
	ToMenu(Walk);
	Take(Walk, ETitleItem::Options);
	REQUIRE(Walk.Until([&] { return Walk.Screens().OptionsMenu.Running(); }, 200));
	TakeOption(Walk, ModsItem);
	const FModsScreen& Screen = *Walk.Screens().ModsPage;
	CHECK(Screen.ItemCount() == 1 + static_cast<int32>(EExport::Count));
	CHECK(Screen.Help() == PortLine::NoModsHelp);
	CHECK(Screen.Value(0).Shown == FListValue::EShown::Nothing);
	Press(Walk, MenuLeft);
	Press(Walk, MenuConfirm);
	CHECK(Screen.Running());
	CHECK(Mods.Runs == EExport::Count);
}

TEST_CASE("The port's fixes are all in, none or chosen one by one, and the Balance page's rows by themselves", "[Options]")
{
	// As a new game has them the options give what the settings start at.
	const FCombatSettings AsMade;
	FCombatSettings Settings;
	Settings.TakePortOptions();
	const auto FixesOf = [](const FCombatSettings& Of)
	{
		return std::tuple(Of.GuaranteedDrops, Of.CasterHealing, Of.ChargeTarget, Of.BerserkVoid, Of.FlameRoad, Of.HomingChains,
			Of.AccessoryRise, Of.ShotLuck, Of.WarriorBarehand, Of.SalamanderLimit, Of.MealBlessing, Of.MarchTime, Of.LeftThings,
			Of.RetrySparks, Of.BalorBallLayer);
	};
	const auto BalanceOf = [](const FCombatSettings& Of)
	{
		const FBalanceSettings& Rows = Of.Balance;
		return std::tuple(Rows.UnlimitedAmmo, Rows.VelvetAirPillars, Rows.CurseLeftover, Rows.FruitTime, Rows.OdetteSummons,
			Rows.BeholderBeam, Rows.SorsalSwords, Rows.DrunkDash, Rows.OswaldFireWave, Rows.DropBonuses);
	};
	CHECK(FixesOf(Settings) == FixesOf(AsMade));
	CHECK(BalanceOf(Settings) == BalanceOf(AsMade));

	// None of the fixes: the Balance page's rows stay as they are chosen.
	Settings.Options.Port.Fixes = EFixesPreset::Original;
	Settings.TakePortOptions();
	CHECK(FixesOf(Settings) == std::tuple(EGuaranteedDrops::OriginalOdds, ECasterHealing::Original, EChargeTarget::Original,
		EBerserkVoid::Original, EFlameRoad::Original, EHomingChains::Original, EAccessoryRise::Original, EShotLuck::Original,
		EWarriorBarehand::Original, ESalamanderLimit::Original, EMealBlessing::Original, EMarchTime::Original, ELeftThings::Original,
		ERetrySparks::Original, EBalorBallLayer::Original));
	CHECK(BalanceOf(Settings) == BalanceOf(AsMade));
	Settings.Options.Port.Balance.flip();
	Settings.TakePortOptions();
	CHECK(BalanceOf(Settings) == std::tuple(EUnlimitedAmmo::Original, EVelvetAirPillars::Original, ECurseLeftover::Original,
		EFruitTime::Original, EOdetteSummons::Original, EBeholderBeam::Straight, ESorsalSwords::Seeking, EDrunkDash::Original,
		EOswaldFireWave::Original, EDropBonuses::Original));

	// Those chosen count only under Custom.
	FPortOptions& Port = Settings.Options.Port;
	Port.CustomFixes.reset().set(static_cast<std::size_t>(EPortFix::FlameRoad));
	CHECK_FALSE(Port.Mends(EPortFix::FlameRoad));
	Port.Fixes = EFixesPreset::PortEnhancements;
	CHECK(Port.Mends(EPortFix::ShotLuck));
	Port.Fixes = EFixesPreset::Custom;
	Settings.TakePortOptions();
	CHECK(Settings.FlameRoad == EFlameRoad::Larger);
	CHECK(Settings.ShotLuck == EShotLuck::Original);
}

TEST_CASE("The title bears the port's mark, which tells of a newer version, and its options have a page of it", "[Games][GameData][Title][Options][Updates]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("OptionsUpdates");
	FGameSaves Saves(Folder.Path);
	FTestWeb Web;
	FUpdateCheck Check(&Web, "0.1.0", [](const std::string&) {});
	FRoundWalk Walk = AtTitle(Found, Saves);
	Walk.Scene->SetGameUpdates(&Check);
	constexpr int32 TitleView = 61;
	const auto Tells = [&](std::string_view Words) { return CountTexts(Walk.Frame, TitleView, Words, EGameFont::A, EReleaseId::PlayStation4Europe) != 0; };
	ToMenu(Walk);
	Walk.Run(40);
	CHECK(Tells("0.1.0"));
	// Over it lies what the menu goes dark by as an item is taken.
	CHECK(std::holds_alternative<Presentation::FSpriteDrawItem>(Walk.Frame.Views()[TitleView].Items.back()));
	Check.Ask();
	Web.Answer = {200, "{\"tag_name\": \"v0.2.0\"}"};
	Check.Follow();
	Walk.Run(2);
	CHECK_FALSE(Tells("0.1.0"));
	CHECK(Tells("Update Available  0.2.0"));

	// The options name it at their end, here without mods before it.
	Take(Walk, ETitleItem::Options);
	REQUIRE(Walk.Until([&] { return Walk.Screens().OptionsMenu.Running(); }, 200));
	Walk.Run(2);
	CHECK(Tells("Update Available"));
	const int32 UpdatesItem = Walk.Screens().OptionsMenu.Rows() - 1;
	TakeOption(Walk, UpdatesItem);
	const FUpdatesScreen& Screen = *Walk.Screens().UpdatesPage;
	CHECK(Screen.Title().Line == PortLine::Updates);
	CHECK(Screen.ItemCount() == 3);
	Press(Walk, MenuConfirm);
	CHECK(Web.Opened == std::vector<std::string>{std::string(FUpdateCheck::PageAddress)});
	CHECK(Web.Asked.size() == 1);
	Press(Walk, MenuDown);
	Press(Walk, MenuLeft);
	CHECK_FALSE(Options(Walk).Port.bAsksForUpdates);
	Walk.Run(1, {MenuCancel});
	REQUIRE(ComesBack(Walk));
	CHECK(Walk.Screens().OptionsMenu.Choice() == UpdatesItem);
	Walk.Run(2);
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return !Title(Walk).IsTaken() && !Title(Walk).Items().empty(); }, 200));
	CHECK_FALSE(Saves.Options().Port.bAsksForUpdates);
}

TEST_CASE("The port's names stand in their bars and its values between their arrows, in every language", "[Options]")
{
	const auto WidthOf = [](const FLettering& Letters, std::string Words, EGameFont Font)
	{
		const FGameFontTables& Tables = Letters.Font(Font);
		FTextSettings Settings;
		Settings.Layout = &Tables.Layout;
		Settings.Drawing = &Tables.Drawing;
		Settings.Flags = ETextFlags::Proportional | ETextFlags::KeepFullStop | ETextFlags::StartRevealed;
		Settings.Decoding = ETextDecoding::Utf8;
		Settings.WidthFactor = Letters.Width();
		Settings.Style.Spacing = 1.0f;
		return LayOutText(Words, Settings).Width;
	};
	// A bar between its studs at the scale of an item's words; two arrows beside a value at theirs; the screen for a help's lines.
	constexpr float InBar = 540.0f, BetweenArrows = 270.0f, OnScreen = 1000.0f;
	const auto IsValue = [](int32 Line)
	{
		using namespace PortLine;
		return (PortLine::FirstLanguage <= Line && Line < Display) || (FirstWindowMode <= Line && Line < WindowSize) || (FirstGraphicsApi <= Line && Line < PausesInBackground) || (AnyStyle <= Line && Line <= Keyboard - 1)
			|| Line == StrikeKey || Line == StrikeButton || Line == Off || Line == On || (UsualHud <= Line && Line <= ScreenHud) || (FirstStylePreset <= Line && Line < InterfaceStyle) || Line == InArmour || Line == InDress
			|| (FirstTrophyStyle <= Line && Line < Vibration) || Line == NinetySeconds || Line == TwoMinutes || Line == SlowedDrain || Line == FullDrain || (FirstRewardRate <= Line && Line < ItemStacks) || (FirstItemStacks <= Line && Line < Fixes)
			|| (FirstUpdateState <= Line && Line < PortSettings && Line != AchievementUnlocked) || Line == PortEnhancements || Line == AsTheOriginal || Line == Custom || Line == Original || Line == Fixed;
	};
	const auto StandIn = [&](const FLettering& Letters, ELanguage Language)
	{
		for (int32 Line = PortLine::First; Line < PortLine::End; ++Line)
		{
			const std::string Words(PortLineIn(Language, Line)), English(PortLineIn(ELanguage::English, Line));
			const bool bHelp = English.find('\n') != std::string::npos || English.ends_with('.') || English.ends_with('?');
			CAPTURE(static_cast<int32>(Language), Words);
			if (bHelp && Line != PortLine::StrikeKey)
			{
				CHECK(WidthOf(Letters, Words, EGameFont::B) <= OnScreen);
				continue;
			}
			CHECK(WidthOf(Letters, Words, EGameFont::A) <= (IsValue(Line) ? BetweenArrows : InBar));
		}
	};
	for (const ELanguage Language : ReleaseLanguages(EReleaseId::PlayStation4Europe)) { StandIn(EReleaseId::PlayStation4Europe, Language); }
	if (const auto Japanese = FindTestRelease(EReleaseId::PlayStation4Japan)) { StandIn(Japanese->Letters, ELanguage::Japanese); }
	if (const auto HongKong = FindTestRelease(EReleaseId::PlayStation4HongKong)) { StandIn(HongKong->Letters, ELanguage::Chinese); }
}

TEST_CASE("Every line of the port's own is there", "[Options]")
{
	for (int32 Line = PortLine::First; Line < PortLine::End; ++Line)
	{
		CAPTURE(Line);
		for (int32 Each = 0; Each < LanguageCount; ++Each)
		{
			const std::string_view Words = PortLineIn(static_cast<ELanguage>(Each), Line);
			CHECK_FALSE(Words.empty());
			CHECK(std::ranges::count(Words, '@') == std::ranges::count(PortLineIn(ELanguage::English, Line), '@'));
		}
	}
	CHECK(PortLineIn(ELanguage::German, PortLine::FirstLanguage + static_cast<int32>(ELanguage::German)) == "Deutsch");
	CHECK(PortLineIn(ELanguage::Spanish, PortLine::On) == "S\xC3\xAD");
	CHECK(PortLineIn(ELanguage::Chinese, PortLine::FirstLanguage + static_cast<int32>(ELanguage::Chinese)) == "\xE4\xB8\xAD\xE6\x96\x87");
	// "Leventhan's Attacks" and "Play in a window": its first lines and its last are at their numbers.
	CHECK(PortLineIn(ELanguage::Chinese, PortLine::NameOf(EPortBalance::LeavanthanPause)).starts_with("\xE9\x9B\xB7"));
	CHECK(PortLineIn(ELanguage::Chinese, PortLine::WindowModeHelp).find("Alt+Enter") != std::string_view::npos);
	CHECK(PortLineIn(ELanguage::German, PortLine::NameOf(EPortBalance::LeavanthanPause)) == "Leviathans Angriffe");
	CHECK(PortLineIn(ELanguage::English, PortLine::End).empty());
	for (int32 Line = KeyLine::First; Line < KeyLine::End; ++Line)
	{
		CHECK_FALSE(PortLineIn(ELanguage::English, Line).empty());
	}
	CHECK(PortLineIn(ELanguage::English, KeyLine::End).empty());
	for (int32 Line = ButtonLine::First; Line < ButtonLine::End; ++Line)
	{
		CHECK_FALSE(PortLineIn(ELanguage::English, Line).empty());
	}
	CHECK(PortLineIn(ELanguage::English, ButtonLine::End).empty());
	CHECK(PortLineIn(ELanguage::English, PortLine::FirstStyle + static_cast<int32>(EButtonStyle::Keyboard)) == "Keyboard");
	CHECK(PortLineIn(ELanguage::English, PortLine::FirstControl + static_cast<int32>(PadControl::RightStickRight)) == "Right Stick Right");
	CHECK(PortLineIn(ELanguage::English, PortLine::HelpOf(EPortBalance::OswaldFireWave)).starts_with("Oswald as an enemy"));
	CHECK(PortLineIn(ELanguage::English, PortLine::NameOf(EPortFix::WinterhornSpeech)) == "Mercedes in Winterhorn");
}

TEST_CASE("Another language is gone on with from the title, begun anew in it, and the port's lines are in it too", "[Games][GameData][Title][Options]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("OptionsLanguage");
	FGameSaves Saves(Folder.Path);
	FRoundWalk Walk = AtOptions(Found, Saves);
	TakeOption(Walk, WindowItem);
	const FWindowScreen& Screen = *Walk.Screens().WindowSettings;
	CHECK(Screen.Help() == PortLine::LanguageHelp);
	CHECK(static_cast<std::size_t>(Screen.Value(0).Count) == FoundLanguages(Found).size() + Found.Elsewhere.size());
	CHECK(Screen.Value(0).Line == PortLine::FirstLanguage + static_cast<int32>(ELanguage::English));
	// To and fro it is none but its own, and there is nothing to be begun anew for.
	Press(Walk, MenuRight, 2);
	CHECK(Options(Walk).Port.Language == ELanguage::German);
	Press(Walk, MenuLeft, 2);
	Press(Walk, MenuCancel);
	REQUIRE(ComesBack(Walk));
	Press(Walk, MenuCancel);
	REQUIRE(Walk.Until([&] { return Walk.Screens().OptionsMenu.Closed(); }, 120));
	Walk.Run(5);
	CHECK_FALSE(Walk.Scene->LeftFor());

	Take(Walk, ETitleItem::Options);
	REQUIRE(Walk.Until([&] { return Walk.Screens().OptionsMenu.Running(); }, 200));
	TakeOption(Walk, WindowItem);
	Press(Walk, MenuRight, 2);
	Press(Walk, MenuCancel);
	REQUIRE(ComesBack(Walk));
	Walk.Run(5);
	CHECK_FALSE(Walk.Scene->LeftFor());
	Press(Walk, MenuCancel);
	REQUIRE(Walk.Until([&] { return Walk.Scene->LeftFor().has_value(); }, 120));
	CHECK(Walk.Scene->LeftFor() == ELeftFor::Refined);
	CHECK(Saves.Options().Port.Language == ELanguage::German);

	// The computer's own is taken only while none is chosen; one the copy has not got gives way to English.
	CHECK(LanguageToPlay(Found, Saves.Options().Port.Language, "fr-FR") == ELanguage::German);
	CHECK(LanguageToPlay(Found, {}, "fr-FR") == ELanguage::French);
	CHECK(LanguageToPlay(Found, {}, "es") == ELanguage::Spanish);
	CHECK(LanguageToPlay(Found, {}, "ja-JP") == ELanguage::English);
	CHECK(LanguageToPlay(Found, {}, "pl") == ELanguage::English);
	FFoundRelease Part = Found;
	std::erase_if(Part.Archives, [](const FFoundArchive& Each) { return Each.Role.Language == ELanguage::Italian && Each.Role.Set == EArchiveSet::Classic; });
	CHECK(FoundLanguages(Found).size() == 5);
	CHECK(FoundLanguages(Part).size() == 4);
	CHECK(LanguageToPlay(Part, ELanguage::Italian, "de-AT") == ELanguage::English);
}

TEST_CASE("The enemies the port's lines name are called as the game calls them", "[Games][GameData][Options]")
{
	PSYPHER_REQUIRE_RELEASE(Europe, EReleaseId::PlayStation4Europe);
	struct FCalled
	{
		int32 Line, Type, Variant;
		/** Only in English does the line have the name to the letter. */
		bool bBent = false;
	};
	constexpr std::array Called{FCalled{PortLine::NameOf(EPortBalance::BeholderBeam), FWizardEye::Type, 1},
		FCalled{PortLine::NameOf(EPortBalance::SorsalSwords), FMage::Type, 1}, FCalled{PortLine::NameOf(EPortBalance::DrunkDash), FBrigand::Type, 0},
		FCalled{PortLine::NameOf(EPortFix::SalamanderLimit), FSalamander::Type, FSalamander::Larger, true},
		FCalled{PortLine::NameOf(EPortFix::ElfHealing), FElfCaster::Type, 0, true}};
	for (int32 Each = 0; Each < LanguageCount; ++Each)
	{
		const ELanguage Language = static_cast<ELanguage>(Each);
		// How the Chinese game calls them is not known yet.
		const std::optional<FFoundRelease> Own = Language != ELanguage::Chinese ? ReleaseIn(Language, Europe) : std::nullopt;
		if (!Own) { continue; }
		auto Files = FGameFiles::Open(*Own, Language);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		const auto Names = Files->ReadMessages("msgsheet/ObjName.fms");
		REQUIRE(Names);
		for (const FCalled& Is : Called)
		{
			const FActorSpawnProperties* const Row = RefinedActorSpawnProperties(Is.Type, Is.Variant);
			REQUIRE(Row != nullptr);
			std::string Name = (*Names)[static_cast<std::size_t>(Row->Name)];
			std::erase(Name, '\n');
			if (Language == ELanguage::German || (Is.bBent && Language != ELanguage::English)) { continue; }
			CAPTURE(Each, Name, PortLineIn(Language, Is.Line));
			CHECK(PortLineIn(Language, Is.Line).find(Name) != std::string_view::npos);
		}
	}
}

TEST_CASE("The port's lists over the title: what is chosen is the game's at once and kept as the list closes", "[Games][GameData][Title][Options]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America})
	{
		PSYPHER_REQUIRE_RELEASE(Found, Id);
		const FSavesFolder Folder("OptionsPort");
		FGameSaves Saves(Folder.Path);
		FRoundWalk Walk = AtOptions(Found, Saves);
		TakeOption(Walk, EnhancementsItem);
		const FPortOptionsScreen& Screen = *Walk.Screens().PortOptions;
		using EItem = FPortItem::EKind;
		const auto Place = [&Screen](EItem Kind)
		{
			int32 At = 0;
			while (Screen.ItemAt(At).Kind != Kind)
			{
				++At;
			}
			return At;
		};
		const auto GoTo = [&](int32 At)
		{
			while (Screen.Choice() != At)
			{
				Press(Walk, MenuDown);
			}
		};
		const int32 Short = Screen.ItemCount();
		CHECK(Screen.ItemAt(Short - 1).Kind == EItem::Defaults);

		// Those of the picture, on until they are turned off.
		for (const auto& [Kind, Choice] : {std::pair{EItem::WideView, &FPortOptions::bWideView}, {EItem::SmoothMotion, &FPortOptions::bSmoothMotion},
			{EItem::SmoothCamera, &FPortOptions::bSmoothCamera},
			{EItem::SharpArt, &FPortOptions::bSharpArt}})
		{
			GoTo(Place(Kind));
			CHECK(Options(Walk).Port.*Choice);
			Press(Walk, MenuLeft);
			CHECK_FALSE(Options(Walk).Port.*Choice);
			Press(Walk, MenuRight);
			CHECK(Options(Walk).Port.*Choice);
		}

		// Nothing shakes until it is asked for.
		GoTo(Place(EItem::Vibration));
		CHECK_FALSE(Options(Walk).Port.bVibration);
		Press(Walk, MenuRight);
		CHECK(Options(Walk).Port.bVibration);
		Press(Walk, MenuLeft);
		CHECK_FALSE(Options(Walk).Port.bVibration);

		// The gauges stand where the original has them until they are sent farther out.
		GoTo(Place(EItem::HudArea));
		for (const auto& [Key, Area] : {std::pair{MenuLeft, EHudArea::Usual}, {MenuRight, EHudArea::Ultrawide}, {MenuRight, EHudArea::Screen},
			{MenuRight, EHudArea::Screen}, {MenuLeft, EHudArea::Ultrawide}})
		{
			Press(Walk, Key);
			CHECK(Options(Walk).Port.HudArea == Area);
		}

		// The gauges and the music are the mode's own, one mode's, or each chosen by itself, in rows of their own.
		GoTo(Place(EItem::Style));
		CHECK(Options(Walk).Port.InterfaceStyle() == EStyle::OfMode);
		for (const EStyle Both : {EStyle::Refined, EStyle::Classic})
		{
			Press(Walk, MenuRight);
			CHECK(Options(Walk).Port.InterfaceStyle() == Both);
			CHECK(Options(Walk).Port.MusicStyle() == Both);
			CHECK(Screen.ItemCount() == Short);
		}
		Press(Walk, MenuRight);
		CHECK(Options(Walk).Port.Style == EStylePreset::Custom);
		CHECK(Screen.ItemCount() == Short + 2);
		GoTo(Place(EItem::InterfaceStyle));
		Press(Walk, MenuRight);
		CHECK(Options(Walk).Port.InterfaceStyle() == EStyle::Refined);
		CHECK(Options(Walk).Port.MusicStyle() == EStyle::OfMode);
		GoTo(Place(EItem::MusicStyle));
		Press(Walk, MenuRight);
		Press(Walk, MenuRight);
		CHECK(Options(Walk).Port.InterfaceStyle() == EStyle::Refined);
		CHECK(Options(Walk).Port.MusicStyle() == EStyle::Classic);
		GoTo(Place(EItem::Style));
		Press(Walk, MenuLeft, 3);
		CHECK(Options(Walk).Port.InterfaceStyle() == EStyle::OfMode);
		CHECK(Options(Walk).Port.MusicStyle() == EStyle::OfMode);
		CHECK(Screen.ItemCount() == Short);

		// A page that names bosses and the like opens once its warning is answered with yes.
		const auto Warned = [&](const FPortOptionsScreen& Of, EItem Item, FQuestionDialog::EAnswer Answer)
		{
			while (Of.ItemAt(Of.Choice()).Kind != Item)
			{
				Press(Walk, MenuDown);
			}
			CHECK(Of.Help() == PortLine::CharactersHelp);
			CHECK(Of.Value(Of.Choice()).Shown == FListValue::EShown::Nothing);
			Press(Walk, MenuConfirm);
			REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 60));
			CHECK(Walk.Screens().Question.Message() == PortLine::AsksToTellAhead);
			Walk.Answer(Answer);
			REQUIRE(Walk.Until([&] { return !Walk.AsksByQuestion(); }, 120));
			Walk.Run(60);
		};

		// The fixes: none, then one by one, on a page of their own behind the warning. Nothing on the way there names anyone.
		GoTo(Place(EItem::Fixes));
		CHECK(Walk.Objects().Settings.ShotLuck == EShotLuck::Full);
		Press(Walk, MenuRight);
		CHECK(Walk.Objects().Settings.ShotLuck == EShotLuck::Original);
		CHECK(Screen.ItemCount() == Short);
		Press(Walk, MenuRight, 2);
		CHECK(Walk.Objects().Settings.ShotLuck == EShotLuck::Full);
		CHECK(Screen.ItemCount() == Short + 1);
		CHECK(Screen.ItemsShown() == std::min(Short + 1, Screen.Rows()));
		CHECK(Screen.Choice() == Place(EItem::Fixes));
		REQUIRE(Walk.Until([&] { return Screen.Item(Screen.ItemsShown() - 1).WordsShown(); }, 60));
		for (int32 At = 0; At < Screen.ItemCount(); ++At)
		{
			CHECK(Screen.ItemAt(At).Kind != EItem::Fix);
			CHECK(Screen.ItemAt(At).Kind != EItem::BelialTime);
		}
		Warned(Screen, EItem::FixList, FQuestionDialog::EAnswer::No);
		CHECK(Screen.Kind() == FPortOptionsScreen::EKind::Enhancements);
		Warned(Screen, EItem::FixList, FQuestionDialog::EAnswer::Yes);
		CHECK(Screen.Kind() == FPortOptionsScreen::EKind::FixList);
		CHECK(Screen.Title().Line == PortLine::FixList);
		CHECK(Screen.ItemCount() == static_cast<int32>(EPortFix::Count) + 1);
		CHECK(Screen.Choice() == 0);
		GoTo(Place(EItem::Fix) + static_cast<int32>(EPortFix::ShotLuck));
		CHECK(Screen.Help() == PortLine::HelpOf(EPortFix::ShotLuck));
		Press(Walk, MenuLeft);
		CHECK(Walk.Objects().Settings.ShotLuck == EShotLuck::Original);
		CHECK(Walk.Objects().Settings.FlameRoad == EFlameRoad::Larger);
		// Its last item mends them all again; cancel goes back to the page it was opened from.
		GoTo(Place(EItem::Defaults));
		Press(Walk, MenuConfirm);
		CHECK(Walk.Objects().Settings.ShotLuck == EShotLuck::Full);
		CHECK(Options(Walk).Port.Fixes == EFixesPreset::Custom);
		GoTo(Place(EItem::Fix) + static_cast<int32>(EPortFix::ShotLuck));
		Press(Walk, MenuLeft);
		Press(Walk, MenuCancel);
		Walk.Run(60);
		CHECK(Screen.Kind() == FPortOptionsScreen::EKind::Enhancements);
		CHECK(Screen.ItemAt(Screen.Choice()).Kind == EItem::FixList);
		Walk.Run(1, {MenuCancel});
		REQUIRE(ComesBack(Walk));
		const FPortOptions Kept = FGameSaves(Folder.Path).Options().Port;
		CHECK(Kept == Options(Walk).Port);
		CHECK_FALSE(Kept.Mends(EPortFix::ShotLuck));

		// The Balance page: each row by itself, none of them naming anyone.
		TakeOption(Walk, BalanceItem);
		const FPortOptionsScreen& Page = *Walk.Screens().PortOptions;
		CHECK(Page.Title().Line == PortLine::Balance);
		for (int32 Row = 0; Row < Page.ItemCount(); ++Row)
		{
			CHECK((Page.ItemAt(Row).Kind != EItem::Balance || !TellsAhead(Page.ItemAt(Row).Balance)));
		}
		CHECK(Page.ItemCount() == 13);

		// First how much she is given: as in the original until it is chosen, up to four times as much.
		const FRewardRates& Rewards = Walk.Objects().Settings.Options.Port.Rewards;
		CHECK(Rewards == FRewardRates());
		REQUIRE(Page.ItemAt(Page.Choice()).Kind == EItem::Reward);
		CHECK(Page.Help() == PortLine::HelpOf(EReward::Experience));
		Press(Walk, MenuRight, 6);
		CHECK(Rewards.Of(EReward::Experience) == ERewardRate::Quadruple);
		Press(Walk, MenuDown, 3);
		CHECK(Page.Help() == PortLine::HelpOf(EReward::Coins));
		Press(Walk, MenuRight);
		CHECK(Rewards.Of(EReward::Coins) == ERewardRate::Double);
		CHECK(Rewards.Of(EReward::Money) == ERewardRate::Original);
		while (Page.ItemAt(Page.Choice()).Kind != EItem::Balance)
		{
			Press(Walk, MenuDown);
		}
		Press(Walk, MenuLeft);
		CHECK(Walk.Objects().Settings.Balance.CurseLeftover == ECurseLeftover::Original);

		// How many of an item share a place in a bag: each its own until it is chosen.
		while (Page.ItemAt(Page.Choice()).Kind != EItem::ItemStacks)
		{
			Press(Walk, MenuDown);
		}
		CHECK(Page.Help() == PortLine::ItemStacksHelp);
		CHECK(Page.Value(Page.Choice()).Line == PortLine::FirstItemStacks);
		CHECK(Walk.Objects().Settings.Balance.ItemsTogether == 1);
		Press(Walk, MenuRight);
		CHECK(Walk.Objects().Settings.Balance.ItemsTogether == 9);
		Press(Walk, MenuRight, 2);
		CHECK(Walk.Objects().Settings.Balance.ItemsTogether == 99);

		// Classic's bags have a row of their own, which leaves these alone.
		Press(Walk, MenuDown);
		REQUIRE(Page.ItemAt(Page.Choice()).Kind == EItem::ClassicStacks);
		CHECK(Page.Help() == PortLine::ClassicStacksHelp);
		CHECK(Page.Value(Page.Choice()).Line == PortLine::FirstItemStacks);
		Press(Walk, MenuRight);
		CHECK(Options(Walk).Port.ClassicStacks == EItemStacks::Nine);
		CHECK(Options(Walk).Port.ItemStacks == EItemStacks::NinetyNine);

		// Those that do are behind a warning: answered no, it stays shut.
		Warned(Page, EItem::Characters, FQuestionDialog::EAnswer::No);
		CHECK(Page.Kind() == FPortOptionsScreen::EKind::Balance);
		Warned(Page, EItem::Characters, FQuestionDialog::EAnswer::Yes);
		CHECK(Page.Kind() == FPortOptionsScreen::EKind::Characters);
		CHECK(Page.Title().Line == PortLine::Characters);
		CHECK(Page.Title().WordsShown());
		CHECK(Page.Item(Page.ItemsShown() - 1).WordsShown());
		CHECK(Page.ItemCount() == static_cast<int32>(EPortBalance::Count) - 3 + 3);

		// Belial's time and the berserk in a lesson are the release's own until one is chosen.
		const int32 OwnTime = Id == EReleaseId::PlayStation4Europe ? 1 : 0;
		const auto TurnBelial = [&]
		{
			while (Page.ItemAt(Page.Choice()).Kind != EItem::BelialTime)
			{
				Press(Walk, MenuDown);
			}
			CHECK(Page.Value(Page.Choice()).Value == OwnTime);
			CHECK_FALSE(Options(Walk).Port.BelialTime);
			Press(Walk, OwnTime == 1 ? MenuLeft : MenuRight);
			CHECK(Page.Value(Page.Choice()).Value == 1 - OwnTime);
			CHECK(Options(Walk).Port.BelialTime == static_cast<EBelialScoreTime>(1 - OwnTime));
			Press(Walk, MenuDown);
			REQUIRE(Page.ItemAt(Page.Choice()).Kind == EItem::LessonBerserk);
			CHECK(Page.Help() == PortLine::LessonBerserkHelp);
			CHECK(Page.Value(Page.Choice()).Value == OwnTime);
			CHECK_FALSE(Options(Walk).Port.LessonBerserk);
			Press(Walk, OwnTime == 1 ? MenuLeft : MenuRight);
			CHECK(Options(Walk).Port.LessonBerserk == static_cast<ELessonBerserk>(1 - OwnTime));
		};
		TurnBelial();
		Press(Walk, MenuDown, 2);
		REQUIRE(Page.Choice() == 0);
		Press(Walk, MenuLeft);
		CHECK(Walk.Objects().Settings.Balance.UnlimitedAmmo == EUnlimitedAmmo::Original);
		// Its last item sets back its own rows alone.
		Press(Walk, MenuUp);
		Press(Walk, MenuConfirm);
		CHECK(Walk.Objects().Settings.Balance.UnlimitedAmmo == EUnlimitedAmmo::AnyPower);
		CHECK(Walk.Objects().Settings.Balance.CurseLeftover == ECurseLeftover::Original);
		CHECK(Rewards.Of(EReward::Experience) == ERewardRate::Quadruple);
		TurnBelial();
		Press(Walk, MenuDown);
		Press(Walk, MenuDown);
		Press(Walk, MenuLeft);
		CHECK(Walk.Objects().Settings.Balance.UnlimitedAmmo == EUnlimitedAmmo::Original);

		// Cancel goes back to the page it was opened from, whose last item sets back every row, and nothing but them.
		Press(Walk, MenuCancel);
		Walk.Run(60);
		CHECK(Page.Kind() == FPortOptionsScreen::EKind::Balance);
		CHECK(Page.Running());
		CHECK(Page.ItemAt(Page.Choice()).Kind == EItem::Characters);
		CHECK(Page.ItemsShown() == std::min(Page.ItemCount(), Page.Rows()));
		CHECK(Walk.Objects().Settings.Balance.ItemsTogether == 99);
		Press(Walk, MenuDown);
		Press(Walk, MenuConfirm);
		CHECK(Walk.Objects().Settings.Balance.ItemsTogether == 1);
		CHECK(Rewards == FRewardRates());
		CHECK(Options(Walk).Port.ClassicStacks == EItemStacks::Original);
		CHECK(Walk.Objects().Settings.Balance.UnlimitedAmmo == EUnlimitedAmmo::AnyPower);
		CHECK(Walk.Objects().Settings.Balance.CurseLeftover == ECurseLeftover::CuresOnly);
		CHECK_FALSE(Options(Walk).Port.BelialTime);
		CHECK_FALSE(Options(Walk).Port.LessonBerserk);
		CHECK_FALSE(Options(Walk).Port.Mends(EPortFix::ShotLuck));
		Walk.Run(1, {MenuCancel});
		REQUIRE(ComesBack(Walk));

		// The other's last item sets the rest back, the way to its page gone with Custom; what other pages hold stays.
		Walk.Scene->Objects()->Settings().Options.Port.bPausesInBackground = false;
		Walk.Scene->Objects()->Settings().Options.Port.Balance.reset(static_cast<std::size_t>(EPortBalance::FruitTime));
		FPortOptions Others;
		Others.bPausesInBackground = false;
		Others.Balance.reset(static_cast<std::size_t>(EPortBalance::FruitTime));
		TakeOption(Walk, EnhancementsItem);
		Press(Walk, MenuUp);
		Press(Walk, MenuConfirm);
		CHECK(Walk.Screens().PortOptions->ItemCount() == Short);
		CHECK(Walk.Screens().PortOptions->Choice() == Short - 1);
		CHECK(Options(Walk).Port == Others);
		CHECK(Walk.Objects().Settings.ShotLuck == EShotLuck::Full);
		Walk.Run(1, {MenuCancel});
		REQUIRE(ComesBack(Walk));
	}
}

TEST_CASE("Whose popup tells of a trophy can be chosen where the PS3's is there", "[Games][GameData][Title][Options][Trophies]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("OptionsPopup");
	FGameSaves Saves(Folder.Path);
	FRoundWalk Walk = AtOptions(Found, Saves);
	const auto Has = [&Walk]
	{
		const FPortOptionsScreen& Screen = *Walk.Screens().PortOptions;
		int32 At = Screen.ItemCount() - 1;
		while (0 <= At && Screen.ItemAt(At).Kind != FPortItem::EKind::TrophyStyle)
		{
			--At;
		}
		return At;
	};
	TakeOption(Walk, EnhancementsItem);
	CHECK(Has() == -1);
	Walk.Run(1, {MenuCancel});
	REQUIRE(ComesBack(Walk));
	Walk.Scene->DressNotices(std::make_shared<const Presentation::FNoticeDress>());
	Walk.Run(1);
	TakeOption(Walk, EnhancementsItem);
	const int32 Row = Has();
	REQUIRE(0 <= Row);
	while (Walk.Screens().PortOptions->Choice() != Row)
	{
		Press(Walk, MenuDown);
	}
	Press(Walk, MenuRight);
	CHECK(Options(Walk).Port.TrophyStyle == ETrophyStyle::Psypher);
	// Told of in the port's own from then on, which needs nothing of that dress.
	Walk.Scene->TellTrophy(3);
	Walk.Run(2);
	CHECK(Walk.Scene->TrophyTold() == 3);
}

TEST_CASE("The controls over the title: the button that takes, whose buttons are shown, and a key for the next one struck",
	"[Games][GameData][Title][Options]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America})
	{
		PSYPHER_REQUIRE_RELEASE(Found, Id);
		const FSavesFolder Folder("OptionsControls");
		FGameSaves Saves(Folder.Path);
		FRoundWalk Walk = AtOptions(Found, Saves);
		TakeOption(Walk, ControlsItem);
		const FPortOptionsScreen& Screen = *Walk.Screens().PortOptions;
		using EItem = FPortItem::EKind;
		CHECK(Screen.Title().Line == PortLine::Controls);
		CHECK(Screen.ItemCount() == 5);
		/** A button of the pad, or a key, down for a frame. */
		const auto Strike = [&Walk](std::optional<EPadButton> Button, FKeyNumber Key = NoKey, EButtonStyle Device = EButtonStyle::Xbox)
		{
			FPadState Pad;
			Pad.Device = Device;
			Walk.Play(3, Pad);
			if (Button)
			{
				Options(Walk).Port.PadButtons.Hold(*Button, Pad);
				if (Key == NoKey) { Pad.StruckButton = Button; }
			}
			Pad.Struck = Key;
			Walk.Play(1, Pad);
			Pad = {};
			Pad.Device = Device;
			Walk.Play(3, Pad);
		};

		// Cross takes in both releases until circle is chosen, which takes from the next frame on; and cross cancels.
		CHECK_FALSE(Options(Walk).Port.CrossTakes);
		CHECK(Screen.Value(0).Line == PortLine::CrossTakes);
		Strike(EPadButton::Left);
		CHECK(Options(Walk).Port.CrossTakes == false);
		CHECK(Screen.Value(0).Line == PortLine::CircleTakes);
		CHECK(Options(Walk).Port.Keys.Keys[PadControl::Of(EPadButton::Circle)][1] == KeyNamed("Enter"));
		Walk.Play(1, [] { FPadState Pad; Pad.Hold(EPadButton::Cross); return Pad; }());
		CHECK(Walk.Scene->Objects()->Heard().Pressed(MenuCancel));
		REQUIRE(ComesBack(Walk));
		CHECK(FGameSaves(Folder.Path).Options().Port.CrossTakes == false);
		Strike(EPadButton::Circle);
		REQUIRE(Walk.Until([&] { return Walk.Screens().PortOptions != nullptr && Walk.Screens().PortOptions->Running(); }, 120));
		Walk.Run(3);
		const FPortOptionsScreen& Again = *Walk.Screens().PortOptions;
		CHECK(Again.Title().Line == PortLine::Controls);
		Strike(EPadButton::Right);
		CHECK(Options(Walk).Port.CrossTakes == true);
		CHECK(Options(Walk).Port.Keys == FKeyBindings());

		// Whose buttons: the device's until one is chosen, through every family and no farther.
		Strike(EPadButton::Down);
		CHECK(Again.ItemAt(Again.Choice()).Kind == EItem::ButtonStyle);
		CHECK_FALSE(Options(Walk).Port.ButtonStyle);
		for (std::size_t Style = 0; Style < static_cast<std::size_t>(EButtonStyle::Count); ++Style)
		{
			Strike(EPadButton::Right);
			CHECK(Options(Walk).Port.ButtonStyle == static_cast<EButtonStyle>(Style));
		}
		Strike(EPadButton::Right);
		CHECK(Options(Walk).Port.ButtonStyle == EButtonStyle::Keyboard);

		// The pad's list is behind its item: a button struck changes places with the one that was there, and takes nothing besides.
		Strike(EPadButton::Down);
		CHECK(Again.Help() == PortLine::PadButtonsHelp);
		Strike(EPadButton::Cross);
		Walk.Run(60);
		CHECK(Again.Kind() == FPortOptionsScreen::EKind::PadButtons);
		CHECK(Again.ItemCount() == static_cast<int32>(FPadButtons::Count) + 1);
		for (int32 Downs = 0; Downs < 4; ++Downs) { Strike(EPadButton::Down); }
		CHECK(Again.Value(Again.Choice()).Line == ButtonLine::Of(EPadButton::R1));
		CHECK(Again.Help() == PortLine::PadButtonHelp);
		Strike(EPadButton::Cross);
		CHECK(Again.Value(Again.Choice()).Line == PortLine::StrikeButton);
		CHECK(Again.Help() == PortLine::StrikeButtonHelp);
		Strike(EPadButton::Circle);
		CHECK(Again.Running());
		CHECK(Again.Kind() == FPortOptionsScreen::EKind::PadButtons);
		CHECK(Options(Walk).Port.PadButtons.For(EPadButton::R1) == EPadButton::Circle);
		CHECK(Options(Walk).Port.PadButtons.For(EPadButton::Circle) == EPadButton::R1);
		CHECK(Again.Value(Again.Choice()).Line == ButtonLine::Of(EPadButton::R1));
		// A key that takes or cancels leaves it, and the button now in circle's place cancels.
		Strike(EPadButton::Cross);
		REQUIRE(Again.Value(Again.Choice()).Line == PortLine::StrikeButton);
		Strike(EPadButton::Cross, KeyNamed("SpaceBar"), EButtonStyle::Keyboard);
		CHECK(Again.Value(Again.Choice()).Line == ButtonLine::Of(EPadButton::R1));
		CHECK(Options(Walk).Port.PadButtons.For(EPadButton::R1) == EPadButton::Circle);
		Strike(EPadButton::R1);
		Walk.Run(60);
		CHECK(Again.Kind() == FPortOptionsScreen::EKind::Controls);
		CHECK(Again.ItemAt(Again.Choice()).Kind == EItem::PadButtons);
		CHECK(Options(Walk).Port.PadButtons.Fits());

		// The keyboard's list is behind its item.
		Strike(EPadButton::Down);
		CHECK(Again.Help() == PortLine::KeyboardHelp);
		Strike(EPadButton::Cross);
		Walk.Run(60);
		CHECK(Again.Kind() == FPortOptionsScreen::EKind::Keyboard);
		CHECK(Again.Title().Line == PortLine::Keyboard);
		CHECK(Again.ItemCount() == static_cast<int32>(PadControl::Count) - 2 + 1);
		const std::size_t Up = Again.ItemAt(0).Control;
		CHECK(Up == PadControl::LeftStickUp);
		CHECK(Again.Value(0).Line == KeyLine::Of(Up, false));
		CHECK(Again.Help() == PortLine::KeysHelp);

		// Its first item waits for a key: a button of the pad leaves it, a key is its first then, and takes nothing besides.
		const auto Waits = [&Again] { return Again.Value(Again.Choice()).Line == PortLine::StrikeKey; };
		Strike(EPadButton::Cross);
		CHECK(Waits());
		CHECK(Again.Help() == PortLine::StrikeKeyHelp);
		Strike(EPadButton::R1);
		CHECK_FALSE(Waits());
		CHECK(Again.Running());
		CHECK(Options(Walk).Port.Keys == FKeyBindings());
		Strike(EPadButton::Cross);
		REQUIRE(Waits());
		Strike(std::nullopt, KeyNamed("Z"), EButtonStyle::Keyboard);
		CHECK_FALSE(Waits());
		CHECK(Options(Walk).Port.Keys.Keys[Up] == std::array{KeyNamed("Z"), KeyNamed("W")});
		CHECK(Again.Value(0).Line == KeyLine::Of(Up, true));
		// The key that takes is a key as any other while it waits.
		Strike(EPadButton::Cross);
		Strike(EPadButton::Cross, KeyNamed("SpaceBar"), EButtonStyle::Keyboard);
		CHECK_FALSE(Waits());
		CHECK(Options(Walk).Port.Keys.Keys[Up] == std::array{KeyNamed("SpaceBar"), KeyNamed("Z")});
		CHECK(Options(Walk).Port.Keys.Keys[PadControl::Of(EPadButton::Cross)] == std::array{KeyNamed("Enter"), NoKey});
		CHECK(Options(Walk).Port.Keys.Fits());

		// The button in circle's place goes back to the controls, whose last item sets back the keys and the buttons too.
		Strike(EPadButton::R1);
		Walk.Run(60);
		CHECK(Again.Kind() == FPortOptionsScreen::EKind::Controls);
		CHECK(Again.ItemAt(Again.Choice()).Kind == EItem::Keyboard);
		Strike(EPadButton::Down);
		Strike(EPadButton::Cross);
		CHECK(Options(Walk).Port == FPortOptions());
		// Circle is itself again, and leaves.
		Walk.Play(1, [] { FPadState Pad; Pad.Hold(EPadButton::Circle); return Pad; }());
		REQUIRE(ComesBack(Walk));
		CHECK(FGameSaves(Folder.Path).Options().Port == FPortOptions());
	}
}

#include "Games/GamePlay.h"

#include "Foundation/PathText.h"
#include "Games/ClassicGame.h"
#include "Input/PlayersPad.h"
#include "Simulation/GameOptions.h"
#include "Support/GameFiles.h"
#include "Support/PlayedProgram.h"
#include "Support/TitleWalk.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <chrono>
#include <thread>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr double StepSeconds = 1.0 / 60.0;
	constexpr float WindowShape = 16.0f / 9.0f;

	void Hold(FPlayersPad& Pad, std::initializer_list<EPadButton> Buttons, bool bDown = true)
	{
		for (const EPadButton Button : Buttons)
		{
			bDown ? Pad.Press(Button, EButtonStyle::PlayStation) : Pad.Release(Button);
		}
	}

	constexpr std::initializer_list<EPadButton> Reset = {EPadButton::L1, EPadButton::R1, EPadButton::TouchPad, EPadButton::Options};
}

TEST_CASE("Without a copy of the game nothing is played, and the player is told where one goes", "[Games]")
{
	const FSavesFolder Own("GamePlayNone");
	const std::filesystem::path Games = Own.Path / "Games";
	FTestProgram Program;
	FGamePlay Play(PlayersFolders(Own.Path, Games), Program);
	CHECK_FALSE(Play.Begin());
	CHECK_FALSE(Play.IsPlaying());
	CHECK(Play.Problem().empty());
	CHECK(Play.Notice().find(PathText(Games)) != std::string::npos);
	FPlayersPad Pad;
	Play.Advance(StepSeconds, Pad, WindowShape);
	CHECK(Play.Playing() == nullptr);
	CHECK(Program.Notes.empty());
	CHECK(Program.Shelves == 0);
}

TEST_CASE("A copy whose files the player has picked one by one is played", "[Games]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Own("GamePlayPicked");
	FTestProgram Program;
	Program.Picked = {{"Holiday.jpg", nullptr}, {"Gone.pkg", nullptr}};
	FGamePlay Play(PlayersFolders(Own.Path, Own.Path / "Games"), Program);
	CHECK_FALSE(Play.Begin());
	CHECK(Play.NotPlayed() == std::vector<std::string>{"Holiday.jpg is no file of the game.", "Gone.pkg cannot be opened: it has been moved or deleted."});
	CHECK(Play.Notice().find("Choose files") != std::string::npos);
	CHECK(Play.Notice().find(PathText(Own.Path)) == std::string::npos);

	Program.Picked->clear();
	std::vector<std::filesystem::path> Files;
	for (const FFoundArchive& Each : Found.Archives)
	{
		if (std::ranges::find(Files, Each.Path) == Files.end()) { Files.push_back(Each.Path); }
	}
	for (const std::filesystem::path& Each : Files)
	{
		auto Bytes = OpenFileSource(Each);
		REQUIRE(Bytes);
		Program.Picked->push_back({NameText(Each), std::move(*Bytes)});
	}
	CHECK(Play.Begin());
	CHECK(Play.NotPlayed().empty());
}

TEST_CASE("The newest version is asked for as the game starts, unless the player has it not asked", "[Games][Updates]")
{
	const FSavesFolder Own("GamePlayUpdates");
	const FPlayersFolders Folders = PlayersFolders(Own.Path, Own.Path / "Games");
	FTestProgram Program;
	Program.bHasWeb = true;
	{
		const FGamePlay Play(Folders, Program);
		CHECK(Program.Pages.Asked.size() == 1);
	}
	// A launcher that brings the new versions is not asked past.
	Program.bKeptUpToDate = true;
	{
		const FGamePlay Play(Folders, Program);
		CHECK(Program.Pages.Asked.size() == 1);
	}
	Program.bKeptUpToDate = false;
	FGameOptions Options;
	Options.Port.bAsksForUpdates = false;
	REQUIRE_FALSE(FGameSaves(Folders.Saves).KeepOptions(Options));
	const FGamePlay Play(Folders, Program);
	CHECK(Program.Pages.Asked.size() == 1);
}

TEST_CASE("What plays goes on while the steps are held up for a moment, and they make up for it", "[Games][Sound]")
{
	if (!FindTestRelease(EReleaseId::PlayStation4Europe)) { SkipTest("release not found in Games/"); }
	const FSavesFolder Own("HeldUp");
	FTestProgram Program;
	FGamePlay Play(PlayersFolders(Own.Path, PSYPHER_GAMES_DIR), Program);
	REQUIRE(Play.Begin());
	FPlayersPad Pad;
	const auto Run = [&](int32 Steps) { for (int32 Each = 0; Each < Steps; ++Each) { Play.Advance(StepSeconds, Pad, WindowShape); } };
	FSoundQueue& Queue = *Program.Heard;
	constexpr int32 Taken = 480, Step = 832;
	const auto Take = [&Queue](int32 Frames)
	{
		std::vector<int16> Out(static_cast<std::size_t>(Frames) * 2);
		Queue.Take(Out);
	};
	const auto Waits = [&Queue](int32 Looks)
	{
		for (int32 Each = 0; Each < Looks && Queue.Waiting() < Taken; ++Each) { std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
		return Taken <= Queue.Waiting();
	};
	Run(6);
	while (Queue.Lead() + Taken <= Queue.Waiting()) { Take(Taken); }
	// The device takes a tenth of a second and no step comes.
	for (int32 Each = 0; Each < 10; ++Each)
	{
		REQUIRE(Waits(5000));
		Take(Taken);
	}
	CHECK(Queue.TimesDry() == 0);
	// The steps that make up for it at once do not make the sound late.
	Run(4);
	CHECK(Queue.Waiting() <= Queue.Lead() + 2 * Step);
	// Held up for long the game is silent, and does not talk on by itself.
	int32 Heard = 0;
	for (; Heard < 60 && Waits(100); ++Heard) { Take(Taken); }
	CHECK(Heard < 40);
	const int32 Before = Queue.Waiting();
	Run(1);
	CHECK(Before < Queue.Waiting());
}

TEST_CASE("The game is played from its title, stands still behind another window and begins again at the reset", "[Games]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Own("GamePlay");
	FTestProgram Program;
	FGamePlay Play(PlayersFolders(Own.Path, PSYPHER_GAMES_DIR), Program);
	REQUIRE(Play.Begin());
	const std::string Playing = "Playing " + std::string(ReleaseName(Found.Release));
	REQUIRE(Program.Notes == std::vector{Playing});
	CHECK(Program.Heard == Play.Playing()->Sound());
	CHECK(Play.Playing()->Shown() == nullptr);

	FPlayersPad Pad;
	const auto Run = [&](int32 Steps) { for (int32 Each = 0; Each < Steps; ++Each) { Play.Advance(StepSeconds, Pad, WindowShape); } };
	Run(5);
	const auto Shown = Play.Playing()->Shown();
	REQUIRE(Shown != nullptr);
	CHECK_FALSE(Shown->Steps.empty());
	CHECK(0 < Program.Heard->Waiting());
	// What sounds as it stands still is its music alone; whether it does either is the player's choice.
	REQUIRE(Play.Playing()->Options().Port.bPausesInBackground);
	Play.SetInBackground(true);
	CHECK(Play.IsHeard() == Play.Playing()->Options().Port.bSoundInBackground);
	Run(5);
	CHECK(Play.Playing()->Shown() == Shown);
	Play.SetInBackground(false);
	CHECK(Play.IsHeard());
	Run(5);
	CHECK(Play.Playing()->Shown() != Shown);

	// The title is left for Classic, whose reset goes to its own title.
	constexpr std::pair<int32, EPadButton> Presses[] = {{185, EPadButton::Options}, {120, EPadButton::Cross}, {60, EPadButton::Down},
		{30, EPadButton::Down}, {30, EPadButton::Cross}};
	for (const auto& [Steps, Button] : Presses)
	{
		Run(Steps);
		Hold(Pad, {Button});
		Hold(Pad, {Button}, false);
	}
	for (int32 Each = 0; Each < 120 && Play.Playing()->Classic() == nullptr; ++Each) { Run(1); }
	REQUIRE(Play.Playing()->Classic() != nullptr);
	CHECK(Program.Notes.back() == Playing + ", Classic");
	CHECK(Program.Shelves == 2);
	Run(5);
	CHECK(Play.Playing()->Shown() != nullptr);
	Hold(Pad, Reset);
	Run(1);
	CHECK(Play.Playing() == nullptr);
	CHECK(Play.IsPlaying());
	CHECK(Program.Heard == nullptr);
	Run(1);
	REQUIRE(Play.Playing() != nullptr);
	CHECK(Play.Playing()->Classic() != nullptr);
	CHECK(Program.Shelves == 3);
	// Held on it asks for nothing more.
	Run(5);
	CHECK(Program.Shelves == 3);

	Play.Leave();
	CHECK_FALSE(Play.IsPlaying());
	CHECK(Program.Heard == nullptr);
	CHECK_FALSE(Program.bQuit);

	// The next start leads to the title of the game that was played last: Classic's, until it is left for Refined's.
	for (const bool bClassic : {true, false})
	{
		FTestProgram Next;
		FGamePlay Again(PlayersFolders(Own.Path, PSYPHER_GAMES_DIR), Next);
		REQUIRE(Again.Begin());
		CHECK(Next.Notes == std::vector{Playing + (bClassic ? ", Classic" : "")});
		REQUIRE((Again.Playing()->Classic() != nullptr) == bClassic);
		if (!bClassic) { break; }
		FPlayersPad Buttons;
		for (const auto& [Steps, Button] : {std::pair{10, EPadButton::Options}, {10, EPadButton::Options}, {60, EPadButton::Down}, {30, EPadButton::Down}, {30, EPadButton::Cross}})
		{
			for (int32 Each = 0; Each < Steps; ++Each) { Again.Advance(StepSeconds, Buttons, WindowShape); }
			Hold(Buttons, {Button});
			Hold(Buttons, {Button}, false);
		}
		for (int32 Each = 0; Each < 120 && Again.Playing()->Classic() != nullptr; ++Each) { Again.Advance(StepSeconds, Buttons, WindowShape); }
		CHECK(Again.Playing()->Refined() != nullptr);
	}
}

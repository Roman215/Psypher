#include "Games/GamePlay.h"

#include "Games/ClassicGame.h"
#include "Games/RefinedStageScene.h"
#include "Input/PlayersPad.h"
#include "Presentation/Interface/TrophyNotice.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Support/GameFiles.h"
#include "Support/PlayedProgram.h"
#include "Support/TitleWalk.h"
#include "Text/PortLines.h"

#include <catch_amalgamated.hpp>

#include <cmath>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** The program with a game in it, played by a pad and a keyboard. */
	struct FPlayed
	{
		explicit FPlayed(const FSavesFolder& Own) : Play(PlayersFolders(Own.Path, PSYPHER_GAMES_DIR), Program) { REQUIRE(Play.Begin()); }

		void Step(int32 Steps = 1)
		{
			for (int32 Each = 0; Each < Steps; ++Each) { Play.Advance(1.0 / 60.0, Pad, 16.0f / 9.0f); }
		}
		bool Until(const std::function<bool()>& bSo, int32 Most = 1500)
		{
			for (int32 Each = 0; Each < Most && !bSo(); ++Each) { Step(); }
			return bSo();
		}
		void Strike(std::string_view Key)
		{
			Pad.Press(KeyNamed(Key));
			Pad.Release(KeyNamed(Key));
			Step();
		}
		void Press(EPadButton Button)
		{
			Pad.Press(Button, EButtonStyle::PlayStation);
			Pad.Release(Button);
			Step();
		}
		const FRefinedStageScene* Refined() const { return Play.Playing() != nullptr ? Play.Playing()->Refined() : nullptr; }
		const FClassicGame* Classic() const { return Play.Playing() != nullptr ? Play.Playing()->Classic() : nullptr; }
		std::optional<int32> Line() const { return Refined() != nullptr ? Refined()->TellsLine() : Classic() != nullptr ? Classic()->TellsLine() : std::nullopt; }
		/** She stands on a stage of her book's, or Alice in her attic, and nothing holds the play. */
		bool Plays() const
		{
			return Refined() != nullptr && !Refined()->IsAway() && Refined()->Player() != nullptr && Refined()->Objects()->Objects().MayPause(*Refined()->Player());
		}

		FTestProgram Program;
		FGamePlay Play;
		FPlayersPad Pad;
	};

	void NeedTheGame()
	{
		if (!FindTestRelease(EReleaseId::PlayStation4Europe)) { SkipTest("release not found in Games/"); }
	}

	/** A game with a book of Gwendolyn's at the beginning of its first chapter. */
	FGameSave FirstChapter()
	{
		FGameSave Game;
		Game.Flags.set(GameFlag::BookPickedUp);
		Game.Frames = 3600;
		FGameSave::FBook& Hers = Game.Books[PlayerCharacter::Gwendolyn];
		Hers.bPlayed = true;
		Hers.Story = {1, 1, FStory::EAct::Begun};
		Game.LastBook = PlayerCharacter::Gwendolyn;
		return Game;
	}
}

TEST_CASE("The game saved with F5 is gone back to with F9, wherever the player is then", "[Games][GameData][QuickSave]")
{
	NeedTheGame();
	const FSavesFolder Own("QuickSaveRefined");
	{
		FGameSaves Saves(Own.Path / "SaveGames");
		FGameSave Game = FirstChapter();
		REQUIRE_FALSE(Saves.Save(2, Game, {2026, 12, 24, 9, 0, 0}));
		REQUIRE_FALSE(Saves.SaveQuick(Game, true, {2026, 12, 24, 9, 0, 0}));
	}
	FPlayed Game(Own);
	Game.Step(5);
	// The title is no place to save at, but one to load from.
	Game.Strike("F5");
	CHECK(Game.Line() == PortLine::NoQuickSaveHere);
	Game.Strike("F9");
	CHECK(Game.Refined() == nullptr);
	CHECK(Game.Play.IsPlaying());
	REQUIRE(Game.Until([&] { return Game.Plays(); }));
	CHECK_FALSE(Game.Line());
	CHECK(Game.Refined()->Player()->Character == PlayerCharacter::Gwendolyn);

	const auto At = [&] { return Game.Refined()->Player()->Body.Motion.Position[0]; };
	const auto Walk = [&](EPadButton Way, int32 Steps)
	{
		Game.Pad.Press(Way, EButtonStyle::PlayStation);
		Game.Step(Steps);
		Game.Pad.Release(Way);
		Game.Step(30);
	};
	Game.Step(60);
	const float From = At();
	Walk(EPadButton::Right, 60);
	const float Kept = At();
	const uint32 Round = static_cast<uint32>(Game.Refined()->PlayedRound().Number);
	REQUIRE(50.0f < std::abs(Kept - From));
	const uint64 Frames = Game.Refined()->PlayedGame()->Frames;
	Game.Strike("F5");
	CHECK(Game.Line() == PortLine::QuickSaved);
	// The game in play goes on as it was.
	CHECK(Game.Refined()->PlayedGame()->Books[PlayerCharacter::Gwendolyn].Place == std::nullopt);
	Walk(EPadButton::Left, 45);
	REQUIRE(50.0f < std::abs(At() - Kept));
	Game.Step(Presentation::FToldLine::Stands);
	CHECK_FALSE(Game.Line());

	const auto Loads = [&]
	{
		const int32 Shelves = Game.Program.Shelves;
		Game.Strike("F9");
		REQUIRE(Game.Refined() == nullptr);
		REQUIRE(Game.Until([&] { return Game.Plays(); }));
		CHECK(Game.Program.Shelves == Shelves + 1);
		CHECK(std::abs(At() - Kept) < 2.0f);
		CHECK(static_cast<uint32>(Game.Refined()->PlayedRound().Number) == Round);
		CHECK(Game.Refined()->PlayedGame()->Frames < Frames + 1200);
	};
	Loads();
	// The place it was last saved to is still the one in play, and is as it was.
	CHECK(FGameSaves(Own.Path / "SaveGames").At(2)->Frames == 3600);

	// From under the pause menu it is gone back to as well; a save is not made there.
	Game.Press(EPadButton::Options);
	REQUIRE(Game.Until([&] { return !Game.Plays(); }, 10));
	Game.Step(30);
	Game.Strike("F5");
	CHECK(Game.Line() == PortLine::NoQuickSaveHere);
	Loads();
}

TEST_CASE("In the attic the quick save is the attic's again", "[Games][GameData][QuickSave]")
{
	NeedTheGame();
	const FSavesFolder Own("QuickSaveAttic");
	{
		FGameSave Game = FirstChapter();
		REQUIRE_FALSE(FGameSaves(Own.Path / "SaveGames").SaveQuick(Game, false, {2026, 12, 24, 9, 0, 0}));
	}
	FPlayed Game(Own);
	Game.Strike("F9");
	const auto InAttic = [&] { return Game.Plays() && Game.Refined()->Objects()->Objects().Attic != nullptr; };
	REQUIRE(Game.Until(InAttic));
	Game.Strike("F5");
	CHECK(Game.Line() == PortLine::QuickSaved);
	const FGameSaves::FQuick Quick = FGameSaves(Own.Path / "SaveGames").Quick();
	REQUIRE(Quick.Game != nullptr);
	CHECK_FALSE(Quick.bInBook);
	CHECK(3600 < Quick.Game->Frames);
	CHECK(Quick.Game->LastBook == PlayerCharacter::Gwendolyn);
}

TEST_CASE("Without a quick save the player is told that there is none", "[Games][GameData][QuickSave]")
{
	NeedTheGame();
	const FSavesFolder Own("QuickSaveNone");
	FPlayed Game(Own);
	Game.Step(5);
	const FRefinedStageScene* const Before = Game.Refined();
	Game.Strike("F9");
	CHECK(Game.Refined() == Before);
	CHECK(Game.Line() == PortLine::NoQuickSave);
}

TEST_CASE("Classic has a quick save of its own, which begins where she entered the place", "[Games][GameData][QuickSave][ClassicGame]")
{
	using namespace Simulation;
	NeedTheGame();
	const FSavesFolder Own("QuickSaveClassic");
	constexpr std::string_view FirstBattles = "A1_3S.ZLD";
	{
		FClassicSave Game;
		Game.Flags.SetBit(ClassicBit::Asked, true);
		FClassicKept& Last = Game.Of(PlayerCharacter::Gwendolyn, FClassicSave::EWhen::Last);
		Last.Her.emplace();
		Last.Her->Life = 1000;
		Last.Her->LifeLevel = 60;
		Last.At.File = FirstBattles;
		Last.At.Stage = 1;
		Last.Chapter = 1;
		Last.Act = 3;
		REQUIRE_FALSE(FClassicSaves(Own.Path / "SaveGames").SaveQuick(Game, PlayerCharacter::Gwendolyn, {2026, 12, 24, 9, 0, 0}));
	}
	FPlayed Game(Own);
	// To Classic by the title's options.
	constexpr std::pair<int32, EPadButton> Presses[] = {{185, EPadButton::Options}, {120, EPadButton::Cross}, {60, EPadButton::Down},
		{30, EPadButton::Down}, {30, EPadButton::Cross}};
	for (const auto& [Steps, Button] : Presses)
	{
		Game.Step(Steps);
		Game.Press(Button);
	}
	REQUIRE(Game.Until([&] { return Game.Classic() != nullptr; }, 120));
	Game.Step(5);
	Game.Strike("F5");
	CHECK(Game.Line() == PortLine::NoQuickSaveHere);
	const auto Loads = [&]
	{
		Game.Strike("F9");
		CHECK(Game.Classic() == nullptr);
		const auto Plays = [&] { return Game.Classic() != nullptr && Game.Classic()->Plays() != nullptr && Game.Classic()->Plays()->Her() != nullptr; };
		REQUIRE(Game.Until(Plays));
		CHECK(Game.Classic()->Title() == nullptr);
		CHECK(Game.Classic()->Plays()->PlaysBook() == PlayerCharacter::Gwendolyn);
		CHECK(Game.Classic()->Plays()->Walk()->Now().Number == 1);
		CHECK(Game.Classic()->Plays()->Her()->LifeLevel() == 60);
	};
	Loads();
	const auto Saved = [&] { return FClassicSaves(Own.Path / "SaveGames").Quick().Game->Saved; };
	// It is refused while the picture comes to light, and then taken.
	REQUIRE(Game.Until([&]
	{
		if (Game.Line() != PortLine::QuickSavedEntrance) { Game.Strike("F5"); }
		return Game.Line() == PortLine::QuickSavedEntrance;
	}));
	CHECK(FSaveDate{2026, 12, 24, 9, 0, 0} != Saved());
	Game.Step(60);
	Loads();
	CHECK_FALSE(FClassicSaves(Own.Path / "SaveGames").HasAny());
}

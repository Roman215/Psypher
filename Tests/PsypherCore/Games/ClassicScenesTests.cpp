#include "Games/ClassicScenes.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Player/LogicalInputs.h"
#include "Simulation/Story/StoryArchive.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <functional>
#include <set>
#include <string>
#include <string_view>

using namespace Psypher;
using namespace Psypher::Presentation;

namespace
{
	/** The Refined game's files and what of them the story's scenes borrow. */
	struct FStoryGame
	{
		FGameFiles Files;
		FScenePictures Pictures;
		FSceneAnimations Animations;
		FRefinedParameters Parameters;
		FSpriteSheet Interface;
		uint32 FirstFont = 0, SecondFont = 0;

		static FGameFiles Open(EReleaseId Id)
		{
			const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
			if (!Release) { Tests::SkipTest("release not found in Games/"); }
			TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
			REQUIRE(Files);
			REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
			return std::move(*Files);
		}

		explicit FStoryGame(EReleaseId Id) : Files(Open(Id))
		{
			const auto Bytes = Files.Read("DbReg/DbReg.drg");
			REQUIRE(Bytes);
			TResult<FRefinedParameters> Read = ReadRefinedParameters(*Bytes, Files.Platform());
			REQUIRE(Read);
			Parameters = std::move(*Read);
			const auto Sprites = Animations.Load(Files, "GUI/REHD_Interface.mbs", EKept::ForScene);
			REQUIRE(Sprites);
			Interface.Sprites = *Sprites;
			const auto Picture = [&](std::string_view Path)
			{
				const TResult<uint32> Found = Pictures.Load(Files, Path, EKept::ForScene);
				REQUIRE(Found);
				return *Found;
			};
			Interface.Picture = Picture("GUI/HD_Interface.ftx");
			FirstFont = Picture("HD_font_a.ftx");
			SecondFont = Picture("HD_font_b.ftx");
		}

		std::unique_ptr<FClassicScenes> Begin(const std::string& Script, int32 Book, const std::function<void(FStorySceneParts&)>& Told = {})
		{
			FStorySceneParts Parts{Pictures, Animations, Parameters, Interface, FirstFont, SecondFont};
			if (Told) { Told(Parts); }
			TResult<std::unique_ptr<FClassicScenes>> Made = FClassicScenes::Load(Files, Script, Book, Parts);
			INFO(Script << ": " << (Made ? "" : Made.Error().Message));
			REQUIRE(Made);
			return std::move(*Made);
		}
	};

	/** What the keys of the scene that plays ask of actors that know nothing of it, with the actors' names. */
	struct FAskedInVain
	{
		std::set<std::string> Found;

		void Look(const FClassicDrama* Drama)
		{
			if (Drama == nullptr || Last == &Drama->Page() || Drama->Clock() == 0) { return; }
			Last = &Drama->Page();
			for (std::size_t I = 0; I < Last->Tracks.size(); ++I)
			{
				const Simulation::FClassicActor* const Actor = Drama->TrackActor(static_cast<int32>(I));
				for (const FSceneKey& Key : Last->Tracks[I].Keys)
				{
					if (Key.Kind != ESceneKeyKind::Command || Key.Command.empty()) { continue; }
					const auto Known = Actor != nullptr ? Actor->Commands() : std::span<const Simulation::FClassicCommand>{};
					if (std::ranges::find(Known, std::string_view(Key.Command), &Simulation::FClassicCommand::Name) == Known.end())
					{
						Found.insert(Last->Tracks[I].Actor + ' ' + Key.Command);
					}
				}
			}
		}

	private:
		const FScenePage* Last = nullptr;
	};
}

TEST_CASE("The events of a book's story have their scripts", "[Games][ClassicScenes]")
{
	CHECK(StoryScript(0, 0) == "A0_2.SSB");
	CHECK(StoryScript(0, 1) == "A0_6.SSB");
	CHECK(StoryScript(1, 2) == "B1_2.SSB");
	CHECK(StoryScript(2, 3) == "C1_4.SSB");
	CHECK(StoryScript(3, 4) == "D1_6.SSB");
	CHECK(StoryScript(4, 5) == "E2_2.SSB");
	CHECK(StoryScript(0, 22) == "A7_6.SSB");
	CHECK(StoryScript(0, 23).empty());
	// The last battles' book, then the endings'.
	CHECK(StoryScript(5, 0) == "F0_1.SSB");
	CHECK(StoryScript(5, 1) == "F1_1.SSB");
	CHECK(StoryScript(5, 10) == "F5_2.SSB");
	CHECK(StoryScript(5, 11).empty());
	CHECK(StoryScript(6, 0) == "F6_2_A.SSB");
	CHECK(StoryScript(6, 1) == "F6_2_B.SSB");
	CHECK(StoryScript(6, 2).empty());
	CHECK(StoryScript(7, 0).empty());
	std::set<std::string> Names;
	for (int32 Book = 0; Book < 5; ++Book)
	{
		for (int32 Event = 0; Event <= 22; ++Event) { Names.insert(StoryScript(Book, Event)); }
	}
	CHECK(Names.size() == 115);
}

TEST_CASE("The scenes of every event of the story play to their end", "[Games][ClassicScenes]")
{
	FStoryGame Game(EReleaseId::PlayStation4Europe);
	int64 Frames = 0;
	std::string Lengths;
	const FLogicalInputs Inputs;
	FAskedInVain Vain;
	for (int32 Book = 0; Book < 5; ++Book)
	{
		for (int32 Event = 0; Event <= 22; ++Event)
		{
			const std::string Script = StoryScript(Book, Event);
			const std::unique_ptr<FClassicScenes> Scenes = Game.Begin(Script, Book);
			int32 Run = 0;
			std::size_t Drawn = 0;
			while (!Scenes->IsOver() && Run < 60000)
			{
				const std::optional<FError> Error = Scenes->GoOn(Game.Files);
				INFO(Script << " at " << Scenes->At() << ": " << (Error ? Error->Message : ""));
				REQUIRE_FALSE(Error);
				const FDisplayFrame Frame = Scenes->Tick(Inputs);
				for (const FDisplayView& View : Frame.Views()) { Drawn += View.Items.size(); }
				Vain.Look(Scenes->Playing());
				++Run;
			}
			Lengths += Script + ' ' + std::to_string(Run) + ' ' + std::to_string(Drawn) + '\n';
			CHECK(Scenes->IsOver());
			Frames += Run;
		}
	}
	INFO(Lengths);
	CHECK(Frames == 1027536);
	CHECK(Vain.Found == std::set<std::string>{});
}

namespace
{
	constexpr int32 LastBattles = 5, Endings = 6;

	/** The scenes played to their end by a pad that holds what is asked for each frame; their frames. */
	int32 PlayOut(FStoryGame& Game, FClassicScenes& Scenes, const std::function<std::optional<ELogicalInput>()>& Held = {})
	{
		FLogicalInputs Inputs;
		int32 Run = 0;
		while (!Scenes.IsOver() && Run < 90000)
		{
			const std::optional<FError> Error = Scenes.GoOn(Game.Files);
			INFO("at " << Scenes.At() << ": " << (Error ? Error->Message : ""));
			REQUIRE_FALSE(Error);
			FLogicalInputs::FHeld Given;
			if (const std::optional<ELogicalInput> Input = Held ? Held() : std::nullopt) { Given.set(static_cast<std::size_t>(*Input)); }
			Inputs.Advance(Given);
			(void)Scenes.Tick(Inputs);
			++Run;
		}
		REQUIRE(Scenes.IsOver());
		return Run;
	}

	/** The flags among some that the scenes have set. */
	std::set<int32> Marked(const FClassicScenes& Scenes, int32 First, int32 Count)
	{
		std::set<int32> Set;
		for (int32 Flag = First; Flag < First + Count; ++Flag)
		{
			if (Scenes.Flag(Flag)) { Set.insert(Flag); }
		}
		return Set;
	}
	std::set<int32> MarkedOfBattles(const FClassicScenes& Scenes) { return Marked(Scenes, 646, 57); }
	std::set<int32> MarkedOfEndings(const FClassicScenes& Scenes) { return Marked(Scenes, 740, 4); }
}

TEST_CASE("The last battles' scenes go by who was sent, and mark themselves as seen, passed over or not", "[Games][ClassicScenes][LastBattles]")
{
	// Before and after each battle, those who come upon the same scene: whoever saw it, it is seen for them all.
	constexpr std::array<std::string_view, 5> Alike{"03", "024", "14", "0123", "1234"};
	FStoryGame Game(EReleaseId::PlayStation4Europe);
	std::set<int32> All;
	for (int32 Event = 0; Event <= 10; ++Event)
	{
		std::set<int32> OfEvent;
		for (int32 Sent = 0; Sent < 5; ++Sent)
		{
			INFO("event " << Event << ", sent " << Sent);
			const auto Scenes = Game.Begin(StoryScript(LastBattles, Event), LastBattles, [Sent](FStorySceneParts& Parts) { Parts.Sent = Sent; });
			Scenes->Skip(true);
			CHECK(PlayOut(Game, *Scenes) < 100);
			const std::set<int32> Seen = MarkedOfBattles(*Scenes);
			const std::string_view Same = Event == 0 ? "01234" : Alike[static_cast<std::size_t>((Event - 1) / 2)];
			const std::string Alone(1, static_cast<char>('0' + Sent));
			std::set<int32> Expected;
			for (const char Who : Same.find(Alone) != Same.npos ? Same : std::string_view(Alone)) { Expected.insert(646 + 5 * Event + (Who - '0')); }
			CHECK(Seen == Expected);
			OfEvent.insert(Seen.begin(), Seen.end());
			// Some of them watched: the same.
			if (Event == Sent * 3)
			{
				const auto Watched = Game.Begin(StoryScript(LastBattles, Event), LastBattles,
					[Sent](FStorySceneParts& Parts) { Parts.Sent = Sent; });
				CHECK(1000 < PlayOut(Game, *Watched));
				CHECK(MarkedOfBattles(*Watched) == Seen);
			}
		}
		CHECK(OfEvent.size() == 5);
		All.insert(OfEvent.begin(), OfEvent.end());
	}
	CHECK(All.size() == 55);
	CHECK(*All.begin() == 646);
	CHECK(*All.rbegin() == 700);
}

TEST_CASE("An ending comes to its staff roll, which is left once it has been seen, and goes with the scenes passed over",
	"[Games][ClassicScenes][LastBattles]")
{
	using FSeen = std::set<int32>;
	FStoryGame Game(EReleaseId::PlayStation4Europe);
	for (const bool bWhole : {false, true})
	{
		INFO((bWhole ? "the second" : "the first"));
		const std::string Script = StoryScript(Endings, bWhole ? 1 : 0);
		const auto Begin = [&](bool bSeen)
		{
			return Game.Begin(Script, Endings, [bWhole, bSeen](FStorySceneParts& Parts)
			{
				Parts.bWholeRoll = bWhole;
				Parts.bRollSeen = Parts.bMaySkip = bSeen;
			});
		};
		const FSeen Before = bWhole ? FSeen{740, 741, 742} : FSeen{740, 741};
		FSeen Whole = Before;
		Whole.insert(743);

		// Watched: the roll goes by to its end, whatever is pressed while its lines do, and the last scene follows.
		auto Scenes = Begin(false);
		int32 Rolls = 0, Asks = 0;
		bool bCoin = false;
		PlayOut(Game, *Scenes, [&]() -> std::optional<ELogicalInput>
		{
			Rolls += Scenes->StaffRoll() != nullptr ? 1 : 0;
			Asks += Scenes->Question() != nullptr ? 1 : 0;
			bCoin = bCoin || (Scenes->World() != nullptr && Scenes->World()->bGivesCoin);
			return (Rolls % 200 == 1 && Rolls < 14000) || (Scenes->Playing() != nullptr && Scenes->Playing()->Clock() % 500 == 20)
				? std::optional(ELogicalInput::Pause) : std::nullopt;
		});
		CHECK(14000 < Rolls);
		CHECK(Asks == 0);
		CHECK(Scenes->Rolled() == bWhole);
		CHECK(MarkedOfEndings(*Scenes) == Whole);
		CHECK(bCoin);

		// Seen before, it is left, and all is over.
		Scenes = Begin(true);
		Rolls = 0;
		PlayOut(Game, *Scenes, [&]() -> std::optional<ELogicalInput>
		{
			Rolls += Scenes->StaffRoll() != nullptr ? 1 : 0;
			return Rolls == 300 ? std::optional(ELogicalInput::Pause) : std::nullopt;
		});
		CHECK(Rolls < 400);
		CHECK(Scenes->Rolled() == bWhole);
		CHECK(MarkedOfEndings(*Scenes) == Before);

		// Every scene passed over, the roll goes with them, and the last is not seen.
		Scenes = Begin(true);
		Scenes->Skip(true);
		Rolls = 0;
		CHECK(PlayOut(Game, *Scenes, [&]() -> std::optional<ELogicalInput>
		{
			Rolls += Scenes->StaffRoll() != nullptr || Scenes->Playing() != nullptr ? 1 : 0;
			return std::nullopt;
		}) < 100);
		CHECK(Rolls == 0);
		CHECK_FALSE(Scenes->Rolled());
		CHECK(MarkedOfEndings(*Scenes) == Before);
	}
}

TEST_CASE("The pause button ends the scenes that show the game, or asks as the original's does", "[Games][ClassicScenes]")
{
	FStoryGame Game(EReleaseId::PlayStation4Europe);
	const bool bEnds = GENERATE(false, true);
	FStorySceneParts Parts{Game.Pictures, Game.Animations, Game.Parameters, Game.Interface, Game.FirstFont, Game.SecondFont};
	Parts.bShowsGame = true;
	Parts.bPauseEnds = bEnds;
	auto Scenes = FClassicScenes::Load(Game.Files, "op_drama.ssb", 0, Parts);
	REQUIRE(Scenes);
	FLogicalInputs Inputs;
	int32 Run = 0, Left = -1;
	bool bAsked = false;
	while (!(*Scenes)->IsOver() && Run < 2000 && !bAsked)
	{
		REQUIRE_FALSE((*Scenes)->GoOn(Game.Files));
		FLogicalInputs::FHeld Held;
		if (Left < 0 && (*Scenes)->Playing() != nullptr && 30 < (*Scenes)->Playing()->Clock())
		{
			Held.set(static_cast<std::size_t>(ELogicalInput::Pause));
			Left = Run;
		}
		Inputs.Advance(Held);
		(void)(*Scenes)->Tick(Inputs);
		bAsked = (*Scenes)->Question() != nullptr;
		++Run;
	}
	REQUIRE(0 <= Left);
	CHECK(bAsked != bEnds);
	CHECK((*Scenes)->IsOver() == bEnds);
	CHECK(Run - Left < 80);
}

TEST_CASE("The scenes that show the game play to their end, and end at once by any button", "[Games][ClassicScenes]")
{
	FStoryGame Game(GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe));
	FAskedInVain Vain;
	for (const std::string Script : {"op_drama.ssb", "op_drama_a.ssb", "op_drama_b.ssb", "op_drama_c.ssb", "op_drama_d.ssb", "op_drama_e.ssb"})
	{
		const FStorySceneParts Parts = [&Game]
		{
			FStorySceneParts Made{Game.Pictures, Game.Animations, Game.Parameters, Game.Interface, Game.FirstFont, Game.SecondFont};
			Made.bShowsGame = true;
			return Made;
		}();
		for (const bool bLeft : {false, true})
		{
			auto Scenes = FClassicScenes::Load(Game.Files, Script, 0, Parts);
			INFO(Script << ": " << (Scenes ? "" : Scenes.Error().Message));
			REQUIRE(Scenes);
			FLogicalInputs Inputs;
			int32 Run = 0, Words = 0, Left = -1;
			while (!(*Scenes)->IsOver() && Run < 20000)
			{
				const std::optional<FError> Error = (*Scenes)->GoOn(Game.Files);
				INFO(Script << " at " << (*Scenes)->At() << ": " << (Error ? Error->Message : ""));
				REQUIRE_FALSE(Error);
				FLogicalInputs::FHeld Held;
				if (bLeft && Left < 0 && (*Scenes)->Playing() != nullptr && 30 < (*Scenes)->Playing()->Clock())
				{
					Held.set(static_cast<std::size_t>(ELogicalInput::MenuSquare));
					Left = Run;
				}
				Inputs.Advance(Held);
				const FDisplayFrame Frame = (*Scenes)->Tick(Inputs);
				Vain.Look((*Scenes)->Playing());
				constexpr std::size_t WordsView = 0x37;
				Words += Frame.Views()[WordsView].Items.empty() ? 0 : 1;
				++Run;
			}
			UNSCOPED_INFO(Script << ' ' << Run << ", its word seen " << Words);
			CHECK((*Scenes)->IsOver());
			CHECK(50 < Words);
			CHECK((!bLeft || (0 <= Left && Run - Left < 80)));
		}
	}
	CHECK(Vain.Found.empty());
}

namespace
{
	/** A script played by a pad of which some inputs are held. */
	struct FPlayedStory
	{
		FStoryGame Game;
		std::unique_ptr<FClassicScenes> Scenes;
		FDisplayFrame Last;
		FLogicalInputs Inputs;

		explicit FPlayedStory(EReleaseId Id) : Game(Id) {}

		void Frame(std::initializer_list<ELogicalInput> Held = {})
		{
			FLogicalInputs::FHeld Given;
			for (const ELogicalInput Input : Held) { Given.set(static_cast<std::size_t>(Input)); }
			Inputs.Advance(Given);
			const std::optional<FError> Failed = Scenes->GoOn(Game.Files);
			INFO((Failed ? Failed->Message : std::string()));
			REQUIRE_FALSE(Failed);
			Last = Scenes->Tick(Inputs);
		}
		/** The items the last frame drew in a view. */
		std::size_t Drawn(std::size_t View) const { return Last.Views()[View].Items.size(); }
		void Frames(int32 Count)
		{
			for (int32 Passed = 0; Passed < Count; ++Passed) { Frame(); }
		}
		/** On to a moment of a scene's, the next that plays when none does. */
		void ToClock(uint32 Clock)
		{
			for (int32 Passed = 0; Passed < 2000 && (Scenes->Playing() == nullptr || Scenes->Playing()->Clock() < Clock); ++Passed) { Frame(); }
			REQUIRE(Scenes->Playing() != nullptr);
			REQUIRE(Scenes->Playing()->Clock() == Clock);
		}
		void ToOpen()
		{
			Frame({ELogicalInput::Pause});
			REQUIRE(Scenes->Question() != nullptr);
			for (int32 Passed = 0; Passed < 120 && !Scenes->Question()->IsOpen(); ++Passed) { Frame(); }
			REQUIRE(Scenes->Question()->IsOpen());
		}
	};
}

TEST_CASE("A scene of the story waits while it is asked whether it goes on", "[Games][ClassicScenes]")
{
	FPlayedStory Story(GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe));
	Story.Scenes = Story.Game.Begin("A2_6.SSB", 0);
	// Nothing is asked while no scene plays.
	Story.Frame({ELogicalInput::Pause});
	CHECK(Story.Scenes->Question() == nullptr);

	Story.ToClock(100);
	const FClassicDrama* const First = Story.Scenes->Playing();
	const std::size_t At = Story.Scenes->At();
	Story.ToOpen();
	CHECK(Story.Scenes->Question()->Chosen() == 0);
	Story.Frames(200);
	CHECK(First->Clock() == 100);
	CHECK(Story.Drawn(0x3F) >= 8);

	SECTION("the rows go round, and held a moment they go on")
	{
		Story.Frame({ELogicalInput::MenuUp});
		CHECK(Story.Scenes->Question()->Chosen() == 2);
		Story.Frame();
		Story.Frame({ELogicalInput::MenuDown});
		CHECK(Story.Scenes->Question()->Chosen() == 0);
		for (int32 Held = 0; Held < 14; ++Held) { Story.Frame({ELogicalInput::MenuDown}); }
		CHECK(Story.Scenes->Question()->Chosen() == 0);
		Story.Frame({ELogicalInput::MenuDown});
		CHECK(Story.Scenes->Question()->Chosen() == 1);
		for (int32 Held = 0; Held < 4; ++Held) { Story.Frame({ELogicalInput::MenuDown}); }
		CHECK(Story.Scenes->Question()->Chosen() == 2);
	}
	SECTION("it goes on when cancelled, whichever row was chosen")
	{
		Story.Frame({ELogicalInput::MenuDown});
		Story.Frame({ELogicalInput::MenuCancel});
		for (int32 Passed = 0; Passed < 120 && !Story.Scenes->Question()->IsOver(); ++Passed) { Story.Frame(); }
		CHECK(Story.Scenes->Question()->Answer() == FClassicQuestion::EAnswer::GoesOn);
		Story.Frames(60);
		CHECK(Story.Scenes->Question() == nullptr);
		CHECK(Story.Scenes->Playing() == First);
		CHECK(First->Clock() > 100);
	}
	SECTION("it is ended in a fade, and the next one plays")
	{
		Story.Frame({ELogicalInput::MenuDown});
		Story.Frame({ELogicalInput::MenuConfirm});
		for (int32 Passed = 0; Passed < 200 && Story.Scenes->At() == At; ++Passed) { Story.Frame(); }
		CHECK(Story.Scenes->At() > At);
		CHECK_FALSE(Story.Scenes->IsOver());
		Story.ToClock(10);
		CHECK_FALSE(Story.Scenes->IsOver());
	}
	SECTION("all are ended")
	{
		Story.Frame({ELogicalInput::MenuUp});
		Story.Frame({ELogicalInput::MenuConfirm});
		for (int32 Passed = 0; Passed < 200 && !Story.Scenes->IsOver(); ++Passed) { Story.Frame(); }
		CHECK(Story.Scenes->IsOver());
	}
}

TEST_CASE("Every scene of the archive is told by its script, comes behind its card and is over once it is ended", "[Games][ClassicScenes][Archive]")
{
	FPlayedStory Story(EReleaseId::PlayStation4Europe);
	const int32 Book = GENERATE(range(0, 7));
	std::set<int32> Seen;
	for (const FArchiveCell& Cell : FStoryArchive::Cells(false))
	{
		if (Cell.Book != Book || Cell.Part == FStoryArchive::StaffRoll || !Seen.insert(Cell.Part).second) { continue; }
		INFO("book " << Book << ", part " << Cell.Part);
		Story.Scenes = Story.Game.Begin(std::string(FArchivedScene::Script), Book,
			[&Cell](FStorySceneParts& Parts) { Parts.Archived = FArchivedScene{Cell.Book, Cell.Part, false}; });
		// One of the endings' scenes has none.
		const bool bCard = Book != 6 || Cell.Part != 311;
		CHECK((Story.Scenes->Card() != nullptr) == bCard);
		CHECK(Story.Scenes->ActShown().has_value() == bCard);
		Story.ToClock(5);
		Story.ToOpen();
		Story.Frame({ELogicalInput::MenuUp});
		Story.Frame({ELogicalInput::MenuConfirm});
		for (int32 Passed = 0; Passed < 200 && !Story.Scenes->IsOver(); ++Passed) { Story.Frame(); }
		CHECK(Story.Scenes->IsOver());
		CHECK(Story.Scenes->AllEnded());
	}
	CHECK_FALSE(Seen.empty());
}

TEST_CASE("A scene of the archive asks whether it goes on or ends, and one that others follow whether they end with it", "[Games][ClassicScenes][Archive]")
{
	FPlayedStory Story(GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe));
	const bool bToEnd = GENERATE(false, true);
	const FArchiveCell& Cell = FStoryArchive::Cells(false).front();
	Story.Scenes = Story.Game.Begin(std::string(FArchivedScene::Script), Cell.Book,
		[&](FStorySceneParts& Parts) { Parts.Archived = FArchivedScene{Cell.Book, Cell.Part, bToEnd}; });
	Story.ToClock(5);
	Story.ToOpen();
	CHECK(Story.Scenes->Question()->RowCount() == (bToEnd ? 3u : 2u));
	Story.Frame({ELogicalInput::MenuDown});
	Story.Frame({ELogicalInput::MenuConfirm});
	for (int32 Passed = 0; Passed < 200 && !Story.Scenes->IsOver(); ++Passed) { Story.Frame(); }
	CHECK(Story.Scenes->IsOver());
	CHECK(Story.Scenes->AllEnded() == !bToEnd);
}

TEST_CASE("The scenes of an event are passed over at any moment of them", "[Games][ClassicScenes]")
{
	FPlayedStory Story(EReleaseId::PlayStation4Europe);
	for (const int32 After : {0, 1, 40, 400, 3000})
	{
		Story.Scenes = Story.Game.Begin("A0_2.SSB", 0);
		Story.Frames(After);
		Story.Scenes->Skip(true);
		int32 Passed = 0;
		while (Passed < 100 && !Story.Scenes->IsOver())
		{
			Story.Frame();
			++Passed;
		}
		CHECK(Passed <= 61);
		CHECK(Story.Scenes->IsOver());
	}
}

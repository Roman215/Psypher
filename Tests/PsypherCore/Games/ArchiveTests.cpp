#include "Presentation/Interface/ArchiveView.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Story/GameSave.h"
#include "Support/RoundWalk.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using enum ELogicalInput;
	using Presentation::FClassicQuestion;

	FStoryArchive& Table(FRoundWalk& Walk) { return *Walk.Scene->Objects()->Objects().Archive; }
	const FArchiveScreen* Screen(const FRoundWalk& Walk) { return Walk.Screens().Archive.get(); }
	bool Chooses(const FRoundWalk& Walk)
	{
		return Screen(Walk) != nullptr && Screen(Walk)->Running() && Screen(Walk)->Sequence.Steps()[1] == 2;
	}

	/** A game whose first book has been told so far, Alice in her attic with it. */
	FRoundWalk InAttic(const FFoundRelease& Found, const FStoryTold& Told)
	{
		auto Game = std::make_unique<FGameSave>();
		Game->Flags.set(GameFlag::BookPickedUp);
		Game->Books[0].Story.Told = Told;
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
		Walk.Scene->Play(std::move(Game));
		Walk.bWatchesScenes = true;
		const auto Failed = Walk.Scene->OpenAttic(*Walk.Files, Walk.Platform, false);
		INFO((Failed ? Failed->Message : std::string()));
		REQUIRE_FALSE(Failed);
		Walk.ToAttic();
		return Walk;
	}

	/** How many words of the choice lie on the plate drawn just before them, at their own height. */
	std::ptrdiff_t WordsOnPlates(const FRoundWalk& Walk)
	{
		constexpr std::size_t View = 0x3D;
		constexpr float Near = 4.0f;
		const std::vector<Presentation::FDisplayItem>& Items = Walk.Frame.Views()[View].Items;
		std::ptrdiff_t Count = 0;
		for (std::size_t Index = 1; Index < Items.size(); ++Index)
		{
			const auto* const Plate = std::get_if<Presentation::FSpriteDrawItem>(&Items[Index - 1]);
			const auto* const Words = std::get_if<Presentation::FTextDrawItem>(&Items[Index]);
			if (Plate != nullptr && Words != nullptr && std::abs(Plate->World.Rows[3][1] - Words->World.Rows[3][1]) < Near) { ++Count; }
		}
		return Count;
	}

	/** The scene under the cursor taken: how it is to be played, by its line, and the question after it, which begins on its no. */
	void Take(FRoundWalk& Walk, int32 Line, int32 Message)
	{
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Screen(Walk)->How() != nullptr && Screen(Walk)->How()->Running(); }, 60));
		CHECK(Screen(Walk)->How()->Lines().size() == 3);
		Walk.Run(30);
		// The press that asked for it has not answered it.
		REQUIRE(Screen(Walk)->How() != nullptr);
		CHECK(WordsOnPlates(Walk) == 3);
		for (int32 Presses = 0; Presses < Line; ++Presses)
		{
			Walk.Run(1, {MenuDown});
			Walk.Run(10);
		}
		CHECK(Screen(Walk)->How()->Choice() == static_cast<std::size_t>(Line));
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Walk.Screens().Question.Running(); }, 120));
		CHECK(Walk.Screens().Question.Message() == Message);
		CHECK(Table(Walk).bToEnd == (Line == 1));
		Walk.Answer(FQuestionDialog::EAnswer::Yes);
	}
	/** The scene that plays ended by itself or with all that follow, once it has begun. */
	void End(FRoundWalk& Walk, FClassicQuestion::EAnswer How)
	{
		REQUIRE(Walk.Until([&] { return Walk.Scene->StoryScenes()->Playing() != nullptr && Walk.Scene->StoryScenes()->Playing()->IsPlaying(); }, 1200));
		Walk.Run(5);
		Walk.Run(1, {Pause});
		const auto Question = [&] { return Walk.Scene->StoryScenes()->Question(); };
		REQUIRE(Question() != nullptr);
		REQUIRE(Walk.Until([&] { return Question()->IsOpen(); }, 120));
		const int32 Row = How == FClassicQuestion::EAnswer::EndsScene ? 1 : static_cast<int32>(Question()->RowCount()) - 1;
		for (int32 Presses = 0; Presses < Row; ++Presses)
		{
			Walk.Run(1, {MenuDown});
			Walk.Run(2);
		}
		Walk.Run(1, {MenuConfirm});
	}
}

TEST_CASE("In the attic a scene is taken out of the archive and seen, and the archive is back on it", "[Games][GameData][Archive]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = InAttic(Found, {1, 5});
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == PlayerAction::Idle; }, 600));
	REQUIRE(Walk.Scene->Objects()->Objects().AskArchive());
	REQUIRE(Walk.Until([&] { return Screen(Walk) != nullptr; }, 10));
	CHECK_FALSE(Screen(Walk)->Shown());
	// Behind the dark it comes, and out of it.
	REQUIRE(Walk.Until([&] { return Screen(Walk)->Shown(); }, 20));
	CHECK(Walk.Screens().Fade.Opacity() == 0xFF);
	REQUIRE(Walk.Until([&] { return Chooses(Walk); }, 60));
	CHECK(Walk.Screens().Fade.Opacity() == 0);

	// Its first row stands under the cursor, and tells of itself once there is a scene there that has been told.
	FStoryArchive& Story = Table(Walk);
	const Presentation::FArchiveView* View = Walk.Scene->Objects()->StoryArchive();
	REQUIRE(View != nullptr);
	while (Story.Chosen() == nullptr)
	{
		Walk.Run(1, {MenuDown});
		Walk.Run(20);
		REQUIRE(Story.Row() < 20);
	}
	REQUIRE(Story.IsOpen(*Story.Chosen()));
	CHECK(Story.Shown().Down == Story.ChosenLine() * FStoryArchive::Down);
	CHECK_FALSE(View->NameShown().bHidden);
	CHECK_FALSE(View->NameShown().Text().empty());
	CHECK_FALSE(View->TextShown().Text().empty());
	const auto Line = static_cast<std::size_t>(Story.ChosenLine() + 2);
	CHECK(View->PictureAt(Line, 0) == Story.Chosen()->Picture);
	// One that has not been told is there, its picture another, and cannot be taken.
	Walk.Run(1, {MenuRight});
	Walk.Run(20);
	while (Story.Chosen() == nullptr) { REQUIRE(Story.GoDown()); }
	Walk.Run(2);
	CHECK(View->NameShown().bHidden);
	CHECK(View->PictureAt(static_cast<std::size_t>(Story.ChosenLine() + 2), 1) == FStoryArchive::LockedPicture);
	Walk.Run(1, {MenuConfirm});
	Walk.Run(5);
	CHECK(Chooses(Walk));
	// Nor is there another order yet.
	Walk.Run(1, {MenuSquare});
	CHECK_FALSE(Story.ByTime());
	Walk.Run(1, {MenuLeft});
	Walk.Run(20);
	while (Story.Chosen() == nullptr) { REQUIRE(Story.GoUp()); }

	const FArchiveCell Cell = *Story.Chosen();
	const int32 Row = Story.Row();
	Take(Walk, 0, 0x465);
	REQUIRE(Walk.Until([&] { return Walk.Scene->StoryScenes() != nullptr; }, 90));
	CHECK(Walk.Scene->StoryScenes()->ActShown() == Cell.Act());
	End(Walk, FClassicQuestion::EAnswer::EndsAll);
	REQUIRE(Walk.Until([&] { return Walk.Scene->StoryScenes() == nullptr; }, 200));
	// The attic lightens, and the archive opens over it without another dark before it, the cursor where it was.
	REQUIRE(Walk.Objects().Attic != nullptr);
	REQUIRE(Walk.Until([&] { return Screen(Walk) != nullptr && Screen(Walk)->Shown(); }, 30));
	CHECK(Story.Row() == Row);
	CHECK_FALSE(Story.bAsked);
	REQUIRE(Walk.Until([&] { return Chooses(Walk); }, 60));

	// Left without a scene it forgets its place, and she stands in the attic.
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return Screen(Walk) == nullptr; }, 120));
	CHECK(Story.Row() == 0);
	Walk.Run(2);
	CHECK_FALSE(Walk.Objects().MenuAsked());
	CHECK(Walk.Screens().Fade.Opacity() == 0);
}

TEST_CASE("Out of the pause menu the archive's scenes play on from one to the next, and she is as she came onto the stage", "[Games][GameData][Archive]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America})
	{
		PSYPHER_REQUIRE_RELEASE(Found, Id);
		CAPTURE(static_cast<int32>(Id));
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
		auto Game = std::make_unique<FGameSave>();
		FGameSave::FBook& Book = Game->Books[0];
		Book.bPlayed = true;
		Book.Story = {1, 1, FStory::EAct::Entered, 1, 0, {1, 2}};
		Book.Player.Level = 5;
		Book.Player.HitPoints = 200;
		Walk.Scene->Play(std::move(Game));
		const auto Failed = Walk.Scene->OpenBook(*Walk.Files, Walk.Platform, 0);
		INFO((Failed ? Failed->Message : std::string()));
		REQUIRE_FALSE(Failed);
		Walk.GoOn();
		Walk.bWatchesScenes = true;
		for (int32 Frames = 0; Frames < 600 && Walk.Scene->IsAway(); ++Frames)
		{
			Walk.Scene->PassOverScenes();
			Walk.Run(1);
		}
		REQUIRE_FALSE(Walk.Scene->IsAway());
		REQUIRE(Walk.Until([&] { return Walk.Player().Action() == PlayerAction::Idle; }, 600));
		FStoryArchive& Story = Table(Walk);
		CHECK(Story.Told[0] == FStoryTold{1, 2});
		const int32 Came = Walk.Player().HitPoints;
		Walk.Player().HitPoints = Came / 2;

		const FPauseMenu& Menu = Walk.Screens().Pause;
		const auto Choosing = [&] { return Menu.Running() && Menu.Sequence.Steps()[1] == 1; };
		Walk.Run(1, {Pause});
		REQUIRE(Walk.Until(Choosing, 300));
		for (int32 Presses = 0; Presses < FPauseMenu::ItemCount && Menu.Choice() != FPauseMenu::Scenes; ++Presses)
		{
			Walk.Run(1, {MenuDown});
			Walk.Run(20);
		}
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Screen(Walk) != nullptr; }, 60));
		CHECK_FALSE(Menu.Hidden());
		REQUIRE(Walk.Until([&] { return Chooses(Walk); }, 120));
		CHECK(Menu.Hidden());
		CHECK(Walk.Screens().PlayerPanel.Hidden());
		while (Story.Chosen() == nullptr) { REQUIRE(Story.GoDown()); }
		const int32 First = Story.Row(), FirstPart = Story.Chosen()->Part;

		Take(Walk, 1, 0x466);
		REQUIRE(Walk.Until([&] { return Walk.Scene->StoryScenes() != nullptr; }, 90));
		const std::size_t Stage = Walk.Scene->MapStage();
		// One ended, the next follows; all ended, none does.
		End(Walk, FClassicQuestion::EAnswer::EndsScene);
		REQUIRE(Walk.Until([&] { return First < Story.Row(); }, 200));
		REQUIRE(Walk.Scene->StoryScenes() != nullptr);
		CHECK(Story.Chosen()->Part != FirstPart);
		const int32 Second = Story.Row();
		End(Walk, FClassicQuestion::EAnswer::EndsAll);
		REQUIRE(Walk.Until([&] { return Walk.Scene->StoryScenes() == nullptr; }, 200));

		// The same stage, as it was, all dark until the menu has opened the archive again.
		CHECK(Walk.Scene->MapStage() == Stage);
		CHECK(Walk.Player().HitPoints == Came);
		for (int32 Frames = 0; Frames < 300 && Screen(Walk) == nullptr; ++Frames)
		{
			CHECK(Walk.Screens().Fade.Opacity() == 0xFF);
			Walk.Run(1);
		}
		REQUIRE(Walk.Until([&] { return Chooses(Walk); }, 60));
		CHECK(Story.Row() == Second);
		CHECK(Story.Told[0] == FStoryTold{1, 2});
		CHECK(Walk.Scene->StoryNow().Told() == FStoryTold{1, 2});
		CHECK(Walk.Scene->StoryNow().Chapter() == 1);

		// Left, the menu's list is there again, and from it the play.
		Walk.Run(1, {MenuCancel});
		REQUIRE(Walk.Until(Choosing, 120));
		CHECK_FALSE(Menu.Hidden());
		CHECK_FALSE(Walk.Screens().PlayerPanel.Hidden());
		CHECK(Menu.Choice() == FPauseMenu::Scenes);
		Walk.Run(10);
		Walk.Run(1, {MenuCancel});
		REQUIRE(Walk.Until([&] { return !Walk.Objects().MenuAsked(); }, 300));
		CHECK(Walk.Screens().Fade.Opacity() == 0);
	}
}

TEST_CASE("The staff roll goes by over the archive, and may be left", "[Games][GameData][Archive]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = InAttic(Found, {1, 5});
	FStoryArchive& Story = Table(Walk);
	Story.bAllOpen = true;
	for (const FArchiveCell& Cell : FStoryArchive::Cells(false))
	{
		if (Cell.Part == FStoryArchive::StaffRoll)
		{
			for (int32 Column = 0; Column < Cell.Column; ++Column) { Story.GoAcross(1); }
			while (Story.Row() != Cell.Row) { REQUIRE(Story.GoDown()); }
		}
	}
	REQUIRE(Story.Chosen() != nullptr);
	REQUIRE(Story.Chosen()->Part == FStoryArchive::StaffRoll);
	REQUIRE(Walk.Scene->Objects()->Objects().AskArchive());
	REQUIRE(Walk.Until([&] { return Chooses(Walk); }, 120));
	Take(Walk, 0, 0x465);
	REQUIRE(Walk.Until([&] { return Screen(Walk)->Rolls(); }, 60));
	Walk.Run(300);
	REQUIRE(Screen(Walk)->Rolls());
	constexpr std::size_t RollView = 0x51;
	CHECK_FALSE(Walk.Frame.Views()[RollView].Items.empty());
	CHECK(Walk.Scene->StoryScenes() == nullptr);
	Walk.Run(1, {Pause});
	REQUIRE(Walk.Until([&] { return Chooses(Walk); }, 120));
	CHECK(Walk.Frame.Views()[RollView].Items.empty());
	CHECK_FALSE(Story.bAsked);
}

TEST_CASE("The scenes of an event told are to be seen in the archive from then on", "[Games][GameData][Archive]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	for (int32 Character = 0; Character < FStoryArchive::Columns; ++Character)
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, Character, 1, {}, {}, 1);
		FStoryTold Before = Walk.Scene->StoryNow().Told();
		CHECK(Before == FStoryTold{});
		std::size_t Open = 0;
		for (int32 Event = 0; Event <= 22; ++Event)
		{
			INFO("book " << Character << ", event " << Event);
			REQUIRE_FALSE(Walk.Scene->PlayStory(*Walk.Files, Walk.Platform, Event));
			Walk.Scene->PassOverScenes();
			Walk.Run(1);
			REQUIRE(Walk.CloseMessages(10));
			REQUIRE(Walk.Until([&] { return Walk.Scene->StoryScenes() == nullptr && !Walk.Scene->IsAway(); }, 200));
			const FStoryTold& Told = Walk.Scene->StoryNow().Told();
			CHECK(Before < Told);
			Before = Told;
			const FStoryArchive& Story = Table(Walk);
			CHECK(Story.Told[static_cast<std::size_t>(Character)] == Told);
			const auto Now = static_cast<std::size_t>(std::ranges::count_if(FStoryArchive::Cells(false),
				[&](const FArchiveCell& Cell) { return Cell.Column == Character && Story.IsOpen(Cell); }));
			CHECK(Open < Now);
			Open = Now;
		}
		// The whole of it, up to what comes after the stories.
		CHECK(Open == static_cast<std::size_t>(std::ranges::count_if(FStoryArchive::Cells(false),
			[&](const FArchiveCell& Cell) { return Cell.Column == Character && Cell.Flag < 0; })));
	}
}

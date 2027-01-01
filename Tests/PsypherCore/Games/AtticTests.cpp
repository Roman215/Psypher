#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Story/GameSave.h"
#include "Support/InterfaceTexts.h"
#include "Support/RoundWalk.h"

#include <algorithm>
#include <cmath>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using enum ELogicalInput;

	/** A game in Alice's attic, come to by its door or out of the book played last. */
	FRoundWalk InAttic(const FFoundRelease& Found, std::unique_ptr<FGameSave> Game, bool bOutOfBook)
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
		Walk.Scene->Play(std::move(Game));
		Walk.bWatchesScenes = true;
		const auto Failed = Walk.Scene->OpenAttic(*Walk.Files, Walk.Platform, bOutOfBook);
		INFO((Failed ? Failed->Message : std::string()));
		REQUIRE_FALSE(Failed);
		Walk.ToAttic();
		return Walk;
	}

	const FAttic& Attic(const FRoundWalk& Walk) { return *Walk.Objects().Attic; }
	float Across(const FRoundWalk& Walk) { return Walk.Player().Body.Motion.Position[0]; }
	bool Stands(const FRoundWalk& Walk) { return Walk.Player().Action() == PlayerAction::Idle; }
	constexpr int32 FirstBookName = 0x349, AskToOpen = 0x368;
}

TEST_CASE("The game's sign stands over the attic, which waits behind it with nothing of the interface up", "[Games][GameData][Attic]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
	Walk.Scene->Play(std::make_unique<FGameSave>());
	Walk.bWatchesScenes = true;
	REQUIRE_FALSE(Walk.Scene->OpenAttic(*Walk.Files, Walk.Platform, false));
	for (int32 Presses = 0; Presses < 20 && !Walk.Scene->ShowsCard(); ++Presses)
	{
		Walk.Run(39);
		Walk.Run(1, {MenuConfirm});
	}
	REQUIRE(Walk.Scene->ShowsCard());
	const FAttic& Waits = Attic(Walk);
	int32 Frames = 0;
	for (; Walk.Scene->ShowsCard(); ++Frames)
	{
		REQUIRE(Frames < 900);
		CHECK(Waits.Name.Line == -1);
		for (std::size_t View = 0; View < Walk.Frame.Views().size(); ++View)
		{
			INFO("view " << View << ", frame " << Frames);
			REQUIRE(TextsOf(Walk.Frame, static_cast<int32>(View)).empty());
		}
		Walk.Run(1);
	}
	CHECK(60 < Frames);
}

TEST_CASE("Alice comes in by her attic's door, takes up the book that lies there, and opens it in her chair", "[Games][GameData][Attic]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America})
	{
		PSYPHER_REQUIRE_RELEASE(Found, Id);
		FRoundWalk Walk = InAttic(Found, std::make_unique<FGameSave>(), false);
		CHECK(Walk.Player().Character == PlayerCharacter::Alice);
		CHECK(Attic(Walk).Lying == 1);
		// The time on the way here is the game's alone.
		CHECK(0 < Walk.Scene->PlayedGame()->Frames);
		CHECK(std::ranges::all_of(Walk.Scene->PlayedGame()->Books, [](const FGameSave::FBook& Book) { return Book.Frames == 0; }));

		// The door opens and shuts behind her before she is seen.
		Walk.Run(90);
		CHECK(Across(Walk) < 0.0f);
		REQUIRE(Walk.Until([&] { return Stands(Walk); }, 300));
		CHECK(std::fabs(Across(Walk) - 85.0f) < 2.0f);
		CHECK_FALSE(Attic(Walk).Plate);

		// The book's name and its plate come up as she stands at it.
		REQUIRE(Walk.Until([&] { return Attic(Walk).Plate.has_value(); }, 400, {Right}));
		CHECK(*Attic(Walk).Plate == 0);
		CHECK(Attic(Walk).Name.Line == FirstBookName);
		REQUIRE(Walk.Until([&] { return Stands(Walk); }, 60));
		Walk.Run(1, {Down});
		REQUIRE(Walk.Until([&] { return Stands(Walk); }, 600));
		CHECK(Walk.Scene->Memory().Progress.PrefixFlags.test(GameFlag::BookPickedUp));
		CHECK(Attic(Walk).Name.Line == -1);

		// With it she goes to her chair, wherever that is, and is asked whether it is to be opened.
		Walk.Run(1, {Up});
		REQUIRE(Walk.Until([&] { return Walk.Screens().Question.Running(); }, 900));
		CHECK(Walk.Screens().Question.Message() == AskToOpen);
		CHECK(std::fabs(Across(Walk) - Attic(Walk).Chair[0]) < 1.0f);
		Walk.Run(10);
		Walk.Run(1, {MenuCancel});
		REQUIRE(Walk.Until([&] { return Walk.Screens().Question.Closed(); }, 120));
		Walk.Run(30);
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Walk.Screens().Question.Running(); }, 60));
		Walk.Run(10);
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Walk.Scene->ShowsCard(); }, 400));
		CHECK(Walk.Objects().Attic == nullptr);
		CHECK(Walk.Scene->PlayedRound().Character == PlayerCharacter::Gwendolyn);
		CHECK(Walk.Scene->PlayedGame()->Flags.test(GameFlag::BookPickedUp));
		CHECK(Walk.Scene->Memory().Progress.PrefixFlags.test(GameFlag::BookPickedUp));
	}
}

TEST_CASE("Alice comes out of a book seated with it, and lays it down among the others, which make room", "[Games][GameData][Attic]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Game = std::make_unique<FGameSave>();
	for (std::size_t Book : {1, 2, 3})
	{
		Game->Flags.set(GameFlag::BookLies + Book);
	}
	FGameSave::FBook& His = Game->Books[PlayerCharacter::Cornelius];
	His.bPlayed = true;
	His.Story = {3, 3, FStory::EAct::InArea, 2, 40};
	His.Player.Level = 11;
	Game->LastBook = PlayerCharacter::Cornelius;
	FRoundWalk Walk = InAttic(Found, std::move(Game), true);
	CHECK(Attic(Walk).Lying == 4);
	CHECK(Attic(Walk).Standing[1].Played == 3);
	CHECK(Attic(Walk).Standing[1].Act == 2);
	CHECK(Attic(Walk).Standing[1].Level == 11);
	CHECK(Attic(Walk).Standing[1].Place == PlaceLine(40));

	// Seated at first, she gets up by herself once all lies still.
	Walk.Run(60);
	CHECK(Across(Walk) == 530.0f);
	CHECK_FALSE(Stands(Walk));
	REQUIRE(Walk.Until([&] { return Stands(Walk); }, 600));

	// Down among the others it goes, and its plate with it.
	REQUIRE(Walk.Until([&] { return Across(Walk) < 400.0f; }, 600, {Left}));
	REQUIRE(Walk.Until([&] { return Stands(Walk); }, 60));
	const float Laid = Across(Walk);
	Walk.Run(1, {Down});
	REQUIRE(Walk.Until([&] { return Stands(Walk); }, 300));
	Walk.Run(90);
	REQUIRE(Attic(Walk).Plate);
	CHECK(*Attic(Walk).Plate == PlayerCharacter::Cornelius);
	CHECK(Attic(Walk).Name.Line == FirstBookName + PlayerCharacter::Cornelius);
	CHECK(std::fabs(Attic(Walk).Name.Place[0] - Laid) < 20.0f);
	std::vector<std::array<float, 2>> Reaches;
	for (const FRefinedObject* Body : Walk.Objects().Objects())
	{
		if (Body->ObjectType == 4 && Body->Variant == 0)
		{
			const FLyingBook Lies{Body->Body.Motion.Position[0], Body->Facing()};
			Reaches.push_back({Lies.Across - Lies.Leftward(), Lies.Across + Lies.Rightward()});
		}
	}
	REQUIRE(Reaches.size() == 4);
	for (std::size_t One = 0; One < Reaches.size(); ++One)
	{
		for (std::size_t Other = One + 1; Other < Reaches.size(); ++Other)
		{
			CHECK((Reaches[One][1] <= Reaches[Other][0] + 1.0f || Reaches[Other][1] <= Reaches[One][0] + 1.0f));
		}
	}
}

TEST_CASE("Alice takes her cat up, sits with it and lets it down", "[Games][GameData][Attic]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = InAttic(Found, std::make_unique<FGameSave>(), false);
	constexpr int32 CatName = 0x357;
	REQUIRE(Walk.Until([&] { return Stands(Walk); }, 600));
	const auto TakeCat = [&]
	{
		for (int32 Tries = 0; Tries < 40 && Walk.Player().Action() != 105; ++Tries)
		{
			// Wherever it strolls to, she goes after it.
			const FRefinedObject* Cat = nullptr;
			for (const FRefinedObject* Body : Walk.Objects().Objects())
			{
				Cat = Body->ObjectType == 4 && Body->Variant == 1 ? Body : Cat;
			}
			REQUIRE(Cat != nullptr);
			const ELogicalInput Way = Cat->Body.Motion.Position[0] < Across(Walk) ? Left : Right;
			Walk.Until([&] { return Attic(Walk).Name.Line == CatName; }, 60, {Way});
			Walk.Run(1, {Down});
		}
		return Walk.Player().Action() == 105;
	};
	REQUIRE(TakeCat());
	REQUIRE(Walk.Until([&] { return Stands(Walk); }, 600));
	CHECK(Attic(Walk).Help == 0x363);
	Walk.Run(1, {Up});
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == 101; }, 900));
	// It asks whether she would see the old films: the archive of the story, which gives the attic back as it goes.
	constexpr int32 SeeFilms = 0x36F;
	REQUIRE(Walk.Until([&] { return Walk.Screens().Question.Running(); }, 60));
	CHECK(Walk.Screens().Question.Message() == SeeFilms);
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	REQUIRE(Walk.Until([&] { return Walk.Screens().Archive != nullptr && Walk.Screens().Archive->Shown(); }, 200));
	Walk.Run(60);
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Archive == nullptr; }, 200));
	Walk.Run(60);
	CHECK(Walk.Player().Action() == 101);
	CHECK(Attic(Walk).Asked == EAtticScreen::None);
	CHECK(Attic(Walk).Help == 0x365);
	CHECK(Walk.Screens().Question.Closed());
	// Down puts it off her lap, then up from the chair.
	Walk.Run(1, {Down});
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == 107; }, 60));
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == 101; }, 300));
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return Stands(Walk); }, 300));
}

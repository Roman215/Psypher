#include "Simulation/Items/RewardChest.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Support/RoundWalk.h"

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr int32 Elrit = 2;
	/** The view the numbers of what foes lose rise in. */
	constexpr int32 NumbersView = 44;
	/** The message of an entry added to the text archive. */
	constexpr int32 TextAdded = 118;

	/** The chests about her of a battle's grade. */
	std::vector<const FRewardChest*> GradedChests(FRoundWalk& Walk)
	{
		std::vector<const FRewardChest*> Found;
		Walk.Player().Objects->ForEach([&](FRefinedObject& Object)
		{
			if (Object.ObjectType == FRewardChest::Type && 0 <= static_cast<const FRewardChest&>(Object).Grade())
			{
				Found.push_back(&static_cast<const FRewardChest&>(Object));
			}
		});
		return Found;
	}
}

TEST_CASE("The battle won, its foes still standing fall and their shots go", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE08", "PORTAL00");
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	const auto Flying = [&]() -> const FRefinedShot*
	{
		const auto Loosed = std::ranges::find_if(Objects.Objects(), [](const FRefinedObject* Object)
		{
			return Object->bArranged && Object->AsShot() != nullptr && Object->Action() == ShotAction::Flight;
		});
		return Loosed != Objects.Objects().end() ? (*Loosed)->AsShot() : nullptr;
	};
	REQUIRE(Walk.Until([&]
	{
		Walk.Player().HitPoints = Walk.Player().MostHitPoints();
		return Flying() != nullptr;
	}, 3000));
	const FRefinedShot* Shot = Flying();
	Objects.WinHere();
	Walk.Run(1);
	CHECK(Shot->Action() == ShotAction::Vanish);
	Walk.Run(1);
	CHECK(std::ranges::none_of(Objects.Objects(), [](FRefinedObject* Object)
	{
		return Object->bArranged && Object->AsEnemy() != nullptr && Object->HitPoints != 0;
	}));
}

TEST_CASE("A round's boss felled is a battle won, and has no grade on the round's map", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Valentine = 1, BossBattle = 2;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Valentine);
	const auto Boss = std::ranges::find_if(Walk.Round().Stages(), [](const FRoundStages::FStage& Stage)
	{ return Stage.Fields != nullptr && Stage.Fields->StageBattle == BossBattle; });
	REQUIRE(Boss != Walk.Round().Stages().end());
	const int32 Battle = Boss->Battle;
	Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Valentine, Boss->Item->Label);
	FStageGrades& Grades = Walk.Exits().Memory.Grades;
	CHECK(Grades.Best(PlayerCharacter::Gwendolyn, Valentine, Battle) == -1);
	Walk.Win();
	CHECK(Walk.Exits().Memory.HasWon(Battle));
	CHECK(Grades.Best(PlayerCharacter::Gwendolyn, Valentine, Battle) == -1);
}

TEST_CASE("A battle won is told beside her part by part, and its chest comes once its results are gone", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	const bool bHurried = GENERATE(false, true);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE08", "PORTAL00");
	const FStageScreens& Screens = Walk.Screens();
	const FResultsScreen& Results = Screens.Results;

	// Her strikes are counted as they land, and what each takes rises over the foe struck.
	int32 MostStrikes = 0;
	bool bNumbered = false, bNumbersDrawn = false;
	Walk.Win([&]
	{
		MostStrikes = std::max(MostStrikes, Screens.Chain.Strikes());
		bNumbered = bNumbered || !Screens.Numbers.All().empty();
		bNumbersDrawn = bNumbersDrawn || !Walk.Frame.Views()[NumbersView].Items.empty();
	});
	CHECK(0 < MostStrikes);
	CHECK(bNumbered);
	CHECK(bNumbersDrawn);
	CHECK(GradedChests(Walk).empty());

	// No menu opens while the battle closes.
	REQUIRE(Walk.Until([&] { return Results.Running(); }, 900));
	Walk.Run(1, {ELogicalInput::Triangle});
	Walk.Run(10);
	CHECK(Screens.Menu.Closed());
	const FEncounterScore& Score = Results.Score();
	CHECK(Score.Grade <= 5);
	CHECK(Results.Chain().Value == MostStrikes);
	CHECK(Results.Part() == FResultsScreen::TimeAndChain);

	std::vector<int32> Parts{FResultsScreen::TimeAndChain};
	const auto Notes = [&]
	{
		const int32 Part = Results.Running() ? Results.Part() : -1;
		if (Parts.back() != Part)
		{
			Parts.push_back(Part);
		}
	};
	if (bHurried)
	{
		// A press hurries every part along, the score shown whole at once, and the screen goes by itself.
		Walk.Run(1, {ELogicalInput::Circle});
		Notes();
		CHECK(Results.MainScore().Shown == static_cast<int32>(Score.Score));
		REQUIRE(Walk.Until([&] { Notes(); return Results.Closed(); }, 300));
		CHECK(std::ranges::is_sorted(Parts.begin(), Parts.end() - 1));
		CHECK(Parts.end()[-2] == FResultsScreen::Coins);
		CHECK(Parts.back() == -1);
	}
	else
	{
		// Each part comes a while after the one before, the numbers rolling up to what they tell.
		REQUIRE(Walk.Until([&] { Notes(); return Results.Part() == FResultsScreen::MainPage; }, 3000));
		CHECK(Parts == std::vector<int32>{FResultsScreen::TimeAndChain, FResultsScreen::Scores, FResultsScreen::Thresholds,
			FResultsScreen::Grade, FResultsScreen::Treasures, FResultsScreen::Coins, FResultsScreen::MainPage});
		Walk.Run(120);
		CHECK(Results.Part() == FResultsScreen::MainPage);
		CHECK(GradedChests(Walk).empty());
		CHECK(Results.MainScore().Shown == static_cast<int32>(Score.Score));
		CHECK(Results.Chain().Shown == Results.Chain().Value);
		for (const FRollingNumber& Asked : Results.Asked())
		{
			CHECK(Asked.Shown == Asked.Value);
		}

		// The list of what was scored is a page away, and back.
		Walk.Run(1, {ELogicalInput::MenuTriangle});
		Walk.Run(1);
		CHECK(Results.ShowsScorePage());
		CHECK(Results.Chosen() == 0);
		if (1 < Results.Listed().size())
		{
			Walk.Run(1, {ELogicalInput::LookDown});
			Walk.Run(1);
			CHECK(Results.Chosen() == 1);
		}
		Walk.Run(1, {ELogicalInput::MenuTriangle});
		Walk.Run(1);
		CHECK_FALSE(Results.ShowsScorePage());
		Walk.Run(1, {ELogicalInput::Circle});
		REQUIRE(Walk.Until([&] { return Results.Closed(); }, 300));
	}

	// Its chest stands beside her, as the battle was graded; the text it gives straight to her is told, and once that
	// is closed the menu opens again.
	REQUIRE(Walk.Until([&] { return !GradedChests(Walk).empty(); }, 120));
	const std::vector<const FRewardChest*> Chests = GradedChests(Walk);
	REQUIRE(Chests.size() == 1);
	CHECK(Chests.front()->Grade() == static_cast<int32>(Score.Grade));
	REQUIRE(Walk.Until([&] { return !Walk.Scene->Objects()->Arrangement()->State().HoldsDoors(); }, 600));
	REQUIRE(Walk.Until([&] { return Screens.Message.Waits(); }, 240));
	CHECK(Screens.Message.Message() == TextAdded);
	REQUIRE(Walk.CloseMessages(0));
	Walk.Run(1, {ELogicalInput::Triangle});
	REQUIRE(Walk.Until([&] { return Screens.Menu.Running(); }, 120));
}

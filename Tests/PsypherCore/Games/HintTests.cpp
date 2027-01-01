#include "Presentation/Interface/InterfaceLines.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>

using namespace Psypher;
using namespace Psypher::Tests;
using namespace Psypher::Presentation;

namespace
{
	constexpr int32 StageView = 46;
	constexpr int32 DrinkHealing = 0, PlantSeed = 11, EatFruit = 24, HealingTonic = 382;
	constexpr int32 Seed = 1, Fruit = 8;
	constexpr float AtTheRest = 900.0f;

	/** The bubble of a hint that is up (none: it is not). */
	const FHintBubble* Bubble(const FPlay& Play, int32 Number)
	{
		const auto& Bubbles = Play.Scene->Objects()->Objects().Hints.Bubbles();
		const auto Found = std::ranges::find_if(Bubbles, [Number](const auto& Each) { return Each->Number == Number && Each->Running(); });
		return Found != Bubbles.end() ? Found->get() : nullptr;
	}

	/** How many of the interface's sprites are drawn where a bubble stands. */
	std::size_t Drawn(const FPlay& Play, const FHintBubble& Hint)
	{
		const std::array<float, 2> Place = Hint.Place().value();
		return static_cast<std::size_t>(std::ranges::count_if(Play.Frame.Views()[StageView].Items, [&Place](const FDisplayItem& Item)
		{
			const auto* Sprite = std::get_if<FSpriteDrawItem>(&Item);
			return Sprite != nullptr && std::fabs(Sprite->World.Rows[3][0] - Place[0]) < 2.5f
				&& std::fabs(Sprite->World.Rows[3][1] - Place[1]) < 2.5f;
		}));
	}
}

TEST_CASE("What would help her is told over her until she does it, then never again", "[Interface][Hints][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, AtTheRest);
	FRefinedPlayer& Her = Play.Player();
	const FHints& Hints = Play.Scene->Objects()->Objects().Hints;
	const int32 Place = Her.StoreItem(HealingTonic, 0);
	REQUIRE(0 <= Place);
	Play.Run(300);
	CHECK(Bubble(Play, DrinkHealing) == nullptr);

	// Hurt, with a tonic in her bag: the hint comes after a while, its words once the bubble stands.
	Her.HitPoints = Her.MostHitPoints() / 3;
	Play.Run(180);
	CHECK(Hints.OverHer() == nullptr);
	Play.Run(20);
	REQUIRE(Hints.OverHer() != nullptr);
	CHECK_FALSE(Hints.OverHer()->ShowsWords());
	REQUIRE(Play.Until([&] { return Bubble(Play, DrinkHealing) != nullptr; }));
	Play.Run(30);
	const FHintBubble* Shown = Bubble(Play, DrinkHealing);
	REQUIRE(Shown == Hints.OverHer());
	CHECK(Shown->Place().value()[1] < Her.Body.Motion.Position[1] - 200.0f);
	CHECK(Drawn(Play, *Shown) == 1);

	// The player may put them off.
	bool& bNoTips = Play.Scene->Objects()->Objects().Settings.Options.bNoTips;
	bNoTips = true;
	Play.Run(90);
	CHECK(Drawn(Play, *Bubble(Play, DrinkHealing)) == 0);
	bNoTips = false;
	Play.Run(30);
	CHECK(Drawn(Play, *Bubble(Play, DrinkHealing)) == 1);

	// Healed, it is no longer asked once its turn is over.
	Her.HitPoints = Her.MostHitPoints();
	REQUIRE(Play.Until([&] { return Hints.OverHer() == nullptr; }));
	CHECK_FALSE(FHints::Told(Her, DrinkHealing));
	Her.HitPoints = Her.MostHitPoints() / 3;
	REQUIRE(Play.Until([&] { return Bubble(Play, DrinkHealing) != nullptr; }));

	// Drunk, it has been told for good.
	Her.HandItem(Place);
	REQUIRE(Play.Until([&] { return FHints::Told(Her, DrinkHealing); }));
	REQUIRE(Play.Until([&] { return Hints.OverHer() == nullptr; }));
	Her.StoreItem(HealingTonic, 0);
	Her.HitPoints = Her.MostHitPoints() / 3;
	CHECK_FALSE(Play.Until([&] { return Bubble(Play, DrinkHealing) != nullptr; }));
}

TEST_CASE("A seed she has the phozons for and a fruit in her bag are told of, each in its turn", "[Interface][Hints][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, AtTheRest);
	FRefinedPlayer& Her = Play.Player();
	REQUIRE(0 <= Her.StoreItem(Seed, 0));
	Her.Stock = SeedNeed(Seed) - 1;
	CHECK_FALSE(Play.Until([&] { return Bubble(Play, PlantSeed) != nullptr; }));
	Her.Stock = SeedNeed(Seed);
	REQUIRE(Play.Until([&] { return Bubble(Play, PlantSeed) != nullptr; }));
	REQUIRE(0 <= Her.StoreItem(Fruit, 0));
	REQUIRE(Play.Until([&] { return Bubble(Play, EatFruit) != nullptr; }));
	REQUIRE(Play.Until([&] { return Bubble(Play, PlantSeed) != nullptr; }));
}

TEST_CASE("A chest tells what may be done with it while she is near, until one has been opened", "[Interface][Hints][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, AtTheRest);
	FRefinedPlayer& Her = Play.Player();
	FRefinedObjects& Objects = Play.Scene->Objects()->Objects();
	const std::array<float, 2> At = Her.Body.Motion.Position;
	const auto Put = [&](float Beside) { return Objects.MakeChest(0, {At[0] + Beside, At[1]}, {0.0f, 0.0f}); };
	FRewardChest* Chest = Put(60.0f);
	REQUIRE(Chest != nullptr);
	REQUIRE(Play.Until([&] { return Bubble(Play, HintNumber::Chest) != nullptr; }));
	CHECK(Bubble(Play, HintNumber::Chest)->Body() == Chest);

	// It goes as she does, and comes again.
	Her.Body.Motion.Position[0] = At[0] - 400.0f;
	REQUIRE(Play.Until([&] { return Bubble(Play, HintNumber::Chest) == nullptr; }));
	Her.Body.Motion.Position[0] = At[0];
	REQUIRE(Play.Until([&] { return Bubble(Play, HintNumber::Chest) != nullptr; }));
	CHECK_FALSE(FHints::Told(Her, HintNumber::Chest));

	REQUIRE(Play.Until([&] { return Chest->Released(); }, ELogicalInput::Tap));
	CHECK(FHints::Told(Her, HintNumber::Chest));
	const auto Hangs = [&] { return std::ranges::any_of(Objects.Hints.Bubbles(), [](const auto& Each) { return Each->Number == HintNumber::Chest; }); };
	REQUIRE(Play.Until([&] { return !Hangs(); }));
	REQUIRE(Put(-80.0f) != nullptr);
	CHECK_FALSE(Play.Until(Hangs));
}

TEST_CASE("A wild rose's phozons are counted over it while she is near, once its hint is gone", "[Interface][Hints][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, AtTheRest);
	FRefinedPlayer& Her = Play.Player();
	FRefinedObjects& Objects = Play.Scene->Objects()->Objects();
	const FRefinedObject* Rose = nullptr;
	REQUIRE(Play.Until([&]
	{
		const auto& All = Objects.Objects();
		const auto Found = std::ranges::find_if(All, [](const FRefinedObject* Body) { return Body->PhozonsToGive().has_value(); });
		Rose = Found != All.end() ? *Found : nullptr;
		return Rose != nullptr;
	}));
	const auto Left = [&Rose] { return Rose->PhozonsToGive().value()[0]; };
	const int32 Whole = Rose->PhozonsToGive().value()[1];
	REQUIRE(1 < Whole);
	CHECK(Left() == Whole);
	const auto Counted = [&](int32 Count)
	{
		const std::array<FLineFilling, 2> Figures{Count, Whole};
		return Play.Shown(StageView, FillLine(Play.Lines[0x9E], Figures), EGameFont::A);
	};

	// Its hint stands there as long as it hangs.
	const std::array<float, 2> At = Rose->Body.Motion.Position;
	Her.Body.Motion.Position[0] = At[0] + 30.0f;
	Play.Run(60);
	CHECK(Objects.Hints.HangsOver(*Rose));
	CHECK(Counted(Whole) == 0);
	Objects.Hints.LetGo(*Rose);
	Play.Run(60);
	CHECK(Counted(Whole) == 1);

	Her.Body.Motion.Position[0] = At[0] - 600.0f;
	Play.Run(5);
	CHECK(Counted(Whole) == 0);
	Her.Body.Motion.Position[0] = At[0] + 30.0f;
	Play.Run(60);
	CHECK(Counted(Whole) == 1);

	// A seed planted beside it takes them.
	const FWorldItem* Dropped = Objects.MakeWorldItem(Seed, 0, {At[0] + 60.0f, At[1]}, {0.0f, 0.0f});
	REQUIRE(Dropped != nullptr);
	FWorldItem* Planted = Objects.LeaveItem(*Dropped);
	REQUIRE(Planted != nullptr);
	Planted->ReadiedAction = FWorldItem::Planted;
	REQUIRE(Play.Until([&] { return Left() < Whole; }));
	CHECK(Counted(Left()) == 1);
	CHECK(Counted(Whole) == 0);
}

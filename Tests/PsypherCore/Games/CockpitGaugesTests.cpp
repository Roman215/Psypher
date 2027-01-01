#include "Games/RefinedSpriteResource.h"
#include "Presentation/Interface/StageCockpit.h"
#include "Simulation/Items/WorldItem.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <cmath>

using namespace Psypher;
using namespace Psypher::Tests;
using namespace Psypher::Presentation;

namespace
{
	constexpr int32 StageView = 46, PictureView = 49;

	/** How many of the interface's sprites stand at a place in a view, a step aside or so. */
	std::size_t StandingAt(const FDisplayFrame& Frame, int32 View, float X, float Y)
	{
		std::size_t Found = 0;
		for (const FDisplayItem& Item : Frame.Views()[static_cast<std::size_t>(View)].Items)
		{
			const auto* Sprite = std::get_if<FSpriteDrawItem>(&Item);
			Found += Sprite != nullptr && std::fabs(Sprite->World.Rows[3][0] - X) < 2.5f
				&& std::fabs(Sprite->World.Rows[3][1] - Y) < 0.5f ? 1 : 0;
		}
		return Found;
	}

	/** How far what stands at a place has gone from its first keyframe, for each that has gone any way. */
	std::vector<float> Filled(const FDisplayFrame& Frame, int32 View, float X, float Y)
	{
		std::vector<float> Shares;
		for (const FDisplayItem& Item : Frame.Views()[static_cast<std::size_t>(View)].Items)
		{
			const auto* Sprite = std::get_if<FSpriteDrawItem>(&Item);
			if (Sprite != nullptr && std::fabs(Sprite->World.Rows[3][0] - X) < 2.5f && std::fabs(Sprite->World.Rows[3][1] - Y) < 0.5f
				&& Sprite->Progress[0] != 0.0f)
			{
				Shares.push_back(Sprite->Progress[0]);
			}
		}
		return Shares;
	}

	/** A battle of bears. */
	FPlay AtBears(const FFoundRelease& Found, EReleaseId Release)
	{
		FStageRound Round;
		Round.Character = PlayerCharacter::Gwendolyn;
		Round.Number = 2;
		return FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	}

	std::vector<const FRefinedObject*> Enemies(const FPlay& Play)
	{
		std::vector<const FRefinedObject*> Here;
		for (const FRefinedObject* Body : Play.Player().Objects->Objects())
		{
			if (Body->IsEnemy() && Body->Appeared() && Body->HitPoints != 0)
			{
				Here.push_back(Body);
			}
		}
		return Here;
	}
}

TEST_CASE("Small gauges stand by her and her foes, as the player chooses", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = AtBears(Found, Release);
	FRefinedPlayer& Player = Play.Player();
	REQUIRE(Play.Until([&] { return !Enemies(Play).empty(); }));
	const auto Gauges = [&](const FRefinedObject& Body)
	{
		const std::array<float, 2>& Place = Body.Body.Motion.Position;
		return StandingAt(Play.Frame, StageView, Player.Objects->NearerTheView(Place[0]), Place[1]);
	};
	const auto Seen = [&]
	{
		const std::vector<const FRefinedObject*> Foes = Enemies(Play);
		return !Foes.empty() && std::ranges::all_of(Foes, [&](const FRefinedObject* Foe) { return Gauges(*Foe) == 1; });
	};
	const auto Unseen = [&]
	{
		return std::ranges::all_of(Enemies(Play), [&](const FRefinedObject* Foe) { return Gauges(*Foe) == 0; });
	};
	Play.Run(60);
	// Hers comes up once she has lost something.
	Player.HitPoints = Player.MostHitPoints();
	CHECK(Seen());
	Player.HitPoints = Player.MostHitPoints() / 2;
	Play.Run(60);
	// Her POW's and her hit points', each a side of hers.
	CHECK(Gauges(Player) == 2);
	Player.HitPoints = Player.MostHitPoints() * 7 / 10;
	Play.Run(1);
	const std::array<float, 2>& Stands = Player.Body.Motion.Position;
	const std::vector<float> Fills = Filled(Play.Frame, StageView, Stands[0], Stands[1]);
	CHECK(std::ranges::any_of(Fills, [&](float Share) { return std::fabs(Share - Player.HitPointShare()) < 0.02f; }));

	uint8& Choice = Player.Objects->Settings.Options.SmallGauges;
	for (const auto& [Chosen, bHers, bFoes] : {std::tuple{uint8{1}, true, false}, std::tuple{uint8{2}, false, true},
		std::tuple{uint8{3}, false, false}, std::tuple{uint8{0}, true, true}})
	{
		Choice = Chosen;
		Player.HitPoints = Player.MostHitPoints() / 2;
		Play.Run(100);
		CAPTURE(Chosen);
		CHECK((Gauges(Player) != 0) == bHers);
		CHECK((bFoes ? Seen() : Unseen()));
	}
}

TEST_CASE("A guard kept up shows what is left of it", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1200.0f);
	const FRefinedPlayer& Player = Play.Player();
	const auto Shown = [&]
	{
		// Gwendolyn's, from her middle: over her by twice her width and 32 more, and moved as her own parameters say.
		const FRefinedParameters& Parameters = Player.Objects->Parameters();
		const std::array<float, 2>& Place = Player.Body.Motion.Position;
		return StandingAt(Play.Frame, StageView, Place[0] + Parameters.Float(6583) * Player.Facing(),
			Place[1] - Player.ScaledWidth() * 2.0f - 32.0f + Parameters.Float(6584));
	};
	Play.Run(40);
	CHECK(Shown() == 0);
	REQUIRE(Play.Until([&] { Play.Run(60, {ELogicalInput::Guard}); return Player.OnGuard(); }));
	CHECK(Shown() == 1);
	Play.Run(60);
	REQUIRE_FALSE(Player.OnGuard());
	CHECK(Shown() == 0);
}

TEST_CASE("Her foes are told of as she meets them, and those of a kind are counted together", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = AtBears(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Sheet = Files->Read("msgsheet/ObjName.fms");
	REQUIRE(Sheet);
	const auto Names = ReadMessageSheet(*Sheet, ReleasePlatform(Release));
	REQUIRE(Names);

	REQUIRE(Play.Until([&] { return 1 < Enemies(Play).size(); }));
	const FRefinedObject& Bear = *Enemies(Play).front();
	const FActorSpawnProperties* Row = RefinedActorSpawnProperties(Bear.ObjectType, Bear.Variant);
	REQUIRE(Row != nullptr);
	REQUIRE(Row->bTold);
	const std::string& Name = Names->Messages[static_cast<std::size_t>(Row->Name)];
	REQUIRE_FALSE(Name.empty());
	INFO(Name);
	const auto Told = [&](std::string_view Words, EGameFont Font) { return Play.Shown(PictureView, Words, Font); };

	bool bNamed = false, bCounted = false;
	for (int32 Tick = 0; Tick < 400; ++Tick)
	{
		Play.Player().HitPoints = Play.Player().MostHitPoints();
		Play.Run(1);
		const std::size_t Rows = Told(Name, EGameFont::A);
		bNamed = bNamed || (Rows != 0 && Told("@vLv" + std::to_string(Bear.Level() + 1), EGameFont::C) != 0);
		bCounted = bCounted || Told("x2", EGameFont::A) != 0 || Told("x3", EGameFont::A) != 0;
	}
	CHECK(bNamed);
	CHECK(bCounted);
	// Nobody new is met: the rows go.
	CHECK(Play.Until([&] { Play.Player().HitPoints = Play.Player().MostHitPoints(); return Told(Name, EGameFont::A) == 0; }));
}

TEST_CASE("The item in her reach is named over it", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 1200.0f);
	constexpr int32 Mulberry = 47;
	const std::array<float, 2> Place = Play.Player().Body.Motion.Position;
	CHECK(Play.Named(StageView, Mulberry) == 0);
	REQUIRE(Play.Player().Objects->MakeWorldItem(Mulberry, 0, {Place[0] + 400.0f, Place[1] - 100.0f}, {0.0f, 0.0f}));
	// Not while the cockpit has yet to come up.
	Play.Run(40);
	CHECK(Play.Named(StageView, Mulberry) == 0);
	Play.Run(120);
	REQUIRE(Play.Player().ItemInReach() != nullptr);
	CHECK_FALSE(Play.Player().ReachesItem());
	const auto Opacity = [&]
	{
		const std::vector<FTextDrawItem> Texts = TextsOf(Play.Frame, StageView);
		REQUIRE(Texts.size() == 1);
		return static_cast<int32>(Texts.front().Colour[3]);
	};
	REQUIRE(Play.Named(StageView, Mulberry) == 1);
	const int32 Dim = Opacity();
	CHECK(Dim < 0xFF);
	for (int32 Walked = 0; Walked < 400 && !Play.Player().ReachesItem(); ++Walked)
	{
		Play.Run(1, {ELogicalInput::Right});
	}
	REQUIRE(Play.Player().ReachesItem());
	CHECK(Dim < Opacity());
	// Taken, it is named no more.
	REQUIRE(Play.Until([&] { Play.Run(20, {ELogicalInput::Down}); return Play.Player().ItemInReach() == nullptr; }));
	CHECK(Play.Named(StageView, Mulberry) == 0);
}

TEST_CASE("How full her bag is stands by her purse as long as she is at her items", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 3640.0f);
	constexpr int32 PowerStone = 252;
	REQUIRE(0 <= Play.Player().StoreItem(PowerStone, 1));
	Play.Player().Inventory.Gold = 12345;
	const FRefinedParameters& Parameters = Play.Player().Objects->Parameters();
	constexpr std::size_t BagPlace = 6046;
	const auto Bag = [&]
	{
		return StandingAt(Play.Frame, PictureView, Parameters.Float(BagPlace) * FStageCockpit::Magnified,
			Parameters.Float(BagPlace + 1) * FStageCockpit::Magnified);
	};
	const auto Purse = [&] { return Play.Shown(PictureView, "12345G", EGameFont::C); };
	// Each is told as it changes, and goes again.
	Play.Run(120);
	CHECK(Bag() != 0);
	CHECK(Purse() == 1);
	Play.Run(400);
	CHECK(Bag() == 0);
	CHECK(Purse() == 0);

	// The ring up, both come after a moment and stay.
	Play.Run(1, {ELogicalInput::Triangle});
	REQUIRE(Play.Until([&] { return Play.Screens().Menu.Running(); }));
	Play.Run(600);
	CHECK(Bag() != 0);
	CHECK(Purse() == 1);
	Play.Run(1, {ELogicalInput::MenuCancel});
	Play.Run(200);
	CHECK(Bag() == 0);
	CHECK(Purse() == 0);
}

#include "Simulation/Items/ItemUse.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Props/StagePiece.h"
#include "Support/RoundWalk.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr int32 Cornelius = 1, Velvet = 4;
	constexpr int32 Slash = 0xA5;
	/** The stages' own messages among the game's lines, by their numbers; the view the foot's line is in. */
	constexpr std::size_t FirstMessage = 1061;
	constexpr int32 FootView = 62;

	/** The pieces of the stage, each with what its file says of it. */
	std::vector<std::pair<const FStageFixtures::FPiece*, FStagePiece*>> PiecesOf(const FRefinedObjects& Objects)
	{
		std::vector<std::pair<const FStageFixtures::FPiece*, FStagePiece*>> Found;
		for (const FStageFixtures::FPiece& Piece : Objects.Fixtures->Pieces)
		{
			Found.push_back({&Piece, Objects.PieceOf(Piece.ItemIndex)});
		}
		return Found;
	}
	FStagePiece* PieceHolding(const FRefinedObjects& Objects, std::string_view Label)
	{
		for (const auto& [Piece, Body] : PiecesOf(Objects))
		{
			if (Piece->Fields.DropLabel == Label)
			{
				return Body;
			}
		}
		return nullptr;
	}
	void Strike(FStagePiece& Piece, int32 Damage)
	{
		FHitRecord Hit;
		Hit.Attack = Slash;
		Hit.Damage = Damage;
		Piece.TakeHit(Hit);
	}
	std::ptrdiff_t LyingItems(const FRefinedObjects& Objects, int32 Item)
	{
		return std::ranges::count_if(Objects.Objects(), [Item](const FRefinedObject* Object)
		{
			return Object->ObjectType == FWorldItem::Type && static_cast<const FWorldItem*>(Object)->Item() == Item;
		});
	}
	/** The line of one of the stages' messages stands at the foot. */
	bool Told(const FPlay& Play, std::size_t Message)
	{
		return Play.Shown(FootView, Play.Lines[FirstMessage + Message], EGameFont::B) == 1;
	}
}

TEST_CASE("The fruit of a forest falls once struck, and stays fallen", "[Games][StagePieces][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	constexpr int32 Elrit = 2, Pomegranate = 201;
	FRoundWalk Walk = FRoundWalk::Begun(Found, Velvet, Elrit, "MAPSTAGE32");
	Walk.WinAll();
	Walk.Run(2);
	const auto Pieces = PiecesOf(Walk.Objects());
	REQUIRE(Pieces.size() == 3);
	for (const auto& [Piece, Body] : Pieces)
	{
		REQUIRE(Body != nullptr);
		CHECK_FALSE(Body->Broken());
		CHECK_FALSE(Body->Message());
		CHECK(Body->Action() == ObjectAction::Idle);
		CHECK(Body->Body.Motion.Position == Piece->Fields.Sprite.Pos);
		CHECK(Body->SpriteForDrawing().Animation == Piece->Fields.Animes[0]);
	}
	FStagePiece* Filled = PieceHolding(Walk.Objects(), "DP_PHOZON_S");
	FStagePiece* Fruit = PieceHolding(Walk.Objects(), "DP_ZAKURO");
	REQUIRE((Filled != nullptr && Fruit != nullptr));
	const auto Phozons = [&] { return Walk.Objects().Phozons().CountIn({}); };
	const int32 Before = Phozons();
	const auto Until = [&](const FStagePiece& Piece) { return Walk.Until([&] { return Piece.Broken(); }, 120); };
	Strike(*Filled, 9999);
	REQUIRE(Until(*Filled));
	CHECK(Walk.Until([&] { return Phozons() == Before + 1; }, 120));
	REQUIRE(LyingItems(Walk.Objects(), Pomegranate) == 0);
	Strike(*Fruit, 9999);
	REQUIRE(Until(*Fruit));
	CHECK(Walk.Until([&] { return LyingItems(Walk.Objects(), Pomegranate) == 1; }, 120));
	Walk.Run(200);
	for (const auto& [Piece, Body] : PiecesOf(Walk.Objects()))
	{
		REQUIRE(Body != nullptr);
		const bool bStruck = Body == Filled || Body == Fruit;
		CHECK(Body->Broken() == bStruck);
		CHECK(Body->SpriteForDrawing().Animation == Piece->Fields.Animes[bStruck ? 1 : 0]);
		CHECK(Body->Body.Motion.Position == Piece->Fields.Sprite.Pos);
	}

	// Come back to, they lie broken from the first, and give nothing more.
	const std::array<int32, 2> Struck{Filled->ItemIndex, Fruit->ItemIndex};
	const std::string Label = Walk.Label();
	const auto Leads = [&](const FStageExit& Exit)
	{
		const FRoundStages::FStage* Behind = Walk.Exits().Behind(Exit);
		return Behind != nullptr ? Behind->Item->Label : std::string();
	};
	for (int32 Way = 0; Way < 2; ++Way)
	{
		const auto Exit = std::ranges::find_if(Walk.Exits().All(), [&](const FStageExit& Each)
		{
			return Walk.Exits().Open(Each) && (Way == 0 ? !Leads(Each).empty() : Leads(Each) == Label);
		});
		REQUIRE(Exit != Walk.Exits().All().end());
		INFO(Walk.Label() << " to " << Leads(*Exit));
		REQUIRE(Walk.GoOut(*Exit));
		Walk.Run(1);
	}
	REQUIRE(Walk.Label() == Label);
	const int32 Again = Phozons();
	for (const auto& [Piece, Body] : PiecesOf(Walk.Objects()))
	{
		REQUIRE(Body != nullptr);
		CHECK(Body->Broken() == (std::ranges::find(Struck, Body->ItemIndex) != Struck.end()));
	}
	Walk.Run(120);
	CHECK(Phozons() == Again);
	CHECK(LyingItems(Walk.Objects(), Pomegranate) == 1);
}

TEST_CASE("A cracked wall gives way to fire alone, and opens the way behind it", "[Games][StagePieces][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Titania = 8, Firestorm = 376, CrackedWall = 1;
	FStageRound Round;
	Round.Character = Cornelius;
	Round.Number = Titania;
	FPlay Play = FPlay::On(Found, EReleaseId::PlayStation4Europe, "Round/COR/7_Titania.orb", "MAPSTAGE36", Round,
		std::array{5000.0f, 480.0f});
	const FRefinedObjects& Objects = Play.Scene->Objects()->Objects();
	Play.Run(60);
	const auto Pieces = PiecesOf(Objects);
	REQUIRE(Pieces.size() == 1);
	FStagePiece& Wall = *Pieces.front().second;
	REQUIRE(Wall.Message() == CrackedWall);
	CHECK(Play.Player().BodyInReach() == &Wall);
	CHECK(Told(Play, CrackedWall));
	const auto Shut = [&]
	{
		const auto Way = std::ranges::find_if(Objects.Exits->All(), [](const FStageExit& Each) { return Each.Portal->PortalHide; });
		REQUIRE(Way != Objects.Exits->All().end());
		return !Objects.Exits->Open(*Way);
	};
	CHECK(Shut());

	// Her sword does nothing to it.
	const int32 Whole = Wall.HitPoints;
	int32 Struck = 0;
	for (int32 Blows = 0; Blows < 12; ++Blows)
	{
		Play.Run(2, {ELogicalInput::Square, ELogicalInput::Tap});
		Play.Run(20);
		Struck += Wall.HitPoints < Whole ? 1 : 0;
	}
	CHECK(Struck == 0);
	CHECK_FALSE(Wall.GivesWay());

	Play.Player().UseItem({Firestorm, 4, Play.Player().Body.Motion.Position, 1.0f, &Play.Player()});
	REQUIRE(Play.Until([&] { return Wall.GivesWay(); }));
	CHECK_FALSE(Wall.Message());
	CHECK(Wall.HitPoints < Whole);
	CHECK_FALSE(Told(Play, CrackedWall));
	if (!Wall.Broken())
	{
		CHECK(Shut());
		Strike(Wall, 9999);
	}
	REQUIRE(Play.Until([&] { return Wall.Broken(); }));
	CHECK(Play.Until([&] { return !Shut(); }));
}

TEST_CASE("Poisoned pools and air ail who comes without an antidote", "[Games][StagePieces][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Endelphia = 7, Titania = 8, Antidote = 375;
	constexpr uint32 Opens = 60;
	const bool bFloor = GENERATE(true, false);
	INFO((bFloor ? "a poisoned pool" : "poisoned air"));
	FRoundWalk Walk = bFloor ? FRoundWalk::Begun(Found, Cornelius, Endelphia, "MAPSTAGE08")
		: FRoundWalk::Begun(Found, Velvet, Titania, "MAPSTAGE03");
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	CHECK(Objects.Fixtures->HasPoisonedFloors() == bFloor);
	CHECK(Objects.Fixtures->HasPoisonedAir() != bFloor);
	FRefinedPlayer& Her = Walk.Player();
	constexpr int32 Status = EffectKind::Poison;
	constexpr std::array<float, 2> Pool{1480.0f, 448.0f};
	if (bFloor)
	{
		// Beside it nothing happens to her.
		Walk.Run(200);
		CHECK_FALSE(Her.HasEffect(Status));
		Her.ComeOut(Pool, 1.0f, false);
	}
	enum class ESpared { No, Antidote, Won };
	const ESpared Spared = GENERATE(ESpared::No, ESpared::Antidote, ESpared::Won);
	if (Spared == ESpared::Antidote)
	{
		Her.UseItem({Antidote, 4, Her.Body.Motion.Position, 1.0f, &Her});
		REQUIRE(Her.HasEffect(EffectKind::Antidote));
	}
	Objects.bWonHere = Spared == ESpared::Won;
	const uint32 Begun = Objects.StageTicks();
	const bool bAils = Walk.Until([&] { return Her.HasEffect(Status); }, 400);
	CHECK(bAils == (Spared == ESpared::No));
	if (bAils)
	{
		// Each touch fills her up to the state by its share: one does not do.
		CHECK(Objects.StageTicks() - std::max(Begun, Opens) > 100);
		const int32 Before = Her.HitPoints;
		CHECK(Walk.Until([&] { return Her.HitPoints < Before; }, 200));
	}
	else
	{
		CHECK(Her.HitPoints == Her.MostHitPoints());
	}
}

TEST_CASE("A stage's sign tells its word while she is there", "[Games][StagePieces][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Valentine = 1;
	constexpr std::size_t Word = 8;
	FStageRound Round;
	Round.Character = Cornelius;
	Round.Number = Valentine;
	FPlay Play = FPlay::On(Found, EReleaseId::PlayStation4Europe, "Round/COR/5_Valentine.orb", "MAPSTAGE16", Round);
	Play.Run(60);
	CHECK(Play.Scene->Objects()->Objects().Fixtures->SignAt(0.0f) == static_cast<int32>(Word));
	CHECK(Told(Play, Word));
}

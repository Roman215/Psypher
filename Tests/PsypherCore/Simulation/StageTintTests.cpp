#include "Simulation/StageTints.h"
#include "Support/Outcome.h"
#include "Support/RefinedStageFiles.h"
#include "Support/RoundWalk.h"
#include "Support/XorShift32.h"

#include <cmath>
#include <set>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr float Endless = 100000.0f;

	/** An area from one colour at its left to another at its right. */
	FCameraEventFields Along(float Left, float Right, FItemColour From, FItemColour To)
	{
		FCameraEventFields Event;
		Event.IgnoreY = true;
		constexpr FItemColour NoFog{255, 255, 255, 0};
		Event.Corners = {{{{Left, -100.0f}, From, NoFog, 0.0f}, {{Right, -100.0f}, To, NoFog, 1.0f},
			{{Right, 100.0f}, To, NoFog, 1.0f}, {{Left, 100.0f}, From, NoFog, 0.0f}}};
		return Event;
	}

	void GatherAreas(const FItem& Item, std::vector<const FCameraEventFields*>& Bodies,
		std::vector<std::vector<const FCameraEventFields*>>& Layers, std::optional<float>& Loop)
	{
		if (Item.Kind == EItemKind::Layer)
		{
			std::vector<const FCameraEventFields*>& Own = Layers.emplace_back();
			for (const FItem& Child : Item.Children)
			{
				if (const auto* Event = std::get_if<FCameraEventFields>(&Child.Fields); Event != nullptr && !Event->ApplyToChara)
				{
					Own.push_back(Event);
				}
			}
		}
		for (const FItem& Child : Item.Children)
		{
			if (const auto* Event = std::get_if<FCameraEventFields>(&Child.Fields); Event != nullptr && Event->ApplyToChara)
			{
				Bodies.push_back(Event);
			}
			if (const auto* Lane = std::get_if<FLaneFields>(&Child.Fields); Lane && Lane->CharaLane && Lane->LoopLane && !Loop)
			{
				Loop = Lane->LoopX;
			}
			GatherAreas(Child, Bodies, Layers, Loop);
		}
	}
}

TEST_CASE("A colouring area turns from one corner's colours to the next", "[StageTints]")
{
	constexpr FItemColour White{255, 255, 255, 255}, Dusk{55, 155, 255, 255};
	const std::array Areas{FTintArea(Along(0.0f, 100.0f, White, Dusk), Endless),
		FTintArea(Along(500.0f, 600.0f, Dusk, White), Endless)};
	const auto At = [&Areas](float X, float Y = 0.0f) { return *FTintArea::At(Areas, {X, Y}); };
	CHECK(At(0.0f).Colour == White);
	CHECK(At(100.0f).Colour == Dusk);
	CHECK(At(50.0f).bInside);
	CHECK(std::abs(At(50.0f).Colour.Red - 155) <= 1);
	CHECK(std::abs(At(50.0f).Colour.Green - 205) <= 1);
	CHECK(At(50.0f).Colour.Alpha == 255);
	CHECK(At(25.0f).Rate == 0.25f);
	// Outside, the edge of the one whose middle is nearest goes on.
	CHECK_FALSE(At(-40.0f).bInside);
	CHECK(At(-40.0f).Colour == White);
	CHECK(At(250.0f).Colour == Dusk);
	CHECK(At(400.0f).Colour == Dusk);
	CHECK(At(5000.0f).Colour == White);
	CHECK_FALSE(FTintArea::At({}, {0.0f, 0.0f}));
	// On a stage that repeats, a lap away is the same place.
	const std::array Looped{FTintArea(Along(0.0f, 100.0f, White, Dusk), 1000.0f)};
	CHECK(FTintArea::At(Looped, {3050.0f, 0.0f})->bInside);
	CHECK(FTintArea::At(Looped, {-950.0f, 0.0f})->bInside);
	CHECK_FALSE(FTintArea::At(Looped, {950.0f, 0.0f})->bInside);
}

TEST_CASE("Every stage's colouring areas give what the original's do", "[StageTints][GameData]")
{
	const auto Release = EReleaseId::PlayStation4Europe;
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	FOutcome Out;
	FXorShift32 Random(0x7157);
	int32 Asked = 0, Held = 0;
	const auto Whole = [](float Value) { return static_cast<int32>(std::floor(Value)); };
	for (const std::string& Path : EnglishRefinedFiles(Found, ".osb"))
	{
		const auto Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		const auto Tree = ReadItemTree(*Bytes, ReleasePlatform(Release));
		REQUIRE(Tree);
		std::vector<const FCameraEventFields*> Bodies;
		std::vector<std::vector<const FCameraEventFields*>> Lists;
		std::optional<float> Loop;
		GatherAreas(Tree->Root, Bodies, Lists, Loop);
		Lists.insert(Lists.begin(), Bodies);
		for (const std::vector<const FCameraEventFields*>& Events : Lists)
		{
			if (Events.empty())
			{
				continue;
			}
			std::vector<FTintArea> Areas;
			std::vector<std::array<float, 2>> Places;
			const auto Put = [&](const std::array<int32, 4>& Box, int32 Beyond)
			{
				const int32 X = Box[0] - Beyond + static_cast<int32>(Random.Below(static_cast<uint32>(Box[2] - Box[0] + Beyond * 2 + 1)));
				const int32 Y = Box[1] - Beyond + static_cast<int32>(Random.Below(static_cast<uint32>(Box[3] - Box[1] + Beyond * 2 + 1)));
				Places.push_back({static_cast<float>(X), static_cast<float>(Y)});
			};
			std::array<int32, 4> About{INT32_MAX, INT32_MAX, INT32_MIN, INT32_MIN};
			for (const FCameraEventFields* Event : Events)
			{
				Areas.emplace_back(*Event, Loop.value_or(Endless));
				std::array<float, 4> Box{Endless, Endless, -Endless, -Endless};
				for (const FCameraEventCorner& Corner : Event->Corners)
				{
					for (std::size_t Axis = 0; Axis < 2; ++Axis)
					{
						Box[Axis] = std::min(Box[Axis], Corner.Point[Axis]);
						Box[Axis + 2] = std::max(Box[Axis + 2], Corner.Point[Axis]);
					}
				}
				const std::array<int32, 4> Cut{Whole(Box[0]), Whole(Box[1]), Whole(Box[2]), Whole(Box[3])};
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					About[Axis] = std::min(About[Axis], Cut[Axis]);
					About[Axis + 2] = std::max(About[Axis + 2], Cut[Axis + 2]);
				}
				Put(Cut, 0);
			}
			for (int32 Place = 0; Place < 3; ++Place)
			{
				Put(About, 400);
			}
			for (const std::array<float, 2>& Place : Places)
			{
				const std::optional<FStageTint> Tint = FTintArea::At(Areas, Place);
				REQUIRE(Tint);
				Out.U32(std::bit_cast<uint32>(Tint->Rate));
				for (const FItemColour& Colour : {Tint->Colour, Tint->Fog})
				{
					Out.U8(Colour.Red);
					Out.U8(Colour.Green);
					Out.U8(Colour.Blue);
					Out.U8(Colour.Alpha);
				}
				Out.U8(Tint->bInside ? 1 : 0);
				++Asked;
				Held += Tint->bInside ? 1 : 0;
			}
		}
	}
	CHECK(Asked == 9984);
	CHECK(Held == 8276);
	CHECK(Out.Digest() == "370b3f1b051dc25e");
}

TEST_CASE("She takes the colours of where she stands in a stage, and what she throws keeps its own", "[StageTints][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	constexpr int32 Elrit = 2;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE08");
	Walk.Run(30);
	std::set<std::array<uint8, 3>> Seen;
	for (float X = Walk.Objects().Stage().Bounds.Left + 100.0f; X < Walk.Objects().Stage().Bounds.Right; X += 60.0f)
	{
		FRefinedPlayer& Player = Walk.Player();
		Player.Body.Motion.Position[0] = Player.Body.Motion.Previous[0] = X;
		Walk.Run(1);
		const FSpriteColour& Own = Player.Sprite().Colours[1];
		const auto Tint = Walk.Objects().Fixtures->TintAt({Player.Body.Motion.Position[0], Player.Body.Motion.Position[1]});
		REQUIRE(Tint);
		CHECK(Own.R == Tint->Colour.Red);
		CHECK(Own.G == Tint->Colour.Green);
		CHECK(Own.B == Tint->Colour.Blue);
		Seen.insert({Own.R, Own.G, Own.B});
	}
	INFO("colours " << Seen.size());
	CHECK(1 < Seen.size());
}

#include "Simulation/Enemies/Ooze.h"
#include "Support/RoundWalk.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

TEST_CASE("Who is held is drawn by its holder, between its arms", "[Held][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	constexpr int32 Elrit = 2;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE03");
	Walk.Run(60);
	const FRefinedPlayer& Her = Walk.Player();
	const uint32 Lane = Walk.Scene->Layout().CharacterView.value();
	REQUIRE_FALSE(Walk.Scene->AddEnemy(*Walk.Files, Walk.Platform, FOoze::Type, 0, Her.Body.Motion.Position[0] + 200.0f,
		Her.Body.Motion.Position[1], 1.0f));
	const FRefinedObject* Ooze = nullptr;
	for (const FRefinedObject* Object : Walk.Objects().Objects())
	{
		Ooze = Object->ObjectType == FOoze::Type ? Object : Ooze;
	}
	REQUIRE(Ooze != nullptr);

	// Each run of sprites drawn of one of the two, in the order they are drawn.
	struct FRun
	{
		bool bHers = false;
		int32 Sprites = 0;
	};
	const auto Runs = [&]
	{
		std::vector<FRun> Drawn;
		for (const Presentation::FDisplayItem& Item : Walk.Frame.Views()[Lane].Items)
		{
			const auto* Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item);
			const bool bHers = Sprite != nullptr && Sprite->Source.Sprite == Her.Sprite().Number;
			if (Sprite == nullptr || (!bHers && Sprite->Source.Sprite != Ooze->Sprite().Number))
			{
				continue;
			}
			if (Drawn.empty() || Drawn.back().bHers != bHers)
			{
				Drawn.push_back({bHers, 0});
			}
			++Drawn.back().Sprites;
		}
		return Drawn;
	};
	const auto Hers = [&](const std::vector<FRun>& Drawn)
	{
		return std::ranges::count_if(Drawn, [](const FRun& Run) { return Run.bHers; });
	};
	Walk.Run(1);
	REQUIRE(Hers(Runs()) == 1);

	REQUIRE(Walk.Until([&] { return Ooze->HeldBody() == &Her; }, 2400));
	int32 Within = 0;
	for (int32 Tick = 0; Tick < 60 && Ooze->HeldBody() == &Her; ++Tick)
	{
		Walk.Run(1);
		if (Ooze->HeldBody() != &Her)
		{
			break;
		}
		const std::vector<FRun> Drawn = Runs();
		CHECK(Hers(Drawn) == 1);
		REQUIRE(1 < Drawn.size());
		CHECK_FALSE(Drawn.front().bHers);
		Within += Drawn.size() == 3 ? 1 : 0;
	}
	CHECK(0 < Within);
}

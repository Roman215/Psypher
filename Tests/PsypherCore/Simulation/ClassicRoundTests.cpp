#include "Simulation/Classic/ClassicRound.h"

#include "Support/Outcome.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Simulation;

TEST_CASE("A battle of Classic's is reckoned as the original reckons it", "[Classic][ClassicRound]")
{
	// The oracle's, of the same two thousand battles.
	constexpr std::string_view Original = "6cd4f5a61518d358";
	Tests::FXorShift32 Chance(0x5C04E);
	const auto Below = [&Chance](uint32 Limit) { return static_cast<int32>(Chance.Below(Limit)); };
	Tests::FOutcome Out;
	for (int32 Case = 0; Case < 2000; ++Case)
	{
		FClassicScore::FOf Battle;
		Battle.Steps = Below(30000);
		Battle.Lost = Below(2000);
		Battle.Strength = Below(99);
		Battle.ZoneLevel = static_cast<float>(Below(40) + 2) * 0.5f;
		Battle.Time = Below(250) + 50;
		Battle.Over = Below(300);
		Battle.Difficulty = Below(4);
		const FClassicScore Score = FClassicScore::Of(Battle);
		for (const int32 Each : {Score.ForTime, Score.ForWounds, Score.FromBefore, Score.Whole, Score.GoesOver}) { Out.U32(static_cast<uint32>(Each)); }
	}
	CHECK(Out.Digest() == Original);
}

TEST_CASE("A battle of Classic's has its rank by its points", "[Classic][ClassicRound]")
{
	FClassicScore::FOf Battle;
	const auto RankWith = [&Battle](int32 Over)
	{
		Battle.Over = Over;
		return FClassicScore::Of(Battle).Rank;
	};
	// Won at once and unhurt it is a thousand already.
	CHECK(RankWith(0) == 0);
	CHECK(FClassicScore::Of(Battle).Whole == 1000);
	Battle.Steps = 60 * 4 * Battle.Time;
	Battle.Lost = 100000;
	CHECK(FClassicScore::Of(Battle).Whole < 100);
	CHECK(RankWith(0) == 4);
	CHECK(RankWith(400) == 3);
	CHECK(RankWith(700) == 2);
	CHECK(RankWith(900) == 1);
	CHECK(RankWith(1000) == 0);
}

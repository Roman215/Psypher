#include "Simulation/ArrangementWave.h"
#include "Support/Outcome.h"

#include <bit>
#include <algorithm>
#include <catch_amalgamated.hpp>

using namespace Psypher;

TEST_CASE("Encounter counts, substitutions and spawn clocks follow the original item passes", "[Simulation]")
{
	FRefinedParameters P;
	P.Values.resize(P.Count);
	P.Values[6637] = 60;
	P.Values[6638] = 90;
	P.Values[6668] = 2;
	P.Values[6672] = 3;
	P.Values[6673] = 2;
	Tests::FOutcome Counts, Ticks;
	for (int N = 0; N < 840; ++N)
	{
		FCharacterFields C;
		C.ObjType = std::array{7,16,34,42,45,47,53,60,65,66,67,74,76,77,78,79,85,90,95,17}[N%20];
		C.Npc = C.ObjType == 34;
		if (C.ObjType == 66) { C.VariType = std::array{0,1,0,2,3,4,5}[N/20%7]; }
		else if (N/20%3==1)
		{
			constexpr std::array Types{60,65,74,76,77,78,79,85,90};
			C.VariType = std::find(Types.begin(),Types.end(),C.ObjType) != Types.end();
		}
		C.CreateNum = static_cast<uint8>(N%9);
		C.AppearWaitTime = static_cast<uint16>(std::array{0,2,85,125,150}[N/4%5]);
		C.AppearInterval = static_cast<uint16>(N%4);
		C.AppearCamR = 185;
		C.AbsPos = {25,-64};
		C.MiddleBoss = N%13==0;
		C.RoundClearBoss = N%19==0;
		C.StageChara = N%23==0;
		C.UseInterval = N%5!=0;
		C.SaveFlagIndex = N%4==0 ? 65535 : 15;
		FMapStageFields Map;
		Map.StageBattle = N%4;
		FArrangementPreparation Context{std::array{0,1,10,11}[N/3%4],N%3,N%6,N%3==1,N%9 ? &Map : nullptr,
			N%17==0,N%4!=0,N%5!=1,N%7==2,static_cast<uint8>(N%4)};
		auto W = FArrangementWave::Prepare(C,Context,P);
		Counts.U32(W.RemainingAtEntry);
		Counts.U32(W.Total);
		Counts.U32(W.Replacement.ObjectType);
		Counts.U32(W.Replacement.Variant);
		Counts.U32(W.Replacement.Count);
		Counts.U16(W.Character.AppearWaitTime);
		Counts.U16(W.Character.AppearInterval);
		Counts.U16(W.Character.SaveFlagIndex);
		Counts.U8(W.Character.MiddleBoss);
		Counts.U8(W.Character.RoundClearBoss);
		Counts.U8(W.UsesQueuedEntry());
		if (N >= 48) { continue; }
		std::vector<uint32> Ordinals;
		const auto Emit = [&](uint32 Ordinal) { Ordinals.push_back(Ordinal); };
		if (W.UsesQueuedEntry()) { W.IssueOnEntry(Emit); }
		for (int Tick = 0; Tick < 138; ++Tick)
		{
			const uint32 StageTicks = Tick+5;
			const float Right = StageTicks < 60 ? 0.f : 320.f + (Tick*2-150) + 12.f;
			W.Advance({StageTicks,Context.StageType,Right,1.75f,N%2!=0,Tick%7<3},P,Emit);
			for (uint32 V : {W.Step,W.StepAge,W.Issued,W.Outstanding,W.IntervalLeft}) { Ticks.U32(V); }
			Ticks.U32(std::bit_cast<uint32>(W.Character.AbsPos[0]));
			Ticks.U8(static_cast<uint32>(Ordinals.size()));
			for (auto Ordinal : Ordinals) { Ticks.U8(Ordinal); }
			Ordinals.clear();
		}
	}
	CHECK(Counts.Digest() == "ca80386206ad224e");
	CHECK(Ticks.Digest() == "4a447c8c7b7680a5");
}

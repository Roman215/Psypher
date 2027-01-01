#include "Simulation/ArrangementDrops.h"
#include "Support/Outcome.h"

#include <array>
#include <catch_amalgamated.hpp>

using namespace Psypher;

TEST_CASE("Issued actors retain, replace and append their encounter drops", "[Simulation]")
{
	Tests::FOutcome Assignments, Grades, Acquired;
	for (int N = 0; N < 1692; ++N)
	{
		FCharacterFields C;
		C.DropItemID = static_cast<int16>(N<846 ? N : std::array{0,-1,244,376,400,401,419,650,900}[N%9]);
		C.DropTableIndex = static_cast<int16>(std::array{-1,0,3,-2}[N/7%4]);
		C.DropItemGrade = static_cast<uint16>(std::array{0,1,2,9,65535}[N%5]);
		C.ObjType = N%3==0 ? 7 : 60;
		C.Npc = N%17==0;
		C.CharaIndex = static_cast<uint16>(N);
		FActorDrops Drops;
		Drops.Table = 6;
		Drops.Items.push_back({18,2,1});
		Drops.RoundClearBoss = N%11<3;
		FEncounterAcquisitions Owned;
		Owned.PlayerFlags = N%4 ? 15 : 0;
		Owned.BeforeIndexed = N%4 != 0;
		Owned.Indexed.fill(Owned.BeforeIndexed);
		Owned.Counts.fill(static_cast<int8>(Owned.BeforeIndexed));
		Drops.Assign(C,N%7==1,{N%5<2,N%3==0,&Owned});
		Assignments.U32(Drops.Table);
		for (auto Item : Drops.Items)
		{
			Assignments.U32(Item.Item);
			Assignments.U32(Item.Grade);
			Assignments.U32(Item.Count);
		}
		if (Drops.Items.size() == 1) { for (int I = 0; I < 3; ++I) { Assignments.U32(0); } }
		Assignments.U32(static_cast<uint32>(Drops.Items.size()));
		Assignments.U8(Drops.SavedTreasure);
	}
	for (int32 Item = 0; Item < 846; ++Item) { Grades.U8(UsesAuthoredDropGrade(Item)); }
	for (int N = 0; N < 8; ++N)
	{
		FEncounterAcquisitions Owned;
		Owned.PlayerFlags = static_cast<uint8>((3*N+5)%16);
		Owned.BeforeIndexed = static_cast<uint8>((1>>N)&1);
		for (std::size_t I = 0; I < Owned.Indexed.size(); ++I) { Owned.Indexed[I] = static_cast<uint8>(((I+2)>>N)&1); }
		for (std::size_t I = 0; I < Owned.Counts.size(); ++I) { Owned.Counts[I] = static_cast<int8>(std::array{0,1,127,-128,-1}[(I+N)%5]); }
		for (int32 Item = 0; Item < 846; ++Item) { Acquired.U8(Owned.Contains(Item)); }
	}
	CHECK(Assignments.Digest() == "77c5bce84e14fac1");
	CHECK(Grades.Digest() == "723dcc7246b0b9d6");
	CHECK(Acquired.Digest() == "1257c93a2baa5996");
}

#include "Simulation/ActorPlacement.h"
#include "Support/Outcome.h"
#include "Support/RefinedStageFiles.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

namespace
{
	FStageCameraLayout Room(int Mode)
	{
		FStageFields Area;
		Area.CamLimitMin = {-1800,-500};
		Area.CamLimitMax = {1800,800};
		Area.MasterLoopTimes = 1;
		FLaneFields Lane;
		Lane.CharaLane = true;
		Lane.LoopLane = Mode == 4;
		Lane.LoopX = 4000;
		auto Stage = BuildStageCameraLayout(Area,{&Lane,1},{});
		FFloorFields Left, Right;
		Left.Point0 = {-1200,120};
		Left.Point1 = {-300,120};
		Right.Point0 = {300,180};
		Right.Point1 = {1600,180};
		std::vector<FStageFloorItem> Floors;
		if (Mode == 0 || Mode == 1 || Mode == 4) { Floors.push_back({Left}); }
		if (Mode == 0 || Mode == 2 || Mode == 4) { Floors.push_back({Right}); }
		REQUIRE_FALSE(Stage.BindFloors(Floors));
		return Stage;
	}

	std::array<FMapPortalFields,3> Portals()
	{
		std::array<FMapPortalFields,3> Result;
		Result[0].WorldPos = {-150,320};
		Result[0].PortalType = 1;
		Result[1].WorldPos = {430,-12};
		Result[1].PortalType = 2;
		Result[2].WorldPos = {250,100};
		return Result;
	}

	void Record(Tests::FOutcome& Out, const FActorEntrance& E, FStagePoint Position, Simulation::FMersenneTwister& Random)
	{
		for (float F : {Position[0],Position[1],E.Facing,E.Target[0],E.Target[1],E.OffsetZ})
		{
			Out.U32(Simulation::FloatBits(F));
		}
		Out.U32(E.Mode);
		Out.U8(E.UsedPortalFallback);
		Out.U8(E.FactoryFlag6);
		Out.U32(Random.Next());
	}
}

TEST_CASE("Every English arrangement resolves its authored actor entrance", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	auto Stage = Room(0);
	const auto Exits = Portals();
	Tests::FOutcome Out;
	Simulation::FMersenneTwister Random;
	int N = 0;
	for (const auto& Path : Tests::EnglishRefinedFiles(Found,".oeb"))
	{
		const auto Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		const auto Tree = ReadItemTree(*Bytes,ReleasePlatform(Release));
		REQUIRE(Tree);
		const auto Visit = [&](auto&& Self, const FItem& Item) -> void {
			if (const auto* D = std::get_if<FCharacterFields>(&Item.Fields))
			{
				if (N && N%720 == 0) { Stage = Room(N/720); }
				FActorEntrance E;
				E.FactoryFlag6 = true;
				const FActorEntranceTraits Traits{N%4<2,N%5<2,N%3!=0,N%3==1,72.5f};
				FStagePlacementContext World{Stage,Random,-360,480,static_cast<float>(N%4*25-40),N%11==1};
				if (N%6 && N%7) { World.Portals = Exits; }
				const auto Position = PlaceStageActor(E,Traits,D->Npc ? 1 : D->ObjType,D->VariType,*D,
					N%std::max(1,int(D->CreateNum)),D->AbsPos,static_cast<float>(N%3*50),World);
				Record(Out,E,Position,Random);
				++N;
			}
			for (const auto& Child : Item.Children) { Self(Self,Child); }
		};
		Visit(Visit,Tree->Root);
	}
	CHECK(N == 3429);
	CHECK(Out.Digest() == "cd46009ba4883d40");
}

TEST_CASE("Actor entrances choose a destination, floor, initial pose and random sequence", "[Simulation]")
{
	const auto Arithmetic = GENERATE(Simulation::EMultiplyAdd::Rounded,Simulation::EMultiplyAdd::Fused);
	Tests::FOutcome Out;
	Simulation::FMersenneTwister Random;
	const auto Exits = Portals();
	for (int Mode = 0; Mode < 5; ++Mode)
	{
		const auto Stage = Room(Mode);
		for (int J = 0; J < 180; ++J)
		{
			const int N = 180*Mode+J;
			const int Type = std::array{7,8,12,14,21,66,67,85,89,45,17,1}[J%12];
			const int Variant = Type == 66 ? std::array{1,3,0}[J/12%3] : 0;
			FCharacterFields D;
			D.ObjType = J%7 ? 45 : 17;
			D.Npc = Type == 1;
			D.AppearSide = static_cast<uint8>(J/7%4);
			D.AppearAct = static_cast<uint8>(std::array{0,0,0,1,2,3,4,5,9}[J/4%9]);
			D.AbsPosUse = J%5 == 0;
			D.RoundClearBoss = J%13 == 0;
			D.StageChara = J%11 == 0;
			D.LoopParam = J%3 == 2;
			D.AbsPos = {50,static_cast<float>(J%7*25-40)};
			D.OffsetZ = J%9-5;
			FActorEntrance E;
			E.FactoryFlag6 = true;
			const FActorEntranceTraits Traits{N%4<2,N%5<2,N%3!=0,N%3==1,72.5f};
			FStagePlacementContext World{Stage,Random,-360,480,static_cast<float>(N%4*25-40),N%11==1};
			if (N%6 && N%7) { World.Portals = Exits; }
			World.Arithmetic = Arithmetic;
			const auto P = PlaceStageActor(E,Traits,Type,Variant,D,J%4,D.AbsPos,static_cast<float>(N%3*50),World);
			Record(Out,E,P,Random);
		}
	}
	CHECK(Out.Digest() == (Arithmetic == Simulation::EMultiplyAdd::Rounded ? "f6f014014bd45ddd" : "949967f927aa4511"));
}

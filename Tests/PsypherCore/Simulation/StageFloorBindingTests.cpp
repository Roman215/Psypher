#include "Games/GameFiles.h"
#include "Games/SceneryResources.h"
#include "Presentation/StageScenery.h"
#include "Simulation/StageGeometry.h"
#include "Simulation/ActorGround.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/RefinedStageFiles.h"

using namespace Psypher;

namespace
{
	void RecordMirrorContacts(Tests::FOutcome& Out, const FStageCameraLayout& Stage)
	{
		Out.U32(static_cast<uint32>(Stage.Mirrors.size()));
		FActorMirrorContact Mirror;
		Mirror.SpriteAlpha = 127;
		FActorStageMotion Actor;
		for (const auto& Line : Stage.Mirrors)
		{
			Out.U32(Line.ItemIndex);
			const auto& P = Line.Point0;
			const auto& Q = Line.Point1;
			const std::array X{P[0]-1,P[0],Q[0],Q[0]+1,(P[0]+Q[0])*0.5f};
			for (int N = 0; N < 15; ++N)
			{
				const float Y = P[1] + std::array{-1.f,0.f,1.f,128.f,-128.f}[N%5] + (N/5)*40;
				Actor.Position = {X[N%5],Y};
				Mirror.Update(Stage,Actor,Y+(N%3 ? 20.f : -20.f),N==8,N==9);
				Out.U32(std::bit_cast<uint32>(Mirror.Height));
				Out.U32(Actor.ContactFlags);
				Out.U32(Mirror.Item.value_or(0));
				Out.U32(Mirror.PreviouslyBelow ? 32 : 0);
				Out.U8(*Mirror.SpriteAlpha);
			}
		}
	}
}

TEST_CASE("Every English Refined stage builds its floor list and scenery bindings", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Paths = Tests::EnglishRefinedFiles(Found, ".osb");
	CHECK(Paths.size() == 590);
	Tests::FOutcome Out;
	Tests::FOutcome Bindings;
	Tests::FOutcome ResourceNames;
	Tests::FOutcome Mirrors;
	std::size_t MirrorStages = 0;
	std::size_t SpriteCount = 0;
	for (const auto& Path : Paths)
	{
		CAPTURE(Path);
		const auto Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		const auto Tree = ReadItemTree(*Bytes, ReleasePlatform(Release));
		REQUIRE(Tree);
		const auto Scenery = Presentation::StageSceneryItems(*Tree);
		SpriteCount += Scenery.size();
		Bindings.U32(static_cast<uint32>(Scenery.size()));
		for (const auto& S : Scenery)
		{
			Bindings.U32(S.ItemIndex);
			Bindings.U16(S.View);
			const auto Assets = SceneryResources(*Tree, S.Fields.Sprite);
			for (const auto* Name : {&Assets.Animation, &Assets.Picture})
			{
				REQUIRE(Files->Find(*Name));
				for (unsigned char Byte : *Name) { ResourceNames.U8(Byte); }
				ResourceNames.U8(0);
			}
		}
		auto Layout = BuildStageGeometry(*Tree, {});
		REQUIRE(Layout);
		Tests::RecordFloorList(Out, *Layout->Floors);
		if (!Layout->Mirrors.empty())
		{
			++MirrorStages;
			RecordMirrorContacts(Mirrors,*Layout);
		}
	}
	CHECK(Out.Digest() == "9fece6b234577909");
	CHECK(MirrorStages == 47);
	CHECK(Mirrors.Digest() == "03d8db15bd417c0b");
	CHECK(SpriteCount == 114153);
	CHECK(Bindings.Digest() == "2ba025d6bf3e0e98");
	CHECK(ResourceNames.Digest() == "5c538b0a5559e0d9");
}

#include "Presentation/StageScenery.h"
#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <bit>

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("Delayed and camera-driven scenery follows its retail animation clocks", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));

	struct FCase { const char* Path; int32 Animation; uint16 Wait; int32 Period; const char* Expected; };
	constexpr FCase Cases[] = {
		{"Area/REHD_area03_a01.mbs",10,30,0,"678ca0f160ec42c0"},
		{"Area/REHD_area13_00.mbs",0,0,-1500,"84462aea0db342fc"},
		{"Area/REHD_Area54_04.mbs",3,0,1248,"1b76e74e8748533a"}
	};
	for (const auto& C : Cases)
	{
		CAPTURE(C.Path);
		const auto Bytes = Files->Read(C.Path);
		REQUIRE(Bytes);
		const auto Set = ReadFmbs(*Bytes);
		REQUIRE(Set);
		FStageSceneryItem Item{};
		Item.Fields.Sprite.Anime = C.Animation;
		Item.Fields.Sprite.Scale = {1,1};
		Item.Fields.Sprite.Color = {255,255,255,255};
		Item.Fields.AnimeWait = C.Wait;
		Item.Fields.SyncStageScrollVal = C.Period;
		FStageScenerySprite Scenery;
		REQUIRE(Scenery.Bind(Item, *Set));
		Tests::FOutcome Out;
		for (int N=0; N<48; ++N)
		{
			Scenery.AdvanceWait(N%9 == 0);
			Scenery.SynchronizeToCamera((N-21)*149.25f,N%7 == 0,N%5 != 0);
			auto& Sprite = Scenery.Sprite;
			if (!C.Period) { Sprite.Step(&Scenery.Events); }
			Out.U16(Scenery.WaitTicks);
			Out.U32(Sprite.Speed);
			for (float V : {Sprite.LoopTime,Sprite.Time,Sprite.TimeUnlooped,Sprite.TimeSinceSet}) { Out.U32(std::bit_cast<uint32>(V)); }
			Out.U16(Sprite.BoxesUsed);
			for (const auto& Track : Sprite.Tracks) { Out.U16(Track.Key); Out.U32(Track.Remaining); }
		}
		CHECK(Out.Digest() == C.Expected);
	}
}

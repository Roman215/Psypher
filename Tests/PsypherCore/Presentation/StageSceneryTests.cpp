#include "Presentation/StageScenery.h"
#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <bit>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

TEST_CASE("Scenery refresh matches the original sprite matrices and transformed drawing bounds", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Bytes = Files->Read("Character/REHD_Leavanthan.mbs");
	REQUIRE(Bytes);
	const auto Art = ReadFmbs(*Bytes);
	REQUIRE(Art);
	FStageScenerySprite Scenery;
	auto& Sprite = Scenery.Sprite;
	Sprite.Set = &*Art;
	Tests::FOutcome Out;
	const auto Float = [&](float V) { Out.U32(std::bit_cast<uint32>(V)); };
	constexpr std::array<std::array<float,2>,3> Scales{{{1,0.75f},{-1,1.125f},{0.25f,-1}}};
	constexpr std::array<std::array<float,2>,4> Skews{{{0,0},{0.25f,-0.5f},{1e-8f,0},{0,-0.75f}}};
	for (int N = 0; N < 30; ++N)
	{
		FStageSceneryItem Item{};
		Item.View = static_cast<int16>(3+N%4);
		auto& F = Item.Fields.Sprite;
		F.Pos = {N*67.25f-300.125f,124-N*31.5f};
		F.Scale = Scales[N%3];
		F.RotZ = std::array{0.f,30.f,-43.75f,90.f,180.f,0.000012f}[N%6];
		F.Skew = Skews[N%4];
		F.ReverseX = N%2 != 0;
		F.ReverseY = N%3 == 0;
		F.Color = {215,100,45,190};
		F.Fog = {31,72,99,static_cast<uint8>(N%2 ? 0 : 135)};
		F.Anime = std::array{21,21,24,25,26}[N%5];
		Sprite.Flags = (Sprite.Flags & ~SpriteFlags::Playing) | (N%5 ? SpriteFlags::Playing : 0);
		REQUIRE(Scenery.Prepare(Item, N%7 == 0));
		for (const auto* M : {&Sprite.Matrix,&Scenery.DrawMatrix})
		{
			for (const auto& Row : M->Rows) { for (float V : Row) { Float(V); } }
		}
		for (float V : Scenery.Bounds) { Float(V); }
		Out.U16(Sprite.DisplayList);
		Out.U16(Sprite.Animation);
		Float(Sprite.Time);
		const auto& C = Sprite.Colours[0];
		for (auto V : {C.R,C.G,C.B,C.A}) { Out.U8(V); }
		Out.U8(Scenery.HasEvents);
		CHECK(Scenery.Fog == F.Fog);
	}
	CHECK(Out.Digest() == "a1568f7233d3f1b5");
}

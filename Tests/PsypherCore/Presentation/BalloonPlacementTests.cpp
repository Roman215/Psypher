#include "Games/GameFiles.h"
#include "Presentation/BalloonPlacement.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <bit>

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("Scene pages prepare their sheet's balloon widths and line groups", "[Presentation][Scene][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	struct FCase { EArchiveSet Mode; const char* Path; const char* Sheet; const char* Expected; };
	constexpr FCase Cases[] = {
		{EArchiveSet::Refined, "EventTxt/US_B5_1_1.ODB", "COR5", "d5c589534732d4fa"},
		{EArchiveSet::Classic, "A0_2_3.ODB", "A0_2_3", "8f03816d1a02b7a3"},
		{EArchiveSet::Refined, "EventTxt/B1_1_1.ODB", "COR1", "7e16062ea97412f7"}
	};
	for (const auto& [Mode, Path, Sheet, Expected] : Cases)
	{
		REQUIRE_FALSE(Files->BindMode(Mode));
		const auto SceneBytes = Files->Read(Path);
		REQUIRE(SceneBytes);
		const auto Scene = ReadSceneScript(*SceneBytes);
		REQUIRE(Scene);
		const auto Bytes = Files->Read(Mode == EArchiveSet::Classic ? "EventMsgInfo.bin" : "Other/EventMsgInfo_RE.bin");
		REQUIRE(Bytes);
		const auto Layouts = ReadBalloonLayouts(*Bytes, ReleasePlatform(Release));
		REQUIRE(Layouts);
		const auto It = Layouts->Sheets.find(Sheet);
		REQUIRE(It != Layouts->Sheets.end());
		const auto Rows = PrepareBalloonPlacements(It->second, Scene->Pages.front());
		REQUIRE(Rows);
		Tests::FOutcome Out;
		for (const auto& Row : *Rows)
		{
			Out.U32(Row.Width);
			Out.U32(Row.Raise);
			Out.U32(Row.Followers);
			Out.U16(static_cast<uint16>(Row.Across));
			Out.U16(static_cast<uint16>(Row.Down));
		}
		CHECK(Out.Digest() == Expected);
	}
}

TEST_CASE("Balloons make room for the speaker and carry stacked lines between messages", "[Presentation][Scene]")
{
	constexpr std::array<int16, 11> Markers{-32, 0, 999, 1000, 1001, 1245, 1999, 2000, 2001, 3000, 3001};
	constexpr std::array Extended{"9ae8d49678d53a39", "e8bb1565b896b8f1", "5a1bead21429bb2d",
		"05adb7739abf91f4", "f6a5b2797c84073e", "5340a287b722d764", "63d44c9408a2e260",
		"dcce14a6c6835ec8", "e8190c612bec6069", "643ac12a06d0cda1", "134c19b31804fad5"};
	auto Exact = Extended;
	Exact[4] = "6d03ba222ea14b81";
	Exact[5] = "758a9f87f770148f";
	Exact[6] = "689b1f7652ab7566";
	Exact[9] = "4e41e82bb171ec60";
	const auto Rule = GENERATE(EBalloonOffsets::ExtendedMarkers, EBalloonOffsets::ExactMarkers);
	const auto Arithmetic = Rule == EBalloonOffsets::ExactMarkers ?
		Simulation::EMultiplyAdd::Fused : Simulation::EMultiplyAdd::Rounded;
	for (std::size_t I = 0; I < Markers.size(); ++I)
	{
		FBalloonStack Stack;
		Tests::FOutcome Out;
		for (int N = 0; N < 78; ++N)
		{
			const std::array Pos{(N%9)*81.25f-330, (N%7)*37.5f-155};
			const float Left = (N%5)*128.75f-300.5f, Top = (N%6)*62.25f-260.125f;
			FBalloonPlacementFrame Frame;
			Frame.Anchor = {-50,-60};
			Frame.Speaker = {-87,-120,40,52};
			Frame.Balloon = {Left,Top,Left+(N%3+1)*100.375f,Top+(N%4+1)*29.5f};
			Frame.Scale = std::array{0.8f,1.f,1.375f}[N%3];
			Frame.LineHeight = std::array{19.2f,34.f,25.5f}[N%3];
			Frame.ViewHalfWidth = N%3 ? 300.f : 400.f;
			Frame.SimpleStyle = N%5 == 1;
			Frame.ConstrainToView = N%4 != 2;
			FBalloonMessagePlacement Row{162+(N%4)*40, std::array{2,1,0,-1}[N%4],
				N%7 == 0 ? 3 : 0, Markers[I], static_cast<int16>(N%5-2)};
			const auto Placed = PlaceBalloon(Pos, N%13 == 7 ? nullptr : &Row, Frame, Stack, Rule, Arithmetic);
			for (float V : Placed) { Out.U32(std::bit_cast<uint32>(V)); }
			Out.U32(Stack.VerticalOffset);
			Out.U32(Stack.Direction);
			Out.U32(Stack.Remaining);
		}
		CAPTURE(Markers[I], Rule);
		CHECK(Out.Digest() == (Rule == EBalloonOffsets::ExtendedMarkers ? Extended[I] : Exact[I]));
	}
}

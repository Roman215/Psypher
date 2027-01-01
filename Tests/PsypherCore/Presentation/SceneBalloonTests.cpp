#include "Formats/MessageSheet.h"
#include "Games/GameFiles.h"
#include "Presentation/DisplayList.h"
#include "Support/GameFiles.h"
#include "Support/SceneBalloonRecord.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

namespace
{
	void RecordLettering(Tests::FOutcome& Out, const FDisplayFrame& Frame, int32 Layer, bool Finished)
	{
		const auto& Items = Frame.Views()[46].Items;
		Out.U8(Finished);
		REQUIRE(Items.size() >= 3);
		REQUIRE(std::holds_alternative<ERenderTarget>(Items.front()));
		REQUIRE(std::holds_alternative<ERenderTarget>(Items.back()));
		REQUIRE(std::get<ERenderTarget>(Items.front()) == ERenderTarget::Stage);
		REQUIRE(std::get<ERenderTarget>(Items.back()) == ERenderTarget::Frame);
		Out.U8(static_cast<uint32>(Items.size() - 2));
		for (std::size_t I = 1; I+1 < Items.size(); ++I)
		{
			REQUIRE(std::holds_alternative<FTextDrawItem>(Items[I]));
			Tests::RecordSpeechText(Out, std::get<FTextDrawItem>(Items[I]), Layer);
		}
	}
}

TEST_CASE("Refined speech uses the sheet's measured lettering through reveal and shadow draws", "[Scene][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Platform = ReleasePlatform(Release);
	const auto Bytes = Files->Read("msgsheet/DramaMsg_MER5.fms");
	REQUIRE(Bytes);
	const auto Sheet = ReadMessageSheet(*Bytes, Platform);
	REQUIRE(Sheet);
	REQUIRE(Sheet->Messages.size() >= 12);
	const auto Params = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Params);
	const auto Tuning = ReadRefinedParameters(*Params, Platform);
	REQUIRE(Tuning);
	const auto Style = FSceneBalloonStyle::Read(*Tuning);
	const auto Arithmetic = Release == EReleaseId::PlayStation3America ? EMultiplyAdd::Fused : EMultiplyAdd::Rounded;
	Tests::FOutcome State;
	FMersenneTwister Random;
	constexpr std::array Zoom{0.8f,1.f,1.25f};
	for (uint16 I = 0; I < 12; ++I)
	{
		FSceneBalloonRequest Request{};
		Request.Offset = {I-81.25f,-62.75f};
		Request.Duration = I*12;
		Request.Flags = I*256;
		Tests::RecordBalloon(State, OpenSceneBalloon(Request, Sheet->Messages[I], Release, Style, Zoom[I%3], Random, Arithmetic));
	}
	CHECK(State.Digest() == "cce5bcc54b914238");

	constexpr std::array Expected{"f1c0c4eb32064dd9","6ee753474cc5a776","f178155e09a87abf","648aec5f5fd62c10",
		"1aa09c94d52fd77d","e42a8cff288b04dc","246a6eff403994ff","8f5a672dde937cc8","20cd1d004bdec885",
		"7a97b25b0cf1220d","2509ae00ec56ef66","457e00feb88a3b6f","2a6d8d5a2763349f","c76a276a316250c2",
		"cbf81aa5c014c989","be719230aa6d725e","2798eb7761b74c36","8dbbef6746f81184","63f2ff94093437d3","5b67f35bc22e014c",
		"dca4fc4b59e62058","4bfb755145c408c7","75961fadf8f91f46","d7ae9777753a00de","0e6ac42a05de1b28"};
	const auto GweBytes = Files->Read("msgsheet/DramaMsg_GWE2.fms");
	REQUIRE(GweBytes);
	const auto Gwe = ReadMessageSheet(*GweBytes, Platform);
	REQUIRE(Gwe);
	REQUIRE(Gwe->Messages.size() > 9);
	for (int I = 0; I < 25; ++I)
	{
		CAPTURE(I);
		FSceneBalloonRequest Request{};
		Request.Flags = (I%4 << 8) | (I%3 ? 4 : 0) | (I & 4 ? 0x80 : 0) | (I & 8 ? 0x40 : 0);
		Request.Duration = 60;
		const auto& Message = I == 24 ? Gwe->Messages[9] : Sheet->Messages[I%12];
		auto Widget = OpenSceneBalloon(Request, Message, Release, Style, Zoom[I%3], Random, Arithmetic);
		Widget.Opacity = static_cast<uint8>(17+I*9);
		FDisplayList List;
		List.Settings[46].Order = static_cast<uint32>(ELayerOrder::Ascending);
		const int32 Layer = I%3 ? 3 : 2;
		Tests::FOutcome Out;
		constexpr std::array Reveal{0.f,3.f,4.75f,8.f,21.f,65535.f};
		constexpr std::array Pop{2.f,3.f,4.f,5.f,6.f,7.f,8.f,9.f};
		for (const float Clock : I == 24 ? std::span<const float>(Pop) : std::span<const float>(Reveal))
		{
			Widget.Text.RevealClock = Clock;
			List.Queue(46, Layer, 0, ERenderTarget::Stage);
			Widget.QueueText(List, {75.125f-I,-45.75f+I}, static_cast<uint8>(I < 20 ? I%5 : 5), Style, 17, Arithmetic);
			List.Queue(46, Layer, 0, ERenderTarget::Frame);
			RecordLettering(Out, List.FinishFrame(), Layer, Widget.RevealFinished);
		}
		CHECK(Out.Digest() == Expected[I]);
	}
}

TEST_CASE("Timed balloons wait for paint and their last fade tick before closing", "[Scene]")
{
	Tests::FOutcome Out;
	for (int I = 0; I < 56; ++I)
	{
		FSceneBalloon Widget;
		Widget.Remaining = std::array{0,1,7,8,12,25,-3}[I%7];
		Widget.FadeLength = std::array<uint16, 4>{0,1,5,16}[I%4];
		Widget.FadeRemaining = Widget.FadeLength;
		Widget.Flags = (I%8 != 7 ? 2 : 0) | (I%2 ? 16 : 0);
		for (int Tick = 0; Tick < 32; ++Tick)
		{
			Widget.RevealFinished = Tick >= 4;
			const bool End = Widget.StepLifetime(Tick == 2 || Tick == 6);
			Out.U32(Widget.Remaining);
			Out.U16(Widget.FadeRemaining);
			Out.U8(End);
			if (End) { break; }
		}
	}
	CHECK(Out.Digest() == "4f1ca000ff6a0d00");
}

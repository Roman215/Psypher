#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Presentation/SceneSpeaker.h"
#include "Presentation/SceneSpeech.h"
#include "Simulation/Sprites/Sprite.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/SceneSpeakerViews.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

namespace
{
	void Record(Tests::FOutcome& Out, const FSceneSpeaker& Speaker, std::array<float, 2> Position, EMultiplyAdd Arithmetic)
	{
		const auto Pair = [&](std::array<float, 2> V) {
			for (const float F : V) { Out.U32(FloatBits(F)); }
		};
		Out.U8(Speaker.Corners.has_value());
		Pair(Speaker.Anchor);
		for (auto Corner : Speaker.Corners.value_or(std::array<std::array<float, 2>, 2>{})) { Pair(Corner); }
		FSceneBalloonMetrics Metrics;
		ProjectSceneSpeaker(Metrics, Position, Speaker, Tests::SpeechPixels, Tests::ActorInversePixels, Arithmetic);
		Pair(Metrics.ActorInView);
		Pair(Metrics.AnchorInView);
		Pair({Metrics.BoundsInView.Left, Metrics.BoundsInView.Top});
		Pair({Metrics.BoundsInView.Right, Metrics.BoundsInView.Bottom});
	}
}

TEST_CASE("Speech boxes select the first preferred kind and project their ordered corners across stage laps", "[Scene]")
{
	const auto Rule = GENERATE(EMultiplyAdd::Rounded, EMultiplyAdd::Fused);
	Tests::FOutcome Out;
	FSprite Sprite;
	Sprite.Tracks.resize(3);
	Sprite.Boxes.resize(3);
	Sprite.BoxesUsed = 3;
	for (int I = 0; I < 40; ++I)
	{
		const std::array Position{75.25f + I, -82.75f};
		const bool Loop = (I & 1) != 0;
		const auto Damage = Loop ? FBalloonBounds{100000,100000,-100000,-100000} : FBalloonBounds{-26,-48,33,12};
		const std::array<uint32, 3> Kinds{I & 2 ? 32u : 13u, I & 4 ? 12u : 16u, I & 8 ? 12u : 13u};
		for (uint16 J = 0; J < 3; ++J)
		{
			auto& M = Sprite.Tracks[J].World = Tests::SpeechPixels;
			M.Rows[3][0] = static_cast<float>(-114.35 + 231*J);
			M.Rows[3][1] = 42.125f - I;
			auto& Box = Sprite.Boxes[J];
			Box.Track = J;
			Box.Box.Kind = Kinds[J];
			Box.Corners[0] = {static_cast<float>(18.73 + I), -19.11f};
			Box.Corners[2] = {-7.2f, static_cast<float>(3.8 + J)};
		}
		const auto Speaker = MeasureSceneSpeaker(Sprite, {Position[0], Loop, 200, 100}, ActorDamageCentre(Position, Damage), Rule);
		Record(Out, Speaker, Position, Rule);
	}
	CHECK(Out.Digest() == (Rule == EMultiplyAdd::Fused ? "30914e7a2d20d8ad" : "fbf98433e5937930"));
}

TEST_CASE("The Pooka vendor's speaking and trading poses supply its speech box", "[Scene][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Bytes = Files->Read("Character/REHD_Pooka_Vender02.mbs");
	REQUIRE(Bytes);
	const auto Set = ReadFmbs(*Bytes);
	REQUIRE(Set);
	FSprite Sprite;
	Sprite.Set = &*Set;
	Sprite.Matrix.Rows[3] = {75,-85,0,1};
	for (const auto Pose : {45,46,49,56,63})
	{
		REQUIRE(Sprite.SetAnimation(Pose, 0, nullptr));
		const auto Speaker = MeasureSceneSpeaker(Sprite, {75}, {75,-85}, EMultiplyAdd::Rounded);
		REQUIRE(Speaker.Corners);
		Tests::FOutcome Out;
		Record(Out, Speaker, {75,-85}, EMultiplyAdd::Rounded);
		CHECK(Out.Digest() == "43f084fd3134a0e1");
	}
}

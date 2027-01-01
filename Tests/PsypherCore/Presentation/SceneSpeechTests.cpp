#include "Presentation/SceneSpeech.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <bit>

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("Scene speech seeks the voice and places followed and mirrored lines", "[Presentation][Scene]")
{
	const auto Rule = GENERATE(EBalloonOffsets::ExactMarkers, EBalloonOffsets::ExtendedMarkers);
	const auto Arithmetic = Rule == EBalloonOffsets::ExactMarkers ?
		Simulation::EMultiplyAdd::Fused : Simulation::EMultiplyAdd::Rounded;
	FBalloonStack Stack;
	Tests::FOutcome Out;
	for (int I = 0; I < 64; ++I)
	{
		FSceneKey Key;
		Key.Kind = I%8 == 3 ? ESceneKeyKind::UncheckedBalloon : ESceneKeyKind::Balloon;
		Key.Message = std::array<int16, 8>{2,4,0,1,-1,2,1,3}[I%8];
		Key.Length = static_cast<uint16>(7 + I);
		Key.Flags = static_cast<uint16>(0x580 | (I%2));
		Key.Values = {0, 0, I - 80.25f, -68.5f};
		Key.Integers = {std::array{-1,0,3,4,2}[I%5], I%4-1, 0, 0};
		FSceneCommandContext Context;
		Context.PlayerLayer = 81;
		Context.ActorIsPlayer = I%3 == 0;
		Context.PlayerRelativeScene = I%2 != 0;
		Context.ActorFacing = I%6 ? -1.f : 1.f;
		Context.Direction = I%4 ? -1.f : 1.f;
		const auto Line = PrepareSceneLine(Key, Context, I%8 != 5, 4, I%3 != 2,
			std::array{-1,451,90,0}[I%4], I*13, -222.25f);
		if (Line.Voice)
		{
			Out.U8(4);
			Out.U8(1);
			Out.U32(Line.Voice->Number);
			Out.U32(Line.Voice->StartMilliseconds);
			Out.U8(5);
			if (Line.Voice->StageX)
			{
				Out.U8(6);
				Out.U32(std::bit_cast<uint32>(*Line.Voice->StageX));
			}
			else { Out.U8(7); }
			Out.U8(8);
		}
		std::array Position{-75.f, -60.f};
		if (Line.Balloon)
		{
			Out.U8(1);
			Out.U32(static_cast<uint32>(Line.Balloon->Message));
			Out.U32(Line.Balloon->Flags);
			if (I%11 != 2)
			{
				Out.U8(2);
				Out.U16(Line.Balloon->Duration);
				FSceneBalloonMetrics Metrics;
				Metrics.ActorWorld = {75.f+I, -85.f+I};
				Metrics.ActorInView = {107.f+I, -95.f+I};
				Metrics.AnchorInView = {92,-110};
				Metrics.BoundsInView = {62,-170,137,-45};
				Metrics.WidgetPosition = Position;
				Metrics.WidgetSize = {176.5f,62.75f};
				Metrics.WidgetScale = {0.875f,1.125f};
				const int16 J = Line.Balloon->Message;
				const FBalloonMessagePlacement Layout{190+J, J%3, J == 2 ? 2 : 0,
					static_cast<int16>(J == 3 ? 1001 : 0), -4};
				Position = PlaceSceneLine(*Line.Balloon, Metrics, &Layout, Stack, Rule, Arithmetic);
				if (Line.Balloon->Mirror) { Out.U8(3); }
			}
		}
		for (float V : Position) { Out.U32(std::bit_cast<uint32>(V)); }
		Out.U32(Stack.VerticalOffset);
		Out.U32(Stack.Direction);
		Out.U32(Stack.Remaining);
	}
	CHECK(Out.Digest() == (Rule == EBalloonOffsets::ExactMarkers ? "ed9e01489af19fd8" : "289dcde1b095cb65"));
}

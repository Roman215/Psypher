#include "Presentation/SceneBalloon.h"
#include "Presentation/BalloonGeometry.h"

namespace Psypher::Presentation
{
	FSceneBalloonFrame FSceneBalloon::PrepareFrame(const FBalloonActorSample* Actor, const FSceneBalloonStyle& Style,
		Simulation::EMultiplyAdd Arithmetic)
	{
		FSceneBalloonFrame Frame{Position, {}, {}};
		RandomState = Seed;
		BalloonGeometry::Next(RandomState);
		if (Actor)
		{
			if (Flags & 0x20)
			{
				if (!Attached)
				{
					for (std::size_t I = 0; I < 2; ++I) { Position[I] += Actor->Position[I]; }
					Frame.TextOrigin = Actor->Position;
					Attached = true;
				}
			}
			else if (!(Flags & 1))
			{
				for (std::size_t I = 0; I < 2; ++I) { Frame.TextOrigin[I] += Actor->Position[I]; }
			}
		}
		if ((Flags & 0xf00) == 0) { return Frame; }
		float Width = Text.Width * Scale;
		if (Width <= Style.FontSize) { Width += 8; }
		else if (Width <= Style.FontSize + Style.FontSize) { Width += 16; }
		Width += 12;
		float Left = Frame.TextOrigin[0] - 6;
		if (Width < 65)
		{
			Left = Simulation::MultiplyAdd(65 - Width, -0.5f, Left, Arithmetic);
			Width = 65;
		}
		Frame.Body = {Left, Frame.TextOrigin[1] - 6, Width, Text.Height * Scale + 12};
		const uint32 Placement = (Flags >> 16) & 15;
		if (!Actor || Placement == 15) { return Frame; }

		const bool Carry = (Flags & 8) != 0;
		if (NeedsSpeakerBounds())
		{
			if (Actor->Speaker.Corners)
			{
				SavedTarget = FBalloonTailTarget{Actor->Speaker.Anchor, *Actor->Speaker.Corners, false};
				SavedActorPosition = Actor->Position;
				if (Placement == 1)
				{
					auto& [First, Last] = SavedTarget->Corners;
					for (std::size_t I = 0; I < 2; ++I)
					{
						const float Span = Last[I] - First[I];
						First[I] = Simulation::MultiplyAdd(Span, -0.35f, First[I], Arithmetic);
						Last[I] = Simulation::MultiplyAdd(Span, 0.35f, Last[I], Arithmetic);
					}
				}
			}
			else if (SavedTarget) { SavedTarget->Anchor = Actor->Speaker.Anchor; }
		}
		if (!SavedTarget)
		{
			const auto& Point = Actor->Speaker.Anchor;
			Frame.Tail = FBalloonTailTarget{Point, {Point, Point}, true};
			LastTailCorners = Frame.Tail->Corners;
			return Frame;
		}
		Frame.Tail = SavedTarget;
		if (Carry)
		{
			for (std::size_t I = 0; I < 2; ++I)
			{
				const float Shift = Frame.TextOrigin[I] - SavedActorPosition[I];
				for (auto& Corner : Frame.Tail->Corners) { Corner[I] += Shift; }
			}
		}
		LastTailCorners = Frame.Tail->Corners;
		return Frame;
	}
}

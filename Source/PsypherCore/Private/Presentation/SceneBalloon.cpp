#include "Presentation/SceneBalloon.h"
#include "Presentation/BalloonGeometry.h"

#include <bit>

namespace Psypher::Presentation
{
	FSceneBalloonStyle FSceneBalloonStyle::Read(const FRefinedParameters& Parameters)
	{
		return {Parameters.Float(6370), Parameters.Float(6383), Parameters.Float(6369), static_cast<uint16>(Parameters.Int(6381)),
			static_cast<uint16>(Parameters.Int(6382)), Parameters.Int(6368), FBalloonShapeStyle::Read(Parameters)};
	}

	FSceneBalloon OpenSceneBalloon(const FSceneBalloonRequest& Request, std::string Message, const FLettering& Letters,
		const FSceneBalloonStyle& Style, float Zoom, Simulation::FMersenneTwister& Random,
		Simulation::EMultiplyAdd Arithmetic, std::span<const std::array<uint8, 4>> Palette)
	{
		FSceneBalloon Balloon;
		if (!Message.empty())
		{
			const auto& Font = Letters.Font(EGameFont::B);
			FTextSettings Settings;
			Settings.Layout = &Font.Layout;
			Settings.Drawing = &Font.Drawing;
			Settings.Flags = ETextFlags::Proportional | ETextFlags::KeepFullStop;
			Settings.Decoding = ETextDecoding::Utf8;
			Settings.WidthFactor = Letters.Width();
			Settings.bTrimCells = Letters.TrimsCells();
			Settings.Style.Fade = Style.Fade;
			Settings.Style.Step = Style.Step;
			Settings.Palette = Palette;
			Settings.QuarterSine = GameQuarterSine();
			Balloon.Text = LayOutText(Message, Settings);
		}
		Balloon.Flags = Request.Flags;
		Balloon.Position = Request.Offset;
		Balloon.Scale = Style.Scale / Zoom;
		const float Draw = static_cast<float>(std::bit_cast<int32>(Random.Next()));
		Balloon.Seed = static_cast<uint32>(Simulation::TruncateToInt32(
			Simulation::MultiplyAdd(Request.Offset[0], Request.Offset[1], Draw, Arithmetic)));
		// The first local draw advances the zero-initialised state. Paint reloads the saved seed.
		BalloonGeometry::Next(Balloon.RandomState);
		Balloon.SetDuration(Request.Duration);
		return Balloon;
	}

	void FSceneBalloon::SetDuration(uint16 Ticks)
	{
		Flags |= 2;
		Remaining = std::bit_cast<int32>(static_cast<uint32>(Ticks) - static_cast<uint32>(Simulation::TruncateToInt32(Text.RevealEnd)));
	}

	void FSceneBalloon::Place(const FSceneBalloonRequest& Request, FSceneBalloonMetrics Speaker,
		const FBalloonMessagePlacement* Layout, FBalloonStack& Stack, EBalloonOffsets Offsets, Simulation::EMultiplyAdd Arithmetic)
	{
		Speaker.WidgetPosition = Position;
		Speaker.WidgetSize = {Text.Width, Text.Height};
		Speaker.WidgetScale = {Scale, Scale};
		Position = PlaceSceneLine(Request, Speaker, Layout, Stack, Offsets, Arithmetic);
	}

	void FSceneBalloon::StepText()
	{
		if (Text.RevealClock < 65534.f) { Text.RevealClock += 1.f; }
	}

	void FSceneBalloon::Queue(FDisplayList& List, const FBalloonActorSample* Actor, int32 Age, uint8 Theme,
		const FSceneBalloonStyle& Style, std::optional<uint32> FontPicture, Simulation::EMultiplyAdd Arithmetic)
	{
		const auto Frame = PrepareFrame(Actor,Style,Arithmetic);
		QueueGeometry(List,Frame,Age,Theme,Style);
		QueueText(List,Frame.TextOrigin,Theme,Style,FontPicture,Arithmetic);
	}

	bool FSceneBalloon::StepLifetime(bool RepeatedStep)
	{
		if (RepeatedStep || !RevealFinished || (Flags & 2) == 0) { return false; }
		const bool Fade = (Flags & 16) != 0;
		if (Fade && FadeLength != 0 && Remaining <= (FadeLength >> 1) && FadeRemaining != 0) { --FadeRemaining; }
		if (Remaining != 0) { Remaining = std::bit_cast<int32>(static_cast<uint32>(Remaining) - 1u); }
		return Remaining == 0 && (!Fade || FadeRemaining == 0);
	}
}

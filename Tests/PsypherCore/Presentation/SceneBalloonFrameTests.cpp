#include "Presentation/SceneBalloon.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("Balloon frames follow, attach once or carry their speaker's tail box", "[Scene]")
{
	const auto Arithmetic = GENERATE(Simulation::EMultiplyAdd::Rounded, Simulation::EMultiplyAdd::Fused);
	Tests::FOutcome Out;
	const auto Floats = [&](auto Values) { for (float V : Values) { Out.U32(Simulation::FloatBits(V)); } };
	FSceneBalloonStyle Style{};
	Style.FontSize = 20;
	for (int I = 0; I < 48; ++I)
	{
		FSceneBalloon Widget;
		Widget.Flags = (I%6 == 1 ? 0 : 0x100) | (std::array{0,1,3,15}[I%4] << 16)
			| (I & 4 ? 0x20 : 0) | (I & 8 ? 1 : 0) | (I & 16 ? 8 : 0);
		Widget.Scale = 0.55f;
		Widget.Text.Width = std::array{14.f,40.f,73.f,400.f}[I%4];
		Widget.Text.Height = 54.5f;
		Widget.Position = {-65.5f,-92.25f};
		for (int Tick = 0; Tick < 5; ++Tick)
		{
			const float X = 57.5f+Tick*4.5f, Y = -191.25f+Tick*1.75f;
			FBalloonActorSample Actor{{X,Y}, {{X+8,Y-12},{}}};
			if ((I+Tick)%3 != 0)
			{
				Actor.Speaker.Corners = std::array{std::array{static_cast<float>(X+44.35),static_cast<float>(Y-90.6)},
					std::array{static_cast<float>(X-16.2),static_cast<float>(Y-3.335)}};
			}
			const auto Frame = Widget.PrepareFrame((I+Tick)%7 == 0 ? nullptr : &Actor, Style, Arithmetic);
			Floats(Widget.Position);
			Floats(Frame.TextOrigin);
			Out.U8(Frame.Body.has_value());
			if (Frame.Body) { Floats(*Frame.Body); }
			Out.U8(Frame.Tail.has_value());
			if (Frame.Tail)
			{
				Floats(Frame.Tail->Anchor);
				for (auto Corner : Frame.Tail->Corners) { Floats(Corner); }
				Out.U8(Frame.Tail->FromFallback);
			}
		}
	}
	CHECK(Out.Digest() == "77a7128f4131ca3e");
}

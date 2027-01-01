#include "Presentation/DisplayList.h"
#include "Presentation/SceneBalloonTasks.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <bit>

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("Overlapping speech keeps the newest speaker tail through the UI passes", "[Scene][Presentation]")
{
	class FSpeakers final : public ISceneBalloonSpeakers
	{
		std::optional<FBalloonActorSample> SampleSpeaker(std::string_view Name, bool WithBounds, Simulation::EMultiplyAdd) override
		{
			REQUIRE_FALSE(Name.empty());
			CHECK_FALSE(WithBounds);
			return std::nullopt;
		}
	} Speakers;
	struct FOpening { int Tick; std::optional<std::string_view> Speaker; };
	const FOpening Openings[] = {{0,"vendor"}, {1,"Vendor"}, {2,"vendor"}, {4,"vendor"}, {8,{}}, {9,""},
		{10,{}}, {12,"long_speaker_name_01"}, {13,"long_speaker_name_01"}};
	FSceneBalloonTasks Tasks;
	Tests::FOutcome Out;
	uint8 Next = 0;
	for (int Tick = 0; Tick < 20; ++Tick)
	{
		if (Next < std::size(Openings) && Openings[Next].Tick == Tick)
		{
			FSceneBalloon Widget;
			Widget.Position[0] = Next;
			Widget.Flags = (Tick == 2 ? 15u : 1u) << 16;
			Widget.Text.RevealEnd = 3;
			Widget.SetDuration(6);
			Widget.Text.LineWidths.push_back(0);
			auto& Glyph = Widget.Text.Quads.emplace_back();
			Glyph.Colour[3] = 255;
			Glyph.Fade = 255;
			Tasks.Open(std::move(Widget), Openings[Next++].Speaker);
		}
		if (Tick == 15) { Tasks.EndAll(); }
		Tasks.RemoveEnded();
		if (Tick != 1) { Tasks.Update(); }
		if (Tick != 3 && Tick != 11)
		{
			FDisplayList List;
			Tasks.Paint(List, Speakers, 1, {}, {}, Simulation::EMultiplyAdd::Rounded);
			const auto Frame = List.FinishFrame();
			for (const auto& Item : Frame.Views()[46].Items)
			{
				const auto& Text = std::get<FTextDrawItem>(Item);
				const float Index = Text.World.Rows[3][0];
				const auto It = std::ranges::find_if(Tasks.Tasks(), [Index](const auto& Task) {
					return Task.Widget.Position[0] == Index;
				});
				REQUIRE(It != Tasks.Tasks().end());
				Out.U8(1);
				Out.U8(static_cast<uint32>(Index));
				Out.U32(It->Age);
				Out.U32(std::bit_cast<uint32>(static_cast<float>(Text.Glyphs.front().Colour[3])));
			}
		}
		if (Tick != 5) { Tasks.AdvanceText(); }
		Out.U8(Tick);
		Out.U8(static_cast<uint32>(Tasks.Tasks().size()));
		for (const auto& Task : Tasks.Tasks())
		{
			Out.U8(2);
			Out.U8(static_cast<uint32>(Task.Widget.Position[0]));
			Out.U32(Task.Widget.Flags);
			Out.U32(Task.Ended ? 2 : 0);
			Out.U32(Task.Age);
			Out.U32(std::bit_cast<uint32>(Task.Widget.Text.RevealClock));
		}
		Out.U8(0xff);
	}
	CHECK(Out.Digest() == "d3448f40d980c6b3");
}

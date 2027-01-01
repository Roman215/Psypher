#include "Presentation/DisplayList.h"
#include "Presentation/ViewDraw.h"

#include "Support/GpuRecord.h"
#include "Support/ViewDrawCases.h"
#include "Support/ViewDrawDigests.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	void Matrix(std::vector<float>& Values, const Simulation::FMatrix44& Matrix)
	{
		for (const std::array<float, 4>& Row : Matrix.Rows)
		{
			Values.insert(Values.end(), Row.begin(), Row.end());
		}
	}

	void Rectangle(FGpuRecord& Record, std::string_view Event, const std::array<int32, 4>& Edges)
	{
		Record.Event(Event);
		for (const int32 Edge : Edges)
		{
			Record.SignedNumber(Edge);
		}
	}

	std::string Digest(uint32 Index)
	{
		const FViewDrawCase Case(Index);
		Presentation::FDisplayList List;
		auto& Settings = List.Settings.front();
		Presentation::SetProjection(Settings, Case.Projection);
		Presentation::SetView(Settings, Case.View);
		Presentation::SetViewport(Settings, Case.Rectangle[0], Case.Rectangle[1], Case.Rectangle[2], Case.Rectangle[3]);
		Settings.Flags = Case.Flags;
		Settings.Order = Case.Order;

		FGpuRecord Record;
		std::vector<float> Matrices;
		Matrix(Matrices, Settings.Viewport);
		Matrix(Matrices, Settings.Clip);
		Matrix(Matrices, Settings.Pixels);
		Record.Event("matrices");
		Record.Floats(Matrices);

		for (std::size_t Layer = Case.Layers.size(); Layer-- > 0;)
		{
			for (std::size_t Number = 0; Number < Case.Layers[Layer].size(); ++Number)
			{
				Presentation::FSnapshotItem Item;
				Item.Destination.Index = static_cast<int32>(64 * Layer + Number);
				List.Queue(0, static_cast<int32>(Layer), Case.Layers[Layer][Number], Item);
			}
		}
		const auto Frame = List.FinishFrame();
		const auto& View = Frame.Views().front();
		const Presentation::FViewBegin Begin = Presentation::BeginView(View.Settings);
		if (Begin.Viewport)
		{
			Rectangle(Record, "viewport", *Begin.Viewport);
		}
		if (Begin.ClearScreen)
		{
			Record.Event("clear_screen");
			Record.Word(4);
			Record.Raw(Begin.ClearColour);
		}
		for (const auto& Item : View.Items)
		{
			Record.Event("item");
			Record.Number(std::get<Presentation::FSnapshotItem>(Item).Destination.Index);
		}
		for (const Presentation::FScissorItem& Scissor : Case.Scissors)
		{
			Rectangle(Record, "scissor",
				Presentation::ScissorRectangle(Scissor, Settings, Case.ScreenWidth, Case.ScreenHeight));
		}
		return Record.Digest();
	}
}

TEST_CASE("A view's matrices, layers and scissors are what the original's make", "[Presentation]")
{
	static_assert(ViewDrawDigests::View.size() == FViewDrawCase::Count);
	for (uint32 Index = 0; Index < FViewDrawCase::Count; ++Index)
	{
		INFO("case " << Index);
		CHECK(Digest(Index) == ViewDrawDigests::View[Index]);
	}
}

TEST_CASE("A view can clear its own colour and set a viewport by offset and extent", "[Presentation]")
{
	using namespace Presentation;
	FViewSettings View;
	View.Flags = ViewFlags::Viewport | ViewFlags::ClearScreen;
	View.Rectangle = {20.5f, 13.8f, 300.5f, 99.7f};
	View.ClearColour = {0x11, 0x22, 0x33, 0x44};
	const auto Extent = BeginView(View, EViewportRule::OffsetAndExtent, EViewClearRule::ViewColourOnly);
	CHECK(Extent.Viewport == std::array<int32, 4>{20, 13, 320, 112});
	CHECK(Extent.ClearScreen);
	CHECK(Extent.ClearColour == View.ClearColour);
	CHECK_FALSE(Extent.ClearDepth);
	const auto Edges = BeginView(View);
	CHECK(Edges.Viewport == std::array<int32, 4>{20, 13, 300, 99});
	CHECK(Edges.ClearColour == ScreenClearColour);
	CHECK(Edges.ClearDepth);

	View.Rectangle = {-2.0f, -0.25f, 5000.0f, 0.0f};
	View.Flags = ViewFlags::Viewport;
	const auto Limited = BeginView(View, EViewportRule::OffsetAndExtent);
	CHECK(Limited.Viewport == std::array<int32, 4>{4095, 0, 8190, 0});
	CHECK_FALSE(Limited.ClearScreen);
	CHECK_FALSE(Limited.ClearDepth);
}

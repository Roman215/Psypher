#include "Presentation/GroupBuffer.h"

#include "Support/GpuRecord.h"
#include "Support/GroupBufferCases.h"
#include "Support/GroupBufferDigests.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	// The surfaces as the oracle numbers them: the renderer's first (the group buffer) and the screen's.
	constexpr int64 BufferSurface = 0;
	constexpr int64 ScreenSurface = 4;
	constexpr int64 SurfaceTexture = 0x100;
	// The fixed states: the clear's depth (no test) and its colour (none), the copy's primitive set-up.
	constexpr uint32 NoDepth = 0;
	constexpr uint32 PrimitiveSetup = 0x240;
	constexpr uint32 ClearBlendBits = 0x20001FFF;
	constexpr std::array<float, 4> ClearColour{};
	constexpr uint32 Quads = 0x13;

	void Surface(FGpuRecord& Record, std::string_view Event, int64 Number)
	{
		Record.Event(Event);
		Record.SignedNumber(Number);
	}

	void Shaders(FGpuRecord& Record, uint32 Vertex, uint32 Pixel)
	{
		Record.Event("reset");
		Record.Event("vertex_shader");
		Record.Number(Vertex);
		Record.Event("pixel_shader");
		Record.Number(Pixel);
	}

	void Stream(FGpuRecord& Record, uint32 Stride, const std::vector<float>& Values)
	{
		Record.Word(3);
		Record.Word(Stride);
		Record.Word(4);
		Record.Floats(Values);
	}

	void Fan(FGpuRecord& Record, uint32 Streams)
	{
		Record.Event("primitive");
		Record.Number(FGpuRecord::PrimitiveType(Presentation::EPrimitive::TriangleFan));
		Record.Event("streams");
		Record.Number(2);
		Record.Number(0);
		Record.Word(Streams);
	}

	void Draw(FGpuRecord& Record)
	{
		Record.Event("draw");
		Record.Number(4);
	}

	std::string Digest(uint32 Index)
	{
		const FGroupBufferCase Case(Index);
		FGpuRecord Record;
		if (Case.Blend >= 1 && Case.Blend <= 5)
		{
			const Presentation::FGroupClear Clear = Presentation::BeginGroupAdding(Case.Box);
			Surface(Record, "target", BufferSurface);
			Record.Event("primitive");
			Record.Number(Quads);
			Record.Event("depth");
			Record.Number(NoDepth);
			Record.Event("blend");
			Record.Number(FGpuRecord::BlendWord(Presentation::GroupClearBlend) & ClearBlendBits);
			Shaders(Record, 23, 51);
			Record.Constants(2, 0, Clear.Window);
			Record.Constants(1, 1, ClearColour);
			Fan(Record, 1);
			std::vector<float> Corners;
			for (const std::array<float, 2>& Corner : Clear.Corners)
			{
				Corners.insert(Corners.end(), Corner.begin(), Corner.end());
			}
			Stream(Record, 8, Corners);
			Record.Event("index_size");
			Draw(Record);
		}
		else
		{
			const Presentation::FGroupCopy Copy =
				Presentation::BeginGroupOver(Case.Box, Case.ScreenWidth, Case.ScreenHeight, Case.Scene);
			Surface(Record, "wait", ScreenSurface);
			Surface(Record, "target", BufferSurface);
			Shaders(Record, 22, 58);
			Record.Event("depth");
			Record.Number(NoDepth);
			Record.Blend(Presentation::GroupCopyBlend);
			Record.Texture(1, 0, SurfaceTexture + ScreenSurface);
			Record.Sampler(1, 0, {});
			Record.Event("primitive_setup");
			Record.Number(PrimitiveSetup);
			Fan(Record, 2);
			std::vector<float> Positions;
			std::vector<float> Texels;
			for (const Presentation::FGroupVertex& Vertex : Copy.Vertices)
			{
				Positions.insert(Positions.end(), Vertex.Position.begin(), Vertex.Position.end());
				Texels.insert(Texels.end(), Vertex.Texel.begin(), Vertex.Texel.end());
			}
			Stream(Record, 16, Positions);
			Stream(Record, 16, Texels);
			Draw(Record);
		}

		const Presentation::FGroupLay Lay = Presentation::EndGroup(Case.Box, Case.Alpha, Case.Blend, Case.ScreenWidth,
			Case.ScreenHeight, Case.Buffer);
		Surface(Record, "wait", BufferSurface);
		Surface(Record, "target", ScreenSurface);
		Shaders(Record, 20, 50);
		Record.Blend(Lay.Blend);
		Record.Texture(1, 0, SurfaceTexture + BufferSurface);
		Record.Sampler(1, 0, {});
		Fan(Record, 3);
		std::vector<float> Positions;
		std::vector<float> Colours;
		std::vector<float> Texels;
		for (const Presentation::FGroupVertex& Vertex : Lay.Vertices)
		{
			Positions.insert(Positions.end(), Vertex.Position.begin(), Vertex.Position.end());
			Colours.insert(Colours.end(), {1.0f, 1.0f, 1.0f, Lay.Alpha});
			Texels.insert(Texels.end(), Vertex.Texel.begin(), Vertex.Texel.end());
		}
		Stream(Record, 0x20, Positions);
		Stream(Record, 0x20, Colours);
		Stream(Record, 0x20, Texels);
		Draw(Record);
		return Record.Digest();
	}
}

TEST_CASE("The group buffer asks the GPU for what the original's routines ask", "[Presentation]")
{
	static_assert(GroupBufferDigests::Group.size() == FGroupBufferCase::Count);
	for (uint32 Index = 0; Index < FGroupBufferCase::Count; ++Index)
	{
		INFO("case " << Index);
		CHECK(Digest(Index) == GroupBufferDigests::Group[Index]);
	}
}

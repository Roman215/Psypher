#include "Presentation/ShapeDraw.h"

#include "Support/GpuRecord.h"
#include "Support/ShapeDrawCases.h"
#include "Support/ShapeDrawDigests.h"

#include <catch_amalgamated.hpp>

#include <cstring>
#include <span>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 VertexStride = 0x20;

	int64 TextureNumber(const Presentation::FTextureReference& Texture)
	{
		return Texture.Set * FShapeDrawCase::TextureCount
			+ static_cast<uint32>(Texture.Index) % FShapeDrawCase::TextureCount;
	}

	/**
	 * The primitive set-up word: back faces culled or not, and the polygons' mode matching the primitive (points,
	 * lines, or triangles, which the GPU fills without a mode of its own).
	 */
	uint32 PrimitiveSetup(const Presentation::FShapeDraw& Draw)
	{
		uint32 Mode = 2;
		if (Draw.Primitive == Presentation::EPrimitive::Points)
		{
			Mode = 0;
		}
		else if (Draw.Primitive == Presentation::EPrimitive::Lines || Draw.Primitive == Presentation::EPrimitive::LineStrip)
		{
			Mode = 1;
		}
		return (Draw.CullBack ? 2u : 0u) | (Mode != 2 ? 8u : 0u) | Mode << 5 | Mode << 8;
	}

	/** A stream as the oracle reads it back: its stride, its count and each vertex's element's bytes. */
	template <typename FElement>
	void Stream(FGpuRecord& Record, const std::vector<Presentation::FShapeVertex>& Vertices, FElement Element)
	{
		Record.Word(3);
		Record.Word(VertexStride);
		Record.Word(static_cast<uint32>(Vertices.size()));
		std::vector<uint8> Bytes;
		for (const Presentation::FShapeVertex& Vertex : Vertices)
		{
			Element(Vertex, Bytes);
		}
		Record.Word(static_cast<uint32>(Bytes.size()));
		Record.Raw(Bytes);
	}

	void PutFloats(std::vector<uint8>& Bytes, std::span<const float> Values)
	{
		for (const float Value : Values)
		{
			uint32 Bits = 0;
			std::memcpy(&Bits, &Value, sizeof(Bits));
			for (int Shift = 0; Shift < 32; Shift += 8)
			{
				Bytes.push_back(static_cast<uint8>(Bits >> Shift));
			}
		}
	}

	std::string Digest(uint32 Index)
	{
		const FShapeDrawCase Case(Index);
		const Presentation::FShapeDraw Draw = Presentation::DrawShape(Case.Item, Case.View);
		FGpuRecord Record;
		Record.Event("primitive_setup");
		Record.Number(PrimitiveSetup(Draw));
		Record.Event("depth");
		Record.Number(FGpuRecord::DepthWord(Draw.Depth));
		Record.Blend(Draw.Blend);
		Record.Event("reset");
		Record.Event("vertex_shader");
		Record.Number(Draw.VertexShader);
		Record.Event("pixel_shader");
		Record.Number(Draw.PixelShader);
		std::vector<float> Constants(Draw.Transform.begin(), Draw.Transform.end());
		if (Draw.Texture)
		{
			Record.Texture(1, 0, TextureNumber(*Draw.Texture));
			Record.Sampler(1, 0, Draw.Sampler);
			Constants.insert(Constants.end(), Draw.TextureScale->begin(), Draw.TextureScale->end());
		}
		Record.Constants(2, 0, Constants);
		if (Draw.Mask)
		{
			const uint32 Slot = Draw.Texture ? 1 : 0;
			Record.Texture(1, Slot, TextureNumber(Draw.Mask->Texture));
			Record.Sampler(1, Slot, Presentation::ShapeMaskSampler);
			const std::array<float, 4> Rectangle = {Draw.Mask->X, Draw.Mask->Y, Draw.Mask->Width, Draw.Mask->Height};
			Record.Constants(2, 1, Rectangle);
		}
		if (!Draw.Primitive)
		{
			return Record.Digest();
		}
		Record.Event("primitive");
		Record.Number(FGpuRecord::PrimitiveType(*Draw.Primitive));
		Record.Event("streams");
		Record.Number(2);
		Record.Number(0);
		Record.Word(Draw.Texture ? 3 : 2);
		Stream(Record, Draw.Vertices, [](const Presentation::FShapeVertex& Vertex, std::vector<uint8>& Bytes) {
			PutFloats(Bytes, Vertex.Position);
		});
		Stream(Record, Draw.Vertices, [](const Presentation::FShapeVertex& Vertex, std::vector<uint8>& Bytes) {
			Bytes.insert(Bytes.end(), Vertex.Colour.begin(), Vertex.Colour.end());
		});
		if (Draw.Texture)
		{
			Stream(Record, Draw.Vertices, [](const Presentation::FShapeVertex& Vertex, std::vector<uint8>& Bytes) {
				PutFloats(Bytes, Vertex.Texel);
			});
		}
		Record.Event("index_size");
		Record.Event("draw");
		Record.Number(Draw.Vertices.size());
		return Record.Digest();
	}
}

TEST_CASE("A shape asks the GPU for what the original's draw asks", "[Presentation]")
{
	static_assert(ShapeDrawDigests::Draw.size() == FShapeDrawCase::Count);
	for (uint32 Index = 0; Index < FShapeDrawCase::Count; ++Index)
	{
		INFO("case " << Index);
		CHECK(Digest(Index) == ShapeDrawDigests::Draw[Index]);
	}
}

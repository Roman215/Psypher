#include "Presentation/TextDraw.h"

#include "Support/GpuRecord.h"
#include "Support/TextDrawCases.h"
#include "Support/TextDrawDigests.h"

#include <catch_amalgamated.hpp>

#include <optional>
#include <string>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	// The text's primitive set-up (triangles both ways, nothing culled), its fans' primitive, and each vertex's 32 bytes
	// (place, colour, texel) in the ring.
	constexpr uint32 PrimitiveSetup = 0x240;
	constexpr uint32 VertexStride = 0x20;

	int64 TextureNumber(const Presentation::FTextureReference& Texture)
	{
		return Texture.Set * FTextDrawCase::TextureCount + static_cast<uint32>(Texture.Index) % FTextDrawCase::TextureCount;
	}

	/** A stream as the oracle reads it back: its stride, its count and each vertex's element. */
	template <typename FElement>
	void Stream(FGpuRecord& Record, const Presentation::FTextQuad& Quad, FElement Element)
	{
		Record.Word(3);
		Record.Word(VertexStride);
		Record.Word(4);
		std::vector<float> Floats;
		for (const Presentation::FTextVertex& Vertex : Quad.Vertices)
		{
			for (const float Value : Element(Vertex))
			{
				Floats.push_back(Value);
			}
		}
		Record.Floats(Floats);
	}

	std::string Digest(uint32 Index)
	{
		const FTextDrawCase Case(Index);
		const Presentation::FTextDraw Draw = Presentation::DrawText(Case.Item, Case.View);
		FGpuRecord Record;
		if (!Draw.Visible)
		{
			return Record.Digest();
		}
		Record.Event("primitive_setup");
		Record.Number(PrimitiveSetup);
		Record.Event("depth");
		Record.Number(FGpuRecord::DepthWord(Presentation::TextDepth));
		Record.Blend(Draw.Blend);
		Record.Event("reset");
		Record.Event("vertex_shader");
		Record.Number(Draw.VertexShader);
		Record.Event("pixel_shader");
		Record.Number(Draw.PixelShader);
		Record.Constants(2, 0, Draw.Transform);
		if (Draw.Mask)
		{
			Record.Texture(1, 1, TextureNumber(Draw.Mask->Texture));
			Record.Sampler(1, 1, Presentation::TextMaskSampler);
			const std::array<float, 4> Rectangle = {Draw.Mask->X, Draw.Mask->Y, Draw.Mask->Width, Draw.Mask->Height};
			Record.Constants(2, 1, Rectangle);
		}
		std::optional<Presentation::FTextureReference> Bound;
		for (const Presentation::FTextQuad& Quad : Draw.Quads)
		{
			if (Bound != Quad.Texture)
			{
				Record.Texture(1, 0, TextureNumber(Quad.Texture));
				Record.Sampler(1, 0, Presentation::TextPageSampler);
				Bound = Quad.Texture;
			}
			Record.Event("primitive");
			Record.Number(FGpuRecord::PrimitiveType(Presentation::EPrimitive::TriangleFan));
			Record.Event("streams");
			Record.Number(2);
			Record.Number(0);
			Record.Word(3);
			Stream(Record, Quad, [](const Presentation::FTextVertex& Vertex) { return Vertex.Position; });
			Stream(Record, Quad, [](const Presentation::FTextVertex& Vertex) { return Vertex.Colour; });
			Stream(Record, Quad, [](const Presentation::FTextVertex& Vertex) { return Vertex.Texel; });
			Record.Event("index_size");
			Record.Event("draw");
			Record.Number(4);
		}
		return Record.Digest();
	}
}

TEST_CASE("A text's glyphs ask the GPU for what the original's draw asks", "[Presentation]")
{
	static_assert(TextDrawDigests::Draw.size() == FTextDrawCase::Count);
	for (uint32 Index = 0; Index < FTextDrawCase::Count; ++Index)
	{
		INFO("case " << Index);
		CHECK(Digest(Index) == TextDrawDigests::Draw[Index]);
	}
}
